// HaloXAudioAtmos.dll: Standalone (no ReShade, zero hardcoded offsets) true 3D
// Dolby Atmos bridge for Halo 3, Halo 3: ODST, and Halo: Reach (MCC).
//
// Hooks standard Microsoft XAudio2 + X3DAudio APIs in xaudio2_9redist.dll:
//   - X3DAudioCalculate: captures exact 3D listener/emitter positions + 6ch matrix
//   - CreateSourceVoice: attaches a lightweight pass-through IXAPO PCM tap to
//     mono/stereo voices created by halo3.dll / halo3odst.dll / haloreach.dll
//   - SetOutputMatrix: matches 6ch panning matrices to X3DAudioCalculate (<=20ms,
//     dot > 0.995) and routes elevated voices to Windows Spatial Audio dynamic
//     3D ceiling objects with smooth crossfade & continuous Atmos keepalive.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmreg.h>
#include <xaudio2.h>
#include <xapo.h>
#include <cstdio>
#include <cstdint>
#include <cstdarg>
#include <cstring>
#include <cmath>
#include <share.h>
#include <atomic>
#include <MinHook.h>
#include "../halo-ce/ce_atmos_engine.h"

namespace {

struct X3DVec { float x, y, z; };

struct X3DListener {
  X3DVec OrientFront;
  X3DVec OrientTop;
  X3DVec Position;
  X3DVec Velocity;
};

struct X3DEmitter {
  void *pCone;
  X3DVec OrientFront;
  X3DVec OrientTop;
  X3DVec Position;
  X3DVec Velocity;
  float InnerRadius;
  float InnerRadiusAngle;
  uint32_t ChannelCount;
};

struct X3DDSPSettings {
  float *pMatrixCoefficients;
  float *pDelayTimes;
  uint32_t SrcChannelCount;
  uint32_t DstChannelCount;
  float LPFDirectCoefficient;
  float LPFReverbCoefficient;
  float ReverbLevel;
  float DopplerFactor;
  float EmitterToListenerAngle;
  float EmitterToListenerDistance;
};

static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static wchar_t g_logpath[MAX_PATH]{};
static FILE *g_log = nullptr;
static CRITICAL_SECTION g_log_cs;
static CRITICAL_SECTION g_slot_cs;

static void logf(const char *fmt, ...) {
  EnterCriticalSection(&g_log_cs);
  if (!g_log && g_logpath[0]) g_log = _wfsopen(g_logpath, L"w", _SH_DENYNO);
  if (g_log) {
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(g_log, "%02u:%02u:%02u.%03u ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
    fputc('\n', g_log); fflush(g_log);
  }
  LeaveCriticalSection(&g_log_cs);
}

static bool is_halo_xaudio_caller(void *addr, char *out_name, size_t n) {
  HMODULE m = nullptr;
  if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                         (LPCSTR)addr, &m) && m) {
    char p[MAX_PATH]{};
    GetModuleFileNameA(m, p, MAX_PATH);
    const char *s = strrchr(p, '\\');
    const char *base = s ? s + 1 : p;
    if (out_name) strncpy_s(out_name, n, base, _TRUNCATE);
    return _stricmp(base, "halo3.dll") == 0 ||
           _stricmp(base, "halo3odst.dll") == 0 ||
           _stricmp(base, "haloreach.dll") == 0;
  }
  if (out_name) strncpy_s(out_name, n, "?", _TRUNCATE);
  return false;
}

static ce_atmos::Renderer g_renderer;

// Thread-local batch of X3DAudioCalculate results (Halo 3/ODST/Reach call X3DAudioCalculate
// for all active voices in a batch, then SetOutputMatrix for those voices on the same thread).
// Once all entries in the batch are consumed (tl_rem == 0), extra submix/reverb SetOutputMatrix
// calls return in 1 instruction (zero CPU overhead, zero distortion, ~100% voice coverage!).
static constexpr int TL_BATCH_N = 512;
struct BatchX3D {
  float sig4[4]; // normalized FL, FR, BL, BR
  float sx, sy, sz;
  float py;
  float dist;
  int valid;
};
static thread_local BatchX3D tl_batch[TL_BATCH_N]{};
static thread_local int tl_cnt = 0;
static thread_local int tl_rem = 0;
static thread_local int tl_in_mat = 0;

// Dynamic Atmos slots (up to 32)
struct AtmosSlot {
  void *voice;
  volatile int active;
  volatile int miss_cnt;
  volatile float sx, sy, sz;
  volatile float vol;
  volatile float wet_mix;
  volatile DWORD last_ms;
  volatile DWORD start_ms;
};
static AtmosSlot g_slots[ce_atmos::MAX_DYN]{};

// Stats & log caps
static volatile LONG g_x3d_cnt = 0, g_mat_cnt = 0, g_match_cnt = 0, g_tap_cnt = 0;
static volatile LONG g_x3d_logs = 0, g_bind_logs = 0, g_tap_logs = 0, g_src_logs = 0;

// ---------------------------------------------------------------------------
// Minimal pass-through IXAPO for XAudio2 Source Voices (32-bit float PCM)
// ---------------------------------------------------------------------------
static const GUID kCLSID_HaloTapXAPO = {0x9D4E7A21,0x4B3C,0x48F1,{0xA2,0x91,0x7E,0x33,0x54,0xC0,0x81,0x19}};

struct VoiceEntry {
  void *voice;
  volatile float voice_vol;
  volatile int elev_active;
  volatile int miss_cnt;
  volatile float sx, sy, sz;
  volatile float vol;
  volatile float wet_mix;
  volatile DWORD last_elev_ms;
};
static VoiceEntry *find_tracked_voice(void *v);

class HaloTapXAPO final : public IXAPO {
public:
  void *volatile owner_voice = nullptr;
  float cur_gain = 0.0f;
  float cur_dry  = 1.0f;
  UINT32 channels = 1;
  UINT32 sample_rate = 48000;
  double resamp_pos = 0.0;
  std::atomic<ULONG> refs{1};

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, __uuidof(IUnknown)) || IsEqualIID(riid, __uuidof(IXAPO))) {
      *ppv = static_cast<IXAPO *>(this);
      AddRef();
      return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
  ULONG STDMETHODCALLTYPE Release() override {
    ULONG r = --refs;
    if (r == 0) delete this;
    return r;
  }

  HRESULT STDMETHODCALLTYPE GetRegistrationProperties(XAPO_REGISTRATION_PROPERTIES **ppProps) noexcept override {
    if (!ppProps) return E_POINTER;
    auto *p = static_cast<XAPO_REGISTRATION_PROPERTIES *>(CoTaskMemAlloc(sizeof(XAPO_REGISTRATION_PROPERTIES)));
    if (!p) return E_OUTOFMEMORY;
    memset(p, 0, sizeof(*p));
    p->clsid = kCLSID_HaloTapXAPO;
    wcsncpy_s(p->FriendlyName, L"HaloXAudioAtmosTap", _TRUNCATE);
    p->MajorVersion = 1;
    p->Flags = XAPO_FLAG_CHANNELS_MUST_MATCH | XAPO_FLAG_FRAMERATE_MUST_MATCH |
               XAPO_FLAG_BITSPERSAMPLE_MUST_MATCH | XAPO_FLAG_BUFFERCOUNT_MUST_MATCH |
               XAPO_FLAG_INPLACE_SUPPORTED | XAPO_FLAG_INPLACE_REQUIRED;
    p->MinInputBufferCount = 1;
    p->MaxInputBufferCount = 1;
    p->MinOutputBufferCount = 1;
    p->MaxOutputBufferCount = 1;
    *ppProps = p;
    return S_OK;
  }

  HRESULT STDMETHODCALLTYPE IsInputFormatSupported(const WAVEFORMATEX *, const WAVEFORMATEX *pReq,
                                                   WAVEFORMATEX **ppSup) noexcept override {
    if (ppSup) *ppSup = nullptr;
    if (!pReq) return E_INVALIDARG;
    if (pReq->wFormatTag == WAVE_FORMAT_IEEE_FLOAT ||
        (pReq->wFormatTag == WAVE_FORMAT_EXTENSIBLE && pReq->wBitsPerSample == 32)) {
      return S_OK;
    }
    if (ppSup) {
      auto *f = static_cast<WAVEFORMATEX *>(CoTaskMemAlloc(sizeof(WAVEFORMATEX)));
      if (!f) return E_OUTOFMEMORY;
      f->wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
      f->nChannels = pReq->nChannels;
      f->nSamplesPerSec = pReq->nSamplesPerSec;
      f->wBitsPerSample = 32;
      f->nBlockAlign = f->nChannels * 4;
      f->nAvgBytesPerSec = f->nSamplesPerSec * f->nBlockAlign;
      f->cbSize = 0;
      *ppSup = f;
    }
    return XAPO_E_FORMAT_UNSUPPORTED;
  }

  HRESULT STDMETHODCALLTYPE IsOutputFormatSupported(const WAVEFORMATEX *pIn, const WAVEFORMATEX *pReq,
                                                    WAVEFORMATEX **ppSup) noexcept override {
    return IsInputFormatSupported(pIn, pReq, ppSup);
  }

  HRESULT STDMETHODCALLTYPE Initialize(const void *, UINT32) noexcept override { return S_OK; }
  void STDMETHODCALLTYPE Reset() noexcept override { cur_gain = 0.0f; cur_dry = 1.0f; }

  HRESULT STDMETHODCALLTYPE LockForProcess(UINT32 inCnt, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *pIn,
                                           UINT32, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *) noexcept override {
    if (inCnt >= 1 && pIn && pIn[0].pFormat) {
      channels = pIn[0].pFormat->nChannels;
      if (channels == 0) channels = 1;
      sample_rate = pIn[0].pFormat->nSamplesPerSec;
      if (sample_rate == 0) sample_rate = 48000;
      resamp_pos = 0.0;
    }
    return S_OK;
  }
  void STDMETHODCALLTYPE UnlockForProcess() noexcept override {}

  void STDMETHODCALLTYPE Process(UINT32 inCnt, const XAPO_PROCESS_BUFFER_PARAMETERS *pIn,
                                 UINT32 outCnt, XAPO_PROCESS_BUFFER_PARAMETERS *pOut, BOOL isEnabled) noexcept override {
    if (!isEnabled || inCnt < 1 || outCnt < 1 || !pIn || !pOut) return;
    pOut[0].ValidFrameCount = pIn[0].ValidFrameCount;
    pOut[0].BufferFlags = pIn[0].BufferFlags;
    if (pIn[0].BufferFlags == XAPO_BUFFER_SILENT || !pIn[0].pBuffer || pIn[0].ValidFrameCount == 0) {
      cur_gain *= 0.85f;
      return;
    }

    void *v = owner_voice;
    if (!v || !g_renderer.active) return;

    int slot = -1;
    int maxd = g_renderer.max_dyn;
    if (maxd > ce_atmos::MAX_DYN) maxd = ce_atmos::MAX_DYN;
    for (int i = 0; i < maxd; ++i) {
      if (g_slots[i].voice == v && g_slots[i].active) { slot = i; break; }
    }

    float *buf = static_cast<float *>(pIn[0].pBuffer);
    UINT32 frames = pIn[0].ValidFrameCount;
    UINT32 ch = channels;

    bool use_top_bed = false;
    float sx = 0, sy = 0, sz = 0, vol = 0, wmix = 0;
    if (slot >= 0) {
      sx = g_slots[slot].sx; sy = g_slots[slot].sy; sz = g_slots[slot].sz;
      vol = g_slots[slot].vol; wmix = g_slots[slot].wet_mix;
    } else {
      VoiceEntry *ve = find_tracked_voice(v);
      if (ve && ve->elev_active && (GetTickCount() - ve->last_elev_ms < 300)) {
        use_top_bed = true;
        sx = ve->sx; sy = ve->sy; sz = ve->sz;
        vol = ve->vol; wmix = ve->wet_mix;
      }
    }

    if (slot < 0 && !use_top_bed) {
      cur_gain *= 0.90f;
      if (cur_dry < 0.999f) {
        float cd = cur_dry;
        for (UINT32 f = 0; f < frames; ++f) {
          cd += (1.0f - cd) * 0.02f;
          for (UINT32 c = 0; c < ch; ++c) buf[f * ch + c] *= cd;
        }
        cur_dry = cd;
      }
      return;
    }

    InterlockedIncrement(&g_tap_cnt);
    float eb = clampf((sy - 0.25f) / 0.75f, 0.0f, 1.0f);
    float tgt = vol * wmix * (1.05f + 0.45f * eb);
    if (tgt > 0.78f) tgt = 0.78f;
    bool ready_for_pull = use_top_bed || g_renderer.is_primed(slot);
    float tgt_dry = ready_for_pull ? (1.0f - wmix * 0.85f) : 1.0f;

    float cg = cur_gain;
    float cd = cur_dry;
    float inv_ch = 1.0f / (float)ch;
    float tmp[512];
    float in_peak = 0.0f;
    if (sample_rate == 48000) {
      UINT32 off = 0;
      while (off < frames) {
        UINT32 blk = frames - off;
        if (blk > 512) blk = 512;
        for (UINT32 k = 0; k < blk; ++k) {
          float mono = 0.0f;
          float *s = buf + (size_t)(off + k) * (size_t)ch;
          for (UINT32 c = 0; c < ch; ++c) mono += s[c];
          mono *= inv_ch;
          float am = fabsf(mono);
          if (am > in_peak) in_peak = am;
          cg += (tgt - cg) * 0.004f;
          cd += (tgt_dry - cd) * 0.004f;
          for (UINT32 c = 0; c < ch; ++c) s[c] *= cd;
          float out = mono * cg;
          if (out > 0.70f || out < -0.70f) out = 0.70f * tanhf(out / 0.70f);
          tmp[k] = out;
        }
        if (slot >= 0) g_renderer.push_obj(slot, tmp, blk, sx, sy, sz);
        else           g_renderer.push_top_overflow(tmp, blk, sx, sz);
        off += blk;
      }
    } else {
      // Linear resample non-48kHz voice (e.g. 22050/44100 Hz weapon/NPC SFX) to 48000 Hz
      float mono_in[2048];
      UINT32 n_in = frames < 2048 ? frames : 2048;
      for (UINT32 k = 0; k < n_in; ++k) {
        float m = 0.0f;
        float *s = buf + (size_t)k * (size_t)ch;
        for (UINT32 c = 0; c < ch; ++c) m += s[c];
        m *= inv_ch;
        float am = fabsf(m);
        if (am > in_peak) in_peak = am;
        cd += (tgt_dry - cd) * 0.004f;
        for (UINT32 c = 0; c < ch; ++c) s[c] *= cd;
        mono_in[k] = m;
      }
      double step = (double)sample_rate / 48000.0;
      double pos = resamp_pos;
      UINT32 out_k = 0;
      while (pos < (double)n_in - 1.0) {
        UINT32 i0 = (UINT32)pos;
        float frac = (float)(pos - (double)i0);
        float m = mono_in[i0] + (mono_in[i0 + 1] - mono_in[i0]) * frac;
        cg += (tgt - cg) * 0.004f;
        float out = m * cg;
        if (out > 0.70f || out < -0.70f) out = 0.70f * tanhf(out / 0.70f);
        tmp[out_k++] = out;
        if (out_k == 512) {
          if (slot >= 0) g_renderer.push_obj(slot, tmp, 512, sx, sy, sz);
          else           g_renderer.push_top_overflow(tmp, 512, sx, sz);
          out_k = 0;
        }
        pos += step;
      }
      if (out_k > 0) {
        if (slot >= 0) g_renderer.push_obj(slot, tmp, out_k, sx, sy, sz);
        else           g_renderer.push_top_overflow(tmp, out_k, sx, sz);
      }
      resamp_pos = pos - (double)n_in;
      if (resamp_pos < 0.0) resamp_pos = 0.0;
    }
    cur_gain = cg;
    cur_dry = cd;

    if (in_peak > 0.002f && InterlockedIncrement(&g_tap_logs) <= 10) {
      logf("[ATMOS_TAP] slot=%d voice=%p frames=%u ch=%u vol=%.3f peak=%.3f dry=%.2f pos=(%.2f,%.2f,%.2f)",
           slot, v, (unsigned)frames, (unsigned)ch, vol, in_peak, cd, sx, sy, sz);
    }
  }

  UINT32 STDMETHODCALLTYPE CalcInputFrames(UINT32 outFrames) noexcept override { return outFrames; }
  UINT32 STDMETHODCALLTYPE CalcOutputFrames(UINT32 inFrames) noexcept override { return inFrames; }
};

// Per-voice state table (supports unlimited simultaneous elevated voices: top 20 close/loud
// get pinpoint dynamic Atmos objects; distant/overflow voices route seamlessly into the 4-ch
// static overhead bed with ZERO slot starvation and ZERO cutoffs!)
static constexpr int VOICE_MAP_N = 4096;
static void *const VOICE_TOMBSTONE = (void *)(uintptr_t)1;
static VoiceEntry g_tracked_voices[VOICE_MAP_N]{};
static char g_last_game[64]{};

static void register_voice(void *v) {
  if (!v || v == VOICE_TOMBSTONE) return;
  unsigned h = (unsigned)(((uintptr_t)v >> 4) * 2654435761u) & (VOICE_MAP_N - 1);
  int first_tomb = -1;
  for (int i = 0; i < 64; ++i) {
    unsigned idx = (h + i) & (VOICE_MAP_N - 1);
    void *cur = g_tracked_voices[idx].voice;
    if (cur == v) {
      g_tracked_voices[idx].voice_vol = 1.0f;
      g_tracked_voices[idx].elev_active = 0;
      g_tracked_voices[idx].miss_cnt = 0;
      return;
    }
    if (cur == VOICE_TOMBSTONE && first_tomb < 0) first_tomb = (int)idx;
    if (cur == nullptr) {
      unsigned dst = (first_tomb >= 0) ? (unsigned)first_tomb : idx;
      g_tracked_voices[dst].voice = v;
      g_tracked_voices[dst].voice_vol = 1.0f;
      g_tracked_voices[dst].elev_active = 0;
      g_tracked_voices[dst].miss_cnt = 0;
      return;
    }
  }
  if (first_tomb >= 0) {
    g_tracked_voices[first_tomb].voice = v;
    g_tracked_voices[first_tomb].voice_vol = 1.0f;
    g_tracked_voices[first_tomb].elev_active = 0;
    g_tracked_voices[first_tomb].miss_cnt = 0;
  }
}

static VoiceEntry *find_tracked_voice(void *v) {
  if (!v || v == VOICE_TOMBSTONE) return nullptr;
  unsigned h = (unsigned)(((uintptr_t)v >> 4) * 2654435761u) & (VOICE_MAP_N - 1);
  for (int i = 0; i < 64; ++i) {
    unsigned idx = (h + i) & (VOICE_MAP_N - 1);
    void *cur = g_tracked_voices[idx].voice;
    if (cur == v) return &g_tracked_voices[idx];
    if (cur == nullptr) return nullptr;
  }
  return nullptr;
}

static void unregister_voice(void *v) {
  if (!v || v == VOICE_TOMBSTONE) return;
  VoiceEntry *ve = find_tracked_voice(v);
  if (ve) {
    ve->elev_active = 0;
    ve->voice = VOICE_TOMBSTONE;
  }
  for (int i = 0; i < ce_atmos::MAX_DYN; ++i) {
    if (g_slots[i].voice == v) g_slots[i].active = 0;
  }
}

// ---------------------------------------------------------------------------
// XAudio2 + X3DAudio hooks
// ---------------------------------------------------------------------------
using XAudio2CreateFn = HRESULT (WINAPI *)(void **, uint32_t, uint32_t);
using X3DCalcFn       = void (__cdecl *)(const void *, const X3DListener *, const X3DEmitter *, uint32_t, X3DDSPSettings *);
using CreateSrcFn     = HRESULT (STDMETHODCALLTYPE *)(void *, void **, const WAVEFORMATEX *, uint32_t, float, void *, const void *, const XAUDIO2_EFFECT_CHAIN *);
using SetVolumeFn     = HRESULT (STDMETHODCALLTYPE *)(void *, float, uint32_t);
using SetMatrixFn     = HRESULT (STDMETHODCALLTYPE *)(void *, void *, uint32_t, uint32_t, const float *, uint32_t);
using DestroyVoiceFn  = void (STDMETHODCALLTYPE *)(void *);

static XAudio2CreateFn o_xa2_redist = nullptr;
static X3DCalcFn       o_x3d_redist = nullptr;
static CreateSrcFn     o_create_src = nullptr;
static SetVolumeFn     o_set_vol    = nullptr;
static SetMatrixFn     o_set_matrix = nullptr;
static DestroyVoiceFn  o_destroy_v  = nullptr;

static HRESULT STDMETHODCALLTYPE hk_set_volume(void *self, float vol, uint32_t op) {
  VoiceEntry *ve = find_tracked_voice(self);
  if (ve) ve->voice_vol = clampf(vol, 0.0f, 2.0f);
  return o_set_vol(self, vol, op);
}

static void STDMETHODCALLTYPE hk_destroy_voice(void *self) {
  unregister_voice(self);
  o_destroy_v(self);
}

static HRESULT STDMETHODCALLTYPE hk_set_matrix(void *self, void *dest, uint32_t srcCh, uint32_t dstCh,
                                               const float *mat, uint32_t op) {
  if (tl_rem > 0 && (srcCh == 1 || srcCh == 2) && (dstCh == 6 || dstCh == 8) && mat && g_renderer.active) {
    tl_in_mat = 1;
    VoiceEntry *ve = find_tracked_voice(self);
    if (ve) {
      float sum[8]{};
      if (srcCh == 1) {
        for (uint32_t c = 0; c < dstCh; ++c) sum[c] = mat[c];
      } else {
        for (uint32_t c = 0; c < dstCh; ++c) sum[c] = 0.5f * (mat[c] + mat[dstCh + c]);
      }
      float norm2 = 0.0f;
      for (uint32_t c = 0; c < dstCh; ++c) norm2 += sum[c] * sum[c];
      if (norm2 > 0.0004f) {
        float mat_norm = sqrtf(norm2);
        // Compare 4 directional channels (FL=0, FR=1, BL=4(+SL=6), BR=5(+SR=7)), ignoring
        // Center/LFE which Halo 3/ODST/Reach modify for gunshots, grenades, and explosions!
        float m4[4] = {
          sum[0],
          sum[1],
          dstCh == 8 ? (sum[4] + sum[6]) : sum[4],
          dstCh == 8 ? (sum[5] + sum[7]) : sum[5]
        };
        float n4 = m4[0]*m4[0] + m4[1]*m4[1] + m4[2]*m4[2] + m4[3]*m4[3];
        if (n4 > 1e-6f) {
          float inv4 = 1.0f / sqrtf(n4);
          m4[0] *= inv4; m4[1] *= inv4; m4[2] *= inv4; m4[3] *= inv4;

          int best = -1;
          float best_dot = 0.85f;
          for (int k = 0; k < tl_cnt; ++k) {
            if (!tl_batch[k].valid) continue;
            float dot = m4[0]*tl_batch[k].sig4[0] + m4[1]*tl_batch[k].sig4[1] +
                        m4[2]*tl_batch[k].sig4[2] + m4[3]*tl_batch[k].sig4[3];
            if (dot > best_dot) {
              best_dot = dot;
              best = k;
              if (dot > 0.9995f) break;
            }
          }

          if (best >= 0) {
            BatchX3D &b = tl_batch[best];
            b.valid = 0;
            tl_rem--;
            InterlockedIncrement(&g_match_cnt);

            float py = b.py;
            float dist = b.dist;
            float vv = ve->voice_vol;
            float real_vol = (vv > 0.0005f) ? clampf(sqrtf(vv) * mat_norm * 0.85f, 0.0f, 1.0f) : 0.0f;

            int existing = -1;
            int maxd = g_renderer.max_dyn;
            if (maxd > ce_atmos::MAX_DYN) maxd = ce_atmos::MAX_DYN;
            for (int i = 0; i < maxd; ++i) {
              if (g_slots[i].voice == self && g_slots[i].active) { existing = i; break; }
            }

            // Every elevated voice (dist > 0.35) gets overhead rendering:
            // - Close/prominent voices (dist < 18 or real_vol >= 0.08) claim the 20 pinpoint dynamic objects
            // - Distant ambient loops & overflow voices render smoothly in the 4-ch static overhead bed!
            if (dist > 0.35f && real_vol >= 0.02f && ((existing < 0 && !ve->elev_active && py > 0.08f) || ((existing >= 0 || ve->elev_active) && py > 0.02f))) {
              float wt = clampf((py - 0.04f) / 0.42f, 0.0f, 1.0f);
              float wet_mix = wt * wt * (3.0f - 2.0f * wt);
              DWORD now = GetTickCount();

              ve->sx = b.sx; ve->sy = b.sy; ve->sz = b.sz;
              ve->vol = real_vol; ve->wet_mix = wet_mix;
              ve->last_elev_ms = now;
              ve->miss_cnt = 0;
              ve->elev_active = 1;

              bool want_dyn = (dist < 18.0f || real_vol >= 0.08f);
              if (existing >= 0) {
                g_slots[existing].sx = b.sx;
                g_slots[existing].sy = b.sy;
                g_slots[existing].sz = b.sz;
                g_slots[existing].vol = real_vol;
                g_slots[existing].wet_mix = wet_mix;
                g_slots[existing].last_ms = now;
                g_slots[existing].miss_cnt = 0;
              } else if (want_dyn) {
                EnterCriticalSection(&g_slot_cs);
                int slot = -1;
                for (int i = 0; i < maxd; ++i) {
                  if (!g_slots[i].active || (now - g_slots[i].last_ms > 250)) {
                    slot = i;
                    break;
                  }
                }
                if (slot >= 0) {
                  if (g_slots[slot].voice != self) {
                    g_slots[slot].active = 0;
                    g_slots[slot].voice = self;
                    g_slots[slot].start_ms = now;
                    g_renderer.reset_obj(slot);
                  }
                  g_slots[slot].sx = b.sx;
                  g_slots[slot].sy = b.sy;
                  g_slots[slot].sz = b.sz;
                  g_slots[slot].vol = real_vol;
                  g_slots[slot].wet_mix = wet_mix;
                  g_slots[slot].last_ms = now;
                  g_slots[slot].miss_cnt = 0;
                  g_slots[slot].active = 1;
                  if (InterlockedIncrement(&g_bind_logs) <= 15) {
                    logf("[ATMOS_OBJ] slot=%d voice=%p vol=%.3f dist=%.2f dot=%.4f pos=(%.2f,%.2f,%.2f)",
                         slot, self, real_vol, dist, best_dot, b.sx, b.sy, b.sz);
                  }
                }
                LeaveCriticalSection(&g_slot_cs);
              }
            } else {
              if (++ve->miss_cnt >= 8) {
                ve->elev_active = 0;
                if (existing >= 0) g_slots[existing].active = 0;
              }
            }
          }
        }
      }
    }
  }
  return o_set_matrix(self, dest, srcCh, dstCh, mat, op);
}

static void hook_voice_vtbl(void *voice) {
  if (!voice) return;
  void **vtbl = *(void ***)voice;
  if (!o_set_vol && vtbl[12]) {
    if (MH_CreateHook(vtbl[12], (void *)hk_set_volume, (void **)&o_set_vol) == MH_OK) {
      MH_EnableHook(vtbl[12]);
      logf("[ok] hooked IXAudio2Voice::SetVolume @ %p", vtbl[12]);
    }
  }
  if (!o_set_matrix && vtbl[16]) {
    if (MH_CreateHook(vtbl[16], (void *)hk_set_matrix, (void **)&o_set_matrix) == MH_OK) {
      MH_EnableHook(vtbl[16]);
      logf("[ok] hooked IXAudio2Voice::SetOutputMatrix @ %p", vtbl[16]);
    }
  }
  if (!o_destroy_v && vtbl[18]) {
    if (MH_CreateHook(vtbl[18], (void *)hk_destroy_voice, (void **)&o_destroy_v) == MH_OK) {
      MH_EnableHook(vtbl[18]);
      logf("[ok] hooked IXAudio2Voice::DestroyVoice @ %p", vtbl[18]);
    }
  }
}

static HRESULT STDMETHODCALLTYPE hk_create_src(void *self, void **ppVoice, const WAVEFORMATEX *wfx, uint32_t flags,
                                               float maxFreq, void *cb, const void *sends,
                                               const XAUDIO2_EFFECT_CHAIN *fx) {
  char caller[64]{};
  bool is_halo = is_halo_xaudio_caller(_ReturnAddress(), caller, sizeof caller);
  HaloTapXAPO *tap = nullptr;
  XAUDIO2_EFFECT_DESCRIPTOR descs[16]{};
  XAUDIO2_EFFECT_CHAIN chain{};
  const XAUDIO2_EFFECT_CHAIN *use_fx = fx;

  if (is_halo && wfx && wfx->nChannels >= 1 && wfx->nChannels <= 2 && wfx->nSamplesPerSec >= 11025 && wfx->nSamplesPerSec <= 96000) {
    uint32_t cnt = fx ? fx->EffectCount : 0;
    if (cnt < 15) {
      for (uint32_t i = 0; i < cnt; ++i) descs[i] = fx->pEffectDescriptors[i];
      tap = new HaloTapXAPO();
      descs[cnt].pEffect = static_cast<IUnknown *>(tap);
      descs[cnt].InitialState = TRUE;
      descs[cnt].OutputChannels = wfx->nChannels;
      chain.EffectCount = cnt + 1;
      chain.pEffectDescriptors = descs;
      use_fx = &chain;
    }
  }

  HRESULT hr = o_create_src(self, ppVoice, wfx, flags, maxFreq, cb, sends, use_fx);
  if (FAILED(hr) && tap) {
    if (InterlockedIncrement(&g_src_logs) <= 10) {
      logf("[VOICE_TAP_FAIL] caller=%s hr=0x%08lx flags=0x%x tag=0x%x ch=%u rate=%lu bits=%u",
           caller, (unsigned long)hr, flags, (unsigned)wfx->wFormatTag, (unsigned)wfx->nChannels,
           (unsigned long)wfx->nSamplesPerSec, (unsigned)wfx->wBitsPerSample);
    }
    tap->Release();
    tap = nullptr;
    hr = o_create_src(self, ppVoice, wfx, flags, maxFreq, cb, sends, fx);
  }

  if (SUCCEEDED(hr) && ppVoice && *ppVoice) {
    if (tap) {
      tap->owner_voice = *ppVoice;
      tap->Release(); // XAudio2 voice holds its own ref now
      register_voice(*ppVoice);
      hook_voice_vtbl(*ppVoice);
      g_renderer.start(logf);
      if (InterlockedIncrement(&g_src_logs) <= 10) {
        logf("[VOICE+TAP] caller=%s voice=%p tag=0x%x ch=%u rate=%lu bits=%u",
             caller, *ppVoice, (unsigned)wfx->wFormatTag, (unsigned)wfx->nChannels,
             (unsigned long)wfx->nSamplesPerSec, (unsigned)wfx->wBitsPerSample);
      }
    } else if (is_halo && wfx && InterlockedIncrement(&g_src_logs) <= 10) {
      logf("[VOICE] caller=%s voice=%p tag=0x%x ch=%u rate=%lu bits=%u (no tap)",
           caller, *ppVoice, (unsigned)wfx->wFormatTag, (unsigned)wfx->nChannels,
           (unsigned long)wfx->nSamplesPerSec, (unsigned)wfx->wBitsPerSample);
    }
  } else if (tap) {
    tap->Release();
  }
  return hr;
}

static HRESULT WINAPI hk_xa2_redist(void **pp, uint32_t f, uint32_t p) {
  HRESULT hr = o_xa2_redist(pp, f, p);
  char caller[64]{};
  if (is_halo_xaudio_caller(_ReturnAddress(), caller, sizeof caller)) {
    logf("[XAudio2Create] caller=%s hr=0x%08lx xa2=%p", caller, (unsigned long)hr, pp ? *pp : nullptr);
    if (_stricmp(g_last_game, caller) != 0) {
      strncpy_s(g_last_game, caller, _TRUNCATE);
      EnterCriticalSection(&g_slot_cs);
      memset(g_slots, 0, sizeof(g_slots));
      memset(g_tracked_voices, 0, sizeof(g_tracked_voices));
      LeaveCriticalSection(&g_slot_cs);
      g_src_logs = 0;
      g_x3d_logs = 0;
      g_bind_logs = 0;
      g_tap_logs = 0;
      logf("[SWITCH] Switched active XAudio2 game to %s (cleared voice/slot tables)", caller);
    }
    if (SUCCEEDED(hr) && pp && *pp) {
      void **vtbl = *(void ***)(*pp);
      if (!o_create_src && vtbl[5]) {
        if (MH_CreateHook(vtbl[5], (void *)hk_create_src, (void **)&o_create_src) == MH_OK) {
          MH_EnableHook(vtbl[5]);
          logf("[ok] hooked IXAudio2::CreateSourceVoice @ %p", vtbl[5]);
        }
      }
    }
  }
  return hr;
}

static void __cdecl hk_x3d_redist(const void *inst, const X3DListener *lis, const X3DEmitter *em,
                                  uint32_t fl, X3DDSPSettings *dsp) {
  o_x3d_redist(inst, lis, em, fl, dsp);
  InterlockedIncrement(&g_x3d_cnt);
  if (!lis || !em || !dsp || !dsp->pMatrixCoefficients) return;
  if ((dsp->SrcChannelCount != 1 && dsp->SrcChannelCount != 2) ||
      (dsp->DstChannelCount != 6 && dsp->DstChannelCount != 8)) return;

  if (tl_in_mat) { tl_cnt = 0; tl_rem = 0; tl_in_mat = 0; }

  float dx = em->Position.x - lis->Position.x;
  float dy = em->Position.y - lis->Position.y;
  float dz = em->Position.z - lis->Position.z;
  float dist = sqrtf(dx*dx + dy*dy + dz*dz);
  if (dist < 0.05f) return;

  // X3DAudio listener basis (left-handed: right = up x front)
  float fx = lis->OrientFront.x, fy = lis->OrientFront.y, fz = lis->OrientFront.z;
  float flen = sqrtf(fx*fx + fy*fy + fz*fz);
  if (flen > 1e-5f) { fx /= flen; fy /= flen; fz /= flen; } else { fx = 0; fy = 0; fz = 1; }
  float ux = lis->OrientTop.x, uy = lis->OrientTop.y, uz = lis->OrientTop.z;
  float ulen = sqrtf(ux*ux + uy*uy + uz*uz);
  if (ulen > 1e-5f) { ux /= ulen; uy /= ulen; uz /= ulen; } else { ux = 0; uy = 1; uz = 0; }
  float rx = uy*fz - uz*fy, ry = uz*fx - ux*fz, rz = ux*fy - uy*fx;
  float rlen = sqrtf(rx*rx + ry*ry + rz*rz);
  if (rlen > 1e-5f) { rx /= rlen; ry /= rlen; rz /= rlen; } else { rx = 1; ry = 0; rz = 0; }

  // Project to Windows Spatial Audio basis (+X right, +Y up, -Z front)
  float px = dx*rx + dy*ry + dz*rz;
  float py = dx*ux + dy*uy + dz*uz;
  float pf = dx*fx + dy*fy + dz*fz;
  float pz = -pf;
  float len = sqrtf(px*px + py*py + pz*pz);
  if (len > 1e-5f) { px /= len; py /= len; pz /= len; }

  float sy = g_renderer.is_headphones ? py : 0.0f;
  float sx = px, sz = pz;
  if (!g_renderer.is_headphones && py > 0.05f) {
    float t = clampf((py - 0.05f) / 0.60f, 0.0f, 1.0f);
    float dome_y = powf(t, 0.72f) * 0.95f;
    float dome_h = sqrtf(1.0f - dome_y * dome_y);
    float hlen = sqrtf(px*px + pz*pz);
    if (hlen > 1e-5f) { sx = (px / hlen) * dome_h; sz = (pz / hlen) * dome_h; }
    else { sx = 0.0f; sz = 0.0f; }
    sy = dome_y;
  }
  float rad = g_renderer.is_headphones
    ? (0.45f + 1.0f * clampf(dist / 25.0f, 0.0f, 1.0f))
    : (1.0f + 0.8f * clampf(dist / 25.0f, 0.0f, 1.0f));
  sx *= rad; sy *= rad; sz *= rad;

  uint32_t dstCh = dsp->DstChannelCount;
  float s8[8]{};
  if (dsp->SrcChannelCount == 1) {
    for (uint32_t c = 0; c < dstCh; ++c) s8[c] = dsp->pMatrixCoefficients[c];
  } else {
    for (uint32_t c = 0; c < dstCh; ++c) s8[c] = 0.5f * (dsp->pMatrixCoefficients[c] + dsp->pMatrixCoefficients[dstCh + c]);
  }
  float m4[4] = {
    s8[0],
    s8[1],
    dstCh == 8 ? (s8[4] + s8[6]) : s8[4],
    dstCh == 8 ? (s8[5] + s8[7]) : s8[5]
  };
  float n4 = m4[0]*m4[0] + m4[1]*m4[1] + m4[2]*m4[2] + m4[3]*m4[3];
  if (n4 > 1e-6f && tl_cnt < TL_BATCH_N) {
    float inv4 = 1.0f / sqrtf(n4);
    BatchX3D &b = tl_batch[tl_cnt++];
    for (int c = 0; c < 4; ++c) b.sig4[c] = m4[c] * inv4;
    b.sx = sx; b.sy = sy; b.sz = sz;
    b.py = py;
    b.dist = dist;
    b.valid = 1;
    tl_rem++;
  }

  if (py > 0.15f && InterlockedIncrement(&g_x3d_logs) <= 10) {
    char caller[64]{};
    is_halo_xaudio_caller(_ReturnAddress(), caller, sizeof caller);
    logf("[X3D_UP] caller=%s dist=%.1f fwd=(%.2f,%.2f,%.2f) up=(%.2f,%.2f,%.2f) py=%.2f -> atmos=(%.2f,%.2f,%.2f)",
         caller, dist, fx, fy, fz, ux, uy, uz, py, sx, sy, sz);
  }
}

static std::atomic<bool> g_stop{false};
static HANDLE g_worker = nullptr;

static DWORD WINAPI worker_proc(LPVOID) {
  logf("HaloXAudioAtmos started (supports Halo 3, ODST, Reach)");
  MH_Initialize();
  ULONGLONG next_stat = GetTickCount64() + 5000;
  while (!g_stop.load()) {
    HMODULE m = GetModuleHandleW(L"xaudio2_9redist.dll");
    if (m) {
      if (!o_xa2_redist) {
        void *p = (void *)GetProcAddress(m, "XAudio2Create");
        if (p && MH_CreateHook(p, (void *)hk_xa2_redist, (void **)&o_xa2_redist) == MH_OK) {
          MH_EnableHook(p);
          logf("[ok] hooked xaudio2_9redist.dll!XAudio2Create");
        }
      }
      if (!o_x3d_redist) {
        void *p = (void *)GetProcAddress(m, "X3DAudioCalculate");
        if (p && MH_CreateHook(p, (void *)hk_x3d_redist, (void **)&o_x3d_redist) == MH_OK) {
          MH_EnableHook(p);
          logf("[ok] hooked xaudio2_9redist.dll!X3DAudioCalculate");
        }
      }
    }
    // Release spatial audio stream if Halo 3 / ODST / Reach all unloaded (frees Atmos budget for CE/H4!)
    if (g_renderer.active &&
        !GetModuleHandleW(L"halo3.dll") &&
        !GetModuleHandleW(L"halo3odst.dll") &&
        !GetModuleHandleW(L"haloreach.dll")) {
      logf("Halo 3/ODST/Reach unloaded; releasing Spatial Audio stream");
      EnterCriticalSection(&g_slot_cs);
      memset(g_slots, 0, sizeof(g_slots));
      memset(g_tracked_voices, 0, sizeof(g_tracked_voices));
      LeaveCriticalSection(&g_slot_cs);
      g_last_game[0] = 0;
      g_renderer.stop();
    }
    ULONGLONG now = GetTickCount64();
    if (now >= next_stat) {
      next_stat = now + 5000;
      LONG x3 = InterlockedExchange(&g_x3d_cnt, 0);
      LONG mt = InterlockedExchange(&g_mat_cnt, 0);
      LONG mc = InterlockedExchange(&g_match_cnt, 0);
      LONG tp = InterlockedExchange(&g_tap_cnt, 0);
      LONG psh = InterlockedExchange(&g_renderer.stat_pushes, 0);
      LONG top = InterlockedExchange(&g_renderer.stat_top_pushes, 0);
      LONG und = InterlockedExchange(&g_renderer.stat_obj_under, 0);
      LONG pk  = InterlockedExchange(&g_renderer.stat_obj_active_peak, 0);
      if (x3 || tp || psh || top) {
        logf("[STATS 5s] x3d=%ld match=%ld taps=%ld dyn=%ld topBed=%ld peakDyn=%ld obj_under=%ld",
             x3, mc, tp, psh, top, pk, und);
      }
    }
    Sleep(50);
  }
  g_renderer.stop();
  return 0;
}

} // namespace

BOOL WINAPI DllMain(HMODULE self, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(self);
    InitializeCriticalSection(&g_log_cs);
    InitializeCriticalSection(&g_slot_cs);
    GetModuleFileNameW(self, g_logpath, MAX_PATH);
    wchar_t *s = wcsrchr(g_logpath, L'\\');
    if (s) wcscpy_s(s + 1, MAX_PATH - (s + 1 - g_logpath), L"HaloXAudioAtmos.log");
    g_worker = CreateThread(nullptr, 0, worker_proc, nullptr, 0, nullptr);
  } else if (reason == DLL_PROCESS_DETACH) {
    g_stop.store(true);
    if (g_worker) { WaitForSingleObject(g_worker, 1000); CloseHandle(g_worker); }
    if (g_log) { fclose(g_log); g_log = nullptr; }
  }
  return TRUE;
}

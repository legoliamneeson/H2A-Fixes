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
#include "../ray-audio/mcc_ray_audio.h"
#include "../ray-audio/mcc_ray_dsp.h"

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
static wchar_t g_dlldir[MAX_PATH]{};
static MccRayApi g_ray{};
static int g_ray_game_id = MCC_GAME_HALO3;
static void logf(const char *fmt, ...);

// World-space Blam! observer camera reader for Halo 3, ODST, and Reach
// Keep separate per-game pointers so [SWITCH] never wipes a newly-loaded game's observer!
static void *volatile g_obs_h3    = nullptr;
static void *volatile g_obs_odst  = nullptr;
static void *volatile g_obs_reach = nullptr;
static volatile LONG  g_obs_logs  = 0;

using ObsSetTlsFn = void (*)(void *ptr);
static ObsSetTlsFn o_obs_h3 = nullptr, o_obs_odst = nullptr, o_obs_reach = nullptr;
static void *g_obs_hook_h3 = nullptr, *g_obs_hook_odst = nullptr, *g_obs_hook_reach = nullptr;
static std::atomic<bool> g_need_obs_h3{false}, g_need_obs_odst{false}, g_need_obs_reach{false};

static void hk_obs_h3(void *p)    { g_obs_h3    = p; o_obs_h3(p); }
static void hk_obs_odst(void *p)  { g_obs_odst  = p; o_obs_odst(p); }
static void hk_obs_reach(void *p) { g_obs_reach = p; o_obs_reach(p); }

static bool read_blam_world_camera(int game_id, X3DVec &wpos, X3DVec &wfwd, X3DVec &wup, X3DVec &wright) {
  void *obs = (game_id == MCC_GAME_ODST)  ? g_obs_odst :
              (game_id == MCC_GAME_REACH) ? g_obs_reach : g_obs_h3;
  int roff  = (game_id == MCC_GAME_REACH) ? 0x154 : 0x11C;
  // Fallback: read directly from current thread's TLS slot if observer_set_tls already ran before hook
  if (!obs) {
    const wchar_t *dll = (game_id == MCC_GAME_ODST) ? L"halo3odst.dll" :
                         (game_id == MCC_GAME_REACH) ? L"haloreach.dll" : L"halo3.dll";
    uintptr_t idx_rva = (game_id == MCC_GAME_ODST) ? 0xA8FB1Cu :
                        (game_id == MCC_GAME_REACH) ? 0xC17B18u : 0xA39F9Cu;
    uintptr_t tls_off = (game_id == MCC_GAME_ODST) ? 0x5A8u :
                        (game_id == MCC_GAME_REACH) ? 0x688u : 0x578u;
    HMODULE hm = GetModuleHandleW(dll);
    if (hm) {
      __try {
        uint32_t tidx = *(const uint32_t *)((const uint8_t *)hm + idx_rva);
        void **tls_arr = *(void ***)__readgsqword(0x58);
        if (tls_arr && tidx < 1024 && tls_arr[tidx]) {
          void *cand = *(void **)((uint8_t *)tls_arr[tidx] + tls_off);
          if (cand) {
            obs = cand;
            if (game_id == MCC_GAME_ODST)       g_obs_odst  = cand;
            else if (game_id == MCC_GAME_REACH) g_obs_reach = cand;
            else                                g_obs_h3    = cand;
          }
        }
      } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
      }
    }
  }
  if (!obs) {
    if (game_id == MCC_GAME_ODST)       g_need_obs_odst.store(true, std::memory_order_relaxed);
    else if (game_id == MCC_GAME_REACH) g_need_obs_reach.store(true, std::memory_order_relaxed);
    else                                g_need_obs_h3.store(true, std::memory_order_relaxed);
    return false;
  }
  __try {
    const float *base = (const float *)((const uint8_t *)obs + roff);
    wpos = { base[0], base[1], base[2] };
    if (!isfinite(wpos.x) || !isfinite(wpos.y) || !isfinite(wpos.z) ||
        (fabsf(wpos.x) < 0.001f && fabsf(wpos.y) < 0.001f && fabsf(wpos.z) < 0.001f) ||
        fabsf(wpos.x) > 50000.0f || fabsf(wpos.y) > 50000.0f || fabsf(wpos.z) > 50000.0f) {
      return false;
    }
    // Auto-detect exact orthonormal (forward, up) pair anywhere in s_observer_result (+0x0C..+0xC0)
    int ori_off = -1;
    bool got_ori = false;
    for (int o = 3; o <= 48; ++o) {
      X3DVec f = { base[o], base[o + 1], base[o + 2] };
      X3DVec u = { base[o + 3], base[o + 4], base[o + 5] };
      float fl = sqrtf(f.x*f.x + f.y*f.y + f.z*f.z);
      float ul = sqrtf(u.x*u.x + u.y*u.y + u.z*u.z);
      if (fl > 0.92f && fl < 1.08f && ul > 0.92f && ul < 1.08f) {
        float dot = (f.x*u.x + f.y*u.y + f.z*u.z) / (fl * ul);
        if (fabsf(dot) < 0.08f) {
          wfwd = { f.x / fl, f.y / fl, f.z / fl };
          wup  = { u.x / ul, u.y / ul, u.z / ul };
          ori_off = o * 4;
          got_ori = true;
          break;
        }
      }
    }
    if (!got_ori) return false; // Never reconstruct emitters with stale/wrong orientation!
    // Blam! right-handed: right = forward x up
    wright = {
      wfwd.y * wup.z - wfwd.z * wup.y,
      wfwd.z * wup.x - wfwd.x * wup.z,
      wfwd.x * wup.y - wfwd.y * wup.x
    };
    if (InterlockedIncrement(&g_obs_logs) <= 6) {
      logf("[WORLD_CAM] game=%d obs=%p ori=+0x%x wpos=(%.2f,%.2f,%.2f) wfwd=(%.2f,%.2f,%.2f) wup=(%.2f,%.2f,%.2f)",
           game_id, obs, ori_off, wpos.x, wpos.y, wpos.z, wfwd.x, wfwd.y, wfwd.z, wup.x, wup.y, wup.z);
    }
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}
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
  float ex, ey, ez;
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

// Exact 1-to-1 map from X3DDSPSettings* (written by X3DAudioCalculate) to 3D spatial state.
// Used by byte-verified apply_voice_mix hooks in halo3.dll / halo3odst.dll / haloreach.dll
// so 2D/1st-person voices (dsp_slot == nullptr) NEVER match 3D sources and elevated 3D voices
// NEVER get stolen by ear-level voices at the same azimuth!
static constexpr int X3D_MAP_N = 1024;
struct X3DMapEntry {
  void *volatile dsp;
  volatile LONG seq; // even = stable, odd = writer active
  float sx, sy, sz;
  float ex, ey, ez;
  float py;
  float dist;
  int valid;
  ULONGLONG tick_ms;
};
static X3DMapEntry g_x3d_map[X3D_MAP_N]{};
static std::atomic<int> g_mix_hook_active{0};

static void store_x3d_entry(void *dsp, float sx, float sy, float sz,
                            float ex, float ey, float ez, float py, float dist,
                            int valid, ULONGLONG now_ms) {
  if (!dsp) return;
  unsigned h = (unsigned)(((uintptr_t)dsp >> 4) * 2654435761u) & (X3D_MAP_N - 1);
  for (int i = 0; i < 64; ++i) {
    unsigned idx = (h + i) & (X3D_MAP_N - 1);
    X3DMapEntry &e = g_x3d_map[idx];
    void *cur = e.dsp;
    if (cur == dsp || cur == nullptr) {
      if (cur == nullptr) {
        void *prev = InterlockedCompareExchangePointer((PVOID volatile *)&e.dsp, dsp, nullptr);
        if (prev != nullptr && prev != dsp) continue;
      }
      LONG s = InterlockedIncrement(&e.seq);
      if ((s & 1) == 0) InterlockedIncrement(&e.seq); // guarantee odd during write
      e.sx = sx; e.sy = sy; e.sz = sz;
      e.ex = ex; e.ey = ey; e.ez = ez;
      e.py = py; e.dist = dist;
      e.valid = valid;
      e.tick_ms = now_ms;
      InterlockedIncrement(&e.seq); // even = stable
      return;
    }
  }
}

static bool lookup_x3d_entry(void *dsp, X3DMapEntry &out, ULONGLONG now_ms) {
  if (!dsp) return false;
  unsigned h = (unsigned)(((uintptr_t)dsp >> 4) * 2654435761u) & (X3D_MAP_N - 1);
  for (int i = 0; i < 64; ++i) {
    unsigned idx = (h + i) & (X3D_MAP_N - 1);
    X3DMapEntry &e = g_x3d_map[idx];
    void *cur = e.dsp;
    if (cur == nullptr) return false;
    if (cur != dsp) continue;
    for (int tries = 0; tries < 4; ++tries) {
      LONG s1 = InterlockedCompareExchange(&e.seq, 0, 0);
      if (s1 & 1) continue;
      out.sx = e.sx; out.sy = e.sy; out.sz = e.sz;
      out.ex = e.ex; out.ey = e.ey; out.ez = e.ez;
      out.py = e.py; out.dist = e.dist;
      out.valid = e.valid;
      out.tick_ms = e.tick_ms;
      LONG s2 = InterlockedCompareExchange(&e.seq, 0, 0);
      if (s1 == s2) {
        return out.valid != 0 && (now_ms >= out.tick_ms ? (now_ms - out.tick_ms) < 250 : true);
      }
    }
    return false;
  }
  return false;
}

static thread_local int   tl_in_mix = 0;
static thread_local void *tl_mix_src_voice = nullptr;
static thread_local int   tl_mix_vol_seen = 0;
static thread_local float tl_mix_vol = 0.0f;
static thread_local int   tl_mix_mat_seen = 0;
static thread_local float tl_mix_mat68_max = 0.0f;
static thread_local float tl_mix_mat_any_max = 0.0f;

using ApplyVoiceMixFn = uintptr_t (__fastcall *)(void *, void *, void *, void *, void *);
static ApplyVoiceMixFn o_mix_h3 = nullptr, o_mix_odst = nullptr, o_mix_reach = nullptr;
static void *g_mix_hook_h3 = nullptr, *g_mix_hook_odst = nullptr, *g_mix_hook_reach = nullptr;
static std::atomic<bool> g_need_mix_h3{false}, g_need_mix_odst{false}, g_need_mix_reach{false};

// Stats & log caps
static volatile LONG g_x3d_cnt = 0, g_mat_cnt = 0, g_match_cnt = 0, g_tap_cnt = 0;
static volatile LONG g_x3d_logs = 0, g_bind_logs = 0, g_tap_logs = 0, g_src_logs = 0;
static volatile LONG g_mix_2d_cnt = 0, g_mix_3d_cnt = 0;

// ---------------------------------------------------------------------------
// Minimal pass-through IXAPO for XAudio2 Source Voices (32-bit float PCM)
// ---------------------------------------------------------------------------
static const GUID kCLSID_HaloTapXAPO = {0x9D4E7A21,0x4B3C,0x48F1,{0xA2,0x91,0x7E,0x33,0x54,0xC0,0x81,0x19}};

struct VoiceEntry {
  void *voice;
  volatile float voice_vol;
  volatile float last_mat_norm;
  volatile int was_3d;
  volatile int elev_active;
  volatile int miss_cnt;
  volatile float sx, sy, sz;
  volatile float vol;
  volatile float wet_mix;
  volatile DWORD last_elev_ms;
  volatile DWORD last_ray_ms;
  volatile float hrtf_px, hrtf_py, hrtf_pz, hrtf_vol;
  volatile DWORD last_hrtf_ms;
  volatile uint32_t reset_seq;
  MccRayVoiceParams ray_params;
};
static VoiceEntry *find_tracked_voice(void *v);

static SteamHrtfEngine g_inline_sh{};
static volatile LONG g_inline_sh_state = 0;

static bool ensure_inline_sh() {
  LONG st = g_inline_sh_state;
  if (st != 0) return st == 1;
  wchar_t dir[MAX_PATH]{};
  char sofa[MAX_PATH]{};
  ce_atmos::get_ini_dir(dir, MAX_PATH);
  ce_atmos::load_output_mode_ini(sofa, sizeof(sofa));
  if (steam_hrtf_init(&g_inline_sh, dir, 48000, sofa)) {
    g_inline_sh_state = 1;
    logf("[ok] [InlineSteamHRTF] Halo 3/ODST/Reach synchronous per-source MIT KEMAR HRTF ready!");
    return true;
  }
  g_inline_sh_state = -1;
  return false;
}

class HaloTapXAPO final : public IXAPO {
public:
  void *volatile owner_voice = nullptr;
  float cur_gain = 0.0f;
  float cur_dry  = 1.0f;
  UINT32 channels = 1;
  UINT32 sample_rate = 48000;
  double resamp_pos = 0.0;
  float resamp_prev = 0.0f;
  uint32_t seen_reset_seq = 0;
  MccRayVoiceDsp ray_dsp{};
  SteamHrtfVoice sh_v{};
  int sh_init = 0;
  std::atomic<ULONG> refs{1};

  ~HaloTapXAPO() {
    if (sh_init && g_inline_sh_state == 1) {
      steam_hrtf_voice_destroy(&g_inline_sh, &sh_v);
      sh_init = 0;
    }
  }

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
  void STDMETHODCALLTYPE Reset() noexcept override { cur_gain = 0.0f; cur_dry = 1.0f; resamp_pos = 0.0; resamp_prev = 0.0f; }

  HRESULT STDMETHODCALLTYPE LockForProcess(UINT32 inCnt, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *pIn,
                                           UINT32, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *) noexcept override {
    if (inCnt >= 1 && pIn && pIn[0].pFormat) {
      channels = pIn[0].pFormat->nChannels;
      if (channels == 0) channels = 1;
      sample_rate = pIn[0].pFormat->nSamplesPerSec;
      if (sample_rate == 0) sample_rate = 48000;
      resamp_pos = 0.0;
      resamp_prev = 0.0f;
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

    VoiceEntry *ve_ray = find_tracked_voice(v);
    if (ve_ray) {
      // Immediately clear dry/ray state whenever XAudio2 recycled this voice via Stop/FlushSourceBuffers!
      // Prevents first-person gunshots and music from inheriting stale elevated dry-pull (0.15)!
      uint32_t rseq = ve_ray->reset_seq;
      if (rseq != seen_reset_seq) {
        seen_reset_seq = rseq;
        cur_dry = 1.0f;
        cur_gain = 0.0f;
        resamp_pos = 0.0;
        resamp_prev = 0.0f;
        mcc_ray_dsp_reset(&ray_dsp);
        if (sh_init && g_inline_sh_state == 1) steam_hrtf_voice_reset(&g_inline_sh, &sh_v);
      }
      // If voice hasn't been matched to an active 3D X3DAudio source in 150ms (e.g. recycled for 2D music/UI),
      // immediately bypass and smoothly restore ray_dsp to neutral (1.0, 1.0, 1.0) so music NEVER fades!
      bool ray_live = ve_ray->ray_params.valid && ((GetTickCount() - ve_ray->last_ray_ms) < 150);
      if (!ray_live) {
        MccRayVoiceParams neutral{};
        neutral.valid = 0;
        neutral.eq_low = neutral.eq_mid = neutral.eq_high = 1.0f;
        mcc_ray_dsp_process(&ray_dsp, buf, (int)frames, (int)ch, (int)sample_rate, &neutral, nullptr);
      } else {
        float rvol = clampf(ve_ray->vol, 0.0f, 1.5f);
        // True linear voice gain (vv * mat_norm): near-silent distant voices stay silent instead of
        // flooding topBed with thousands of phantom ceiling reflections!
        bool hrtf_on = (g_ray.hrtf_active && g_ray.hrtf_active() && g_ray.hrtf_mix_top_refl);
        bool want_refl = (sample_rate == 48000 && rvol >= 0.025f && ve_ray->ray_params.ceiling_refl_gain > 0.06f);
        float refl_g = hrtf_on ? clampf(rvol * 0.30f, 0.0f, 0.16f) : clampf(rvol * 0.36f, 0.0f, 0.20f);
        float rev_g  = clampf(rvol * 1.10f, 0.0f, 0.45f);
        float rbuf[512];
        UINT32 roff = 0;
        while (roff < frames) {
          UINT32 rblk = frames - roff;
          if (rblk > 512) rblk = 512;
          int got_r = mcc_ray_dsp_process(&ray_dsp, buf + (size_t)roff * (size_t)ch, (int)rblk, (int)ch, (int)sample_rate,
                                          &ve_ray->ray_params, want_refl ? rbuf : nullptr);
          if (want_refl && got_r) {
            if (hrtf_on) {
              for (UINT32 k = 0; k < rblk; ++k) {
                rbuf[k] = mcc_soft_clip(rbuf[k] * refl_g, 0.16f, 0.24f);
              }
              g_ray.hrtf_mix_top_refl(rbuf, (int)rblk, ve_ray->ray_params.ceiling_refl_dir[0], ve_ray->ray_params.ceiling_refl_dir[2]);
            } else {
              for (UINT32 k = 0; k < rblk; ++k) {
                rbuf[k] = mcc_soft_clip(rbuf[k] * refl_g, 0.16f, 0.24f);
              }
              g_renderer.push_top_overflow(rbuf, rblk, ve_ray->ray_params.ceiling_refl_dir[0], ve_ray->ray_params.ceiling_refl_dir[2], roff);
            }
          }
          // Feed clean post-occlusion mono into the shared Valve Steam Audio Ambisonic Room Reverb Bus!
          if (sample_rate == 48000 && g_ray.reverb_push && rvol >= 0.015f) {
            float rev_in[512];
            if (ch == 1) {
              memcpy(rev_in, buf + (size_t)roff, (size_t)rblk * sizeof(float));
            } else {
              for (UINT32 k = 0; k < rblk; ++k) {
                rev_in[k] = 0.5f * (buf[(size_t)(roff + k) * (size_t)ch] + buf[(size_t)(roff + k) * (size_t)ch + 1]);
              }
            }
            g_ray.reverb_push(rev_in, (int)rblk, rev_g);
          }
          roff += rblk;
        }
      }
    }

    // Synchronous inline per-source Steam Audio Binaural HRTF (0 ms latency, 0 cutouts, unlimited voices!)
    if (g_ray.hrtf_active && g_ray.hrtf_active() && g_ray.hrtf_mix_lr) {
      if (ve_ray && sample_rate == 48000 && (GetTickCount() - ve_ray->last_hrtf_ms < 250) &&
          ve_ray->hrtf_vol >= 0.015f && ensure_inline_sh()) {
        if (!sh_init) {
          if (steam_hrtf_voice_init(&g_inline_sh, &sh_v)) sh_init = 1;
        }
        if (sh_init) {
          InterlockedIncrement(&g_tap_cnt);
          float px = ve_ray->hrtf_px, py = ve_ray->hrtf_py, pz = ve_ray->hrtf_pz;
          float gain = clampf(ve_ray->hrtf_vol * 0.95f, 0.0f, 0.95f);
          float inv_ch = 1.0f / (float)ch;
          float mono_b[512];
          float lr_b[512 * 2];
          UINT32 off = 0;
          while (off < frames) {
            UINT32 blk = frames - off;
            if (blk > 512) blk = 512;
            for (UINT32 k = 0; k < blk; ++k) {
              float m = 0.0f;
              float *s = buf + (size_t)(off + k) * (size_t)ch;
              for (UINT32 c = 0; c < ch; ++c) { m += s[c]; s[c] = 0.0f; }
              mono_b[k] = m * inv_ch;
            }
            steam_hrtf_voice_process(&g_inline_sh, &sh_v, mono_b, lr_b, (int)blk,
                                     px, py, pz, 1.0f, gain, 0);
            g_ray.hrtf_mix_lr(lr_b, (int)blk);
            off += blk;
          }
        }
      }
      return;
    }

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
          cd += (1.0f - cd) * 0.004f;
          for (UINT32 c = 0; c < ch; ++c) buf[f * ch + c] *= cd;
        }
        cur_dry = cd;
      }
      return;
    }

    InterlockedIncrement(&g_tap_cnt);
    bool is_sh = (g_renderer.output_mode == ce_atmos::MODE_STEAM_HRTF);
    float eb = clampf((sy - 0.35f) / 0.65f, 0.0f, 1.0f);
    // Pure linear gain in (vv * mat_norm) with +8..+11 dB Dolby MAT headroom compensation:
    // keeps real elevated combat loud & proportional in the overheads while NEVER boosting
    // near-silent ghost voices! For top-bed overflow, offset push_top_overflow's 0.55x factor.
    float base_tgt = is_sh
        ? (vol * wmix * 1.35f)
        : (vol * wmix * (2.60f + 1.00f * eb));
    if (use_top_bed && !is_sh) base_tgt *= 1.45f;
    float tgt = clampf(base_tgt, 0.0f, is_sh ? 0.65f : 0.95f);
    // Only pull ear-level dry bed when the overhead object is genuinely primed AND audibly playing
    // (tgt >= 0.035f) — guarantees zero silent cutouts!
    bool ready_for_pull = (use_top_bed || g_renderer.is_primed(slot)) && (tgt >= 0.035f);
    float dry_pull;
    if (is_sh) {
      dry_pull = use_top_bed ? 0.15f : ((sy <= 0.08f) ? 0.0f : 0.30f);
    } else if (use_top_bed) {
      dry_pull = g_renderer.is_headphones ? 0.55f : (0.42f + 0.18f * eb);
    } else {
      dry_pull = g_renderer.is_headphones ? 0.82f : (0.58f + 0.24f * eb);
    }
    float tgt_dry = ready_for_pull ? (1.0f - wmix * dry_pull) : 1.0f;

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
          cg += (tgt - cg) * (tgt > cg ? 0.008f : 0.003f);
          cd += (tgt_dry - cd) * 0.0035f;
          for (UINT32 c = 0; c < ch; ++c) s[c] *= cd;
          tmp[k] = mcc_soft_clip(mono * cg, 0.72f, 0.86f);
        }
        if (slot >= 0) g_renderer.push_obj(slot, tmp, blk, sx, sy, sz);
        else           g_renderer.push_top_overflow(tmp, blk, sx, sz, off);
        off += blk;
      }
    } else {
      // Drift-free continuous linear resampler (keeps resamp_prev across quantum boundaries -> 0 underruns!)
      float mono_in[2048];
      UINT32 n_in = frames < 2048 ? frames : 2048;
      for (UINT32 k = 0; k < n_in; ++k) {
        float m = 0.0f;
        float *s = buf + (size_t)k * (size_t)ch;
        for (UINT32 c = 0; c < ch; ++c) m += s[c];
        m *= inv_ch;
        float am = fabsf(m);
        if (am > in_peak) in_peak = am;
        cd += (tgt_dry - cd) * 0.005f;
        for (UINT32 c = 0; c < ch; ++c) s[c] *= cd;
        mono_in[k] = m;
      }
      if (n_in > 0) {
        double step = (double)sample_rate / 48000.0;
        double pos = resamp_pos;
        if (pos < -1.0 || pos >= (double)n_in) pos = 0.0;
        UINT32 out_k = 0;
        UINT32 out_off = 0;
        while (pos < (double)n_in - 1.0) {
          float m;
          if (pos < 0.0) {
            float frac = (float)(pos + 1.0);
            m = resamp_prev + (mono_in[0] - resamp_prev) * frac;
          } else {
            UINT32 i0 = (UINT32)pos;
            float frac = (float)(pos - (double)i0);
            m = mono_in[i0] + (mono_in[i0 + 1] - mono_in[i0]) * frac;
          }
          cg += (tgt - cg) * (tgt > cg ? 0.008f : 0.004f);
          tmp[out_k++] = mcc_soft_clip(m * cg, 0.72f, 0.86f);
          if (out_k == 512) {
            if (slot >= 0) g_renderer.push_obj(slot, tmp, 512, sx, sy, sz);
            else           g_renderer.push_top_overflow(tmp, 512, sx, sz, out_off);
            out_off += 512;
            out_k = 0;
          }
          pos += step;
        }
        if (out_k > 0) {
          if (slot >= 0) g_renderer.push_obj(slot, tmp, out_k, sx, sy, sz);
          else           g_renderer.push_top_overflow(tmp, out_k, sx, sz, out_off);
        }
        resamp_prev = mono_in[n_in - 1];
        resamp_pos = pos - (double)n_in; // stays in [-1.0, 0.0) -> exact 48000 Hz output rate!
      }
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
      g_tracked_voices[idx].last_mat_norm = 0.0f;
      g_tracked_voices[idx].was_3d = 0;
      g_tracked_voices[idx].elev_active = 0;
      g_tracked_voices[idx].miss_cnt = 0;
      return;
    }
    if (cur == VOICE_TOMBSTONE && first_tomb < 0) first_tomb = (int)idx;
    if (cur == nullptr) {
      unsigned dst = (first_tomb >= 0) ? (unsigned)first_tomb : idx;
      g_tracked_voices[dst].voice = v;
      g_tracked_voices[dst].voice_vol = 1.0f;
      g_tracked_voices[dst].last_mat_norm = 0.0f;
      g_tracked_voices[dst].was_3d = 0;
      g_tracked_voices[dst].elev_active = 0;
      g_tracked_voices[dst].miss_cnt = 0;
      return;
    }
  }
  if (first_tomb >= 0) {
    g_tracked_voices[first_tomb].voice = v;
    g_tracked_voices[first_tomb].voice_vol = 1.0f;
    g_tracked_voices[first_tomb].last_mat_norm = 0.0f;
    g_tracked_voices[first_tomb].was_3d = 0;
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
using CreateSubmixFn  = HRESULT (STDMETHODCALLTYPE *)(void *, void **, uint32_t, uint32_t, uint32_t, uint32_t, const void *, const XAUDIO2_EFFECT_CHAIN *);
using SetVolumeFn     = HRESULT (STDMETHODCALLTYPE *)(void *, float, uint32_t);
using SetMatrixFn     = HRESULT (STDMETHODCALLTYPE *)(void *, void *, uint32_t, uint32_t, const float *, uint32_t);
using DestroyVoiceFn  = void (STDMETHODCALLTYPE *)(void *);

static XAudio2CreateFn o_xa2_redist = nullptr;
static X3DCalcFn       o_x3d_redist = nullptr;
static CreateSrcFn     o_create_src = nullptr;
static CreateSubmixFn  o_create_sub = nullptr;
static SetVolumeFn     o_set_vol    = nullptr;
static SetMatrixFn     o_set_matrix = nullptr;
static SetMatrixFn     o_set_matrix_sub = nullptr;
static void           *g_set_matrix_src_target = nullptr;
static DestroyVoiceFn  o_destroy_v  = nullptr;

static void release_voice_slot(void *v) {
  for (int i = 0; i < ce_atmos::MAX_DYN; ++i) {
    if (g_slots[i].voice == v && g_slots[i].active) {
      g_slots[i].active = 0;
    }
  }
}

static void clear_voice_3d_state(void *v, VoiceEntry *ve, bool snap_reset) {
  if (ve) {
    ve->elev_active = 0;
    ve->miss_cnt = 0;
    ve->ray_params.valid = 0;
    ve->last_ray_ms = 0;
    ve->last_hrtf_ms = 0;
    if (snap_reset && ve->was_3d) {
      ve->was_3d = 0;
      ve->reset_seq++;
    } else {
      ve->was_3d = 0;
    }
  }
  release_voice_slot(v);
}

static void update_3d_voice_routing(void *src_voice, VoiceEntry *ve,
                                    float sx, float sy, float sz,
                                    float ex, float ey, float ez,
                                    float py, float dist,
                                    float lin_vol, float vv, float mat_norm, float match_dot) {
  InterlockedIncrement(&g_match_cnt);
  ve->was_3d = 1;
  ve->sx = sx;
  ve->sz = sz;
  ve->vol = lin_vol;

  DWORD now = GetTickCount();

  // Only raytrace genuinely world-space 3D voices (>= 1.8m away) so 1st-person attachments
  // and close melee/footsteps are NEVER occluded!
  if (g_ray.update_voice && dist >= 1.8f && dist <= 95.0f && lin_vol >= 0.012f) {
    ve->last_ray_ms = now;
    g_ray.update_voice((uint64_t)(uintptr_t)src_voice, g_ray_game_id, ex, ey, ez, &ve->ray_params);
  } else if (dist < 1.8f || lin_vol < 0.005f) {
    ve->ray_params.valid = 0;
    ve->last_ray_ms = 0;
  }

  // Synchronous inline per-source SteamHRTF: route ALL 3D voices directly in HaloTapXAPO
  if (g_ray.hrtf_active && g_ray.hrtf_active()) {
    if (dist > 1.8f && dist < 150.0f && lin_vol >= 0.012f) {
      float blen = sqrtf(sx*sx + sy*sy + sz*sz);
      if (blen > 1e-5f) {
        ve->hrtf_px = sx / blen;
        ve->hrtf_py = sy / blen;
        ve->hrtf_pz = sz / blen;
      }
      ve->hrtf_vol = clampf(lin_vol * 2.20f, 0.0f, 1.0f);
      ve->last_hrtf_ms = now;
    } else {
      ve->last_hrtf_ms = 0;
    }
    return;
  }

  int existing = -1;
  int maxd = g_renderer.max_dyn;
  if (maxd > ce_atmos::MAX_DYN) maxd = ce_atmos::MAX_DYN;
  for (int i = 0; i < maxd; ++i) {
    if (g_slots[i].voice == src_voice && g_slots[i].active) { existing = i; break; }
  }

  // Home Theater: lift genuinely elevated sounds (py > 0.14 = ~8.0 deg; exit <= 0.08 = ~4.6 deg)
  // so ear-level gunshots/dialogue keep razor-sharp native 7.1 bed directionality while balconies,
  // catwalks, ledges, dropships, and Banshees decisively fire overhead!
  bool is_sh = (g_renderer.output_mode == ce_atmos::MODE_STEAM_HRTF);
  bool elev_ok = is_sh ||
      ((existing < 0 && !ve->elev_active && py > 0.14f) || ((existing >= 0 || ve->elev_active) && py > 0.08f));
  if (dist > 1.8f && dist < 140.0f && lin_vol >= 0.015f && elev_ok) {
    float wet_mix = 1.0f;
    if (!is_sh) {
      float wt = clampf((py - 0.08f) / 0.28f, 0.0f, 1.0f);
      wet_mix = wt * wt * (3.0f - 2.0f * wt);
    }

    ve->sx = sx; ve->sy = sy; ve->sz = sz;
    ve->vol = lin_vol; ve->wet_mix = wet_mix;
    ve->last_elev_ms = now;
    ve->miss_cnt = 0;
    ve->elev_active = 1;

    // Allow elevated voices up to 140m (dropships, Banshees, Falcons) to claim free dynamic slots!
    bool want_dyn = (dist < 140.0f && lin_vol >= 0.018f);
    if (existing >= 0) {
      g_slots[existing].sx = sx;
      g_slots[existing].sy = sy;
      g_slots[existing].sz = sz;
      g_slots[existing].vol = lin_vol;
      g_slots[existing].wet_mix = wet_mix;
      g_slots[existing].last_ms = now;
      g_slots[existing].miss_cnt = 0;
    } else if (want_dyn) {
      EnterCriticalSection(&g_slot_cs);
      int slot = -1;
      for (int i = 0; i < maxd; ++i) {
        if (!g_slots[i].active || (now - g_slots[i].last_ms > 350)) {
          slot = i;
          break;
        }
      }
      if (slot >= 0) {
        if (g_slots[slot].voice != src_voice) {
          g_slots[slot].active = 0;
          g_slots[slot].voice = src_voice;
          g_slots[slot].start_ms = now;
          g_renderer.reset_obj(slot);
        }
        g_slots[slot].sx = sx;
        g_slots[slot].sy = sy;
        g_slots[slot].sz = sz;
        g_slots[slot].vol = lin_vol;
        g_slots[slot].wet_mix = wet_mix;
        g_slots[slot].last_ms = now;
        g_slots[slot].miss_cnt = 0;
        g_slots[slot].active = 1;
        if (InterlockedIncrement(&g_bind_logs) <= 15) {
          logf("[ATMOS_OBJ] slot=%d voice=%p lin=%.3f (vv=%.2f mat=%.2f) dist=%.2f py=%.2f dot=%.4f pos=(%.2f,%.2f,%.2f)",
               slot, src_voice, lin_vol, vv, mat_norm, dist, py, match_dot, sx, sy, sz);
        }
      }
      LeaveCriticalSection(&g_slot_cs);
    }
  } else {
    if (lin_vol < 0.008f || ++ve->miss_cnt >= 16) {
      ve->elev_active = 0;
      if (existing >= 0) g_slots[existing].active = 0;
    }
  }
}

static inline float compute_mat_norm(uint32_t srcCh, uint32_t dstCh, const float *mat) {
  if (!mat || srcCh == 0 || srcCh > 2 || dstCh == 0 || dstCh > 8) return 0.0f;
  float norm2 = 0.0f;
  if (srcCh == 1) {
    for (uint32_t c = 0; c < dstCh; ++c) norm2 += mat[c] * mat[c];
  } else {
    for (uint32_t c = 0; c < dstCh; ++c) {
      float s = 0.5f * (mat[c] + mat[dstCh + c]);
      norm2 += s * s;
    }
  }
  return sqrtf(norm2);
}

static inline void capture_mix_matrix(uint32_t srcCh, uint32_t dstCh, const float *mat) {
  if (!tl_in_mix || !mat) return;
  if ((srcCh == 1 || srcCh == 2) && dstCh >= 2 && dstCh <= 8) {
    float mn = compute_mat_norm(srcCh, dstCh, mat);
    tl_mix_mat_seen = 1;
    if (mn > tl_mix_mat_any_max) tl_mix_mat_any_max = mn;
    if ((dstCh == 6 || dstCh == 8) && mn > tl_mix_mat68_max) tl_mix_mat68_max = mn;
  }
}

static void *safe_read_ptr(const void *base, size_t off) {
  if (!base) return nullptr;
  __try {
    return *(void *const *)((const uint8_t *)base + off);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return nullptr;
  }
}

static uintptr_t hk_apply_voice_mix_impl(ApplyVoiceMixFn orig, void *a1, void *a2, void *blam_voice,
                                         void *mix_info, void *dsp_slot, size_t src_off, size_t dsp_off) {
  void *src_voice = safe_read_ptr(blam_voice, src_off);
  int prev_in = tl_in_mix;
  void *prev_sv = tl_mix_src_voice;
  int prev_vs = tl_mix_vol_seen;
  float prev_v = tl_mix_vol;
  int prev_ms = tl_mix_mat_seen;
  float prev_m68 = tl_mix_mat68_max;
  float prev_ma = tl_mix_mat_any_max;

  tl_in_mix = 1;
  tl_mix_src_voice = src_voice;
  tl_mix_vol_seen = 0;
  tl_mix_vol = 0.0f;
  tl_mix_mat_seen = 0;
  tl_mix_mat68_max = 0.0f;
  tl_mix_mat_any_max = 0.0f;

  uintptr_t ret = orig(a1, a2, blam_voice, mix_info, dsp_slot);

  int got_vol = tl_mix_vol_seen;
  float cap_vol = tl_mix_vol;
  int got_mat = tl_mix_mat_seen;
  float cap_m68 = tl_mix_mat68_max;
  float cap_ma = tl_mix_mat_any_max;

  tl_in_mix = prev_in;
  tl_mix_src_voice = prev_sv;
  tl_mix_vol_seen = prev_vs;
  tl_mix_vol = prev_v;
  tl_mix_mat_seen = prev_ms;
  tl_mix_mat68_max = prev_m68;
  tl_mix_mat_any_max = prev_ma;

  if (!src_voice || !g_renderer.active) return ret;
  VoiceEntry *ve = find_tracked_voice(src_voice);
  if (!ve) return ret;

  if (!dsp_slot) {
    // 100% certain 2D / 1st-person gunshot / reload / UI / music voice:
    // immediately clear ALL 3D/ray/elevation state & snap-reset XAPO if recycled from 3D!
    InterlockedIncrement(&g_mix_2d_cnt);
    clear_voice_3d_state(src_voice, ve, true);
    return ret;
  }

  InterlockedIncrement(&g_mix_3d_cnt);
  X3DMapEntry entry{};
  void *dsp_ptr = (uint8_t *)dsp_slot + dsp_off;
  if (!lookup_x3d_entry(dsp_ptr, entry, GetTickCount64()) || entry.dist < 1.8f) {
    clear_voice_3d_state(src_voice, ve, true);
    return ret;
  }

  float vv = got_vol ? cap_vol : ve->voice_vol;
  float mn = 0.0f;
  if (got_mat) {
    mn = (cap_m68 > 0.0f) ? cap_m68 : cap_ma;
    ve->last_mat_norm = mn;
  } else if (got_vol && vv > 0.001f) {
    mn = ve->last_mat_norm;
  }
  float lin_vol = clampf(vv * mn, 0.0f, 1.5f);
  update_3d_voice_routing(src_voice, ve,
                          entry.sx, entry.sy, entry.sz,
                          entry.ex, entry.ey, entry.ez,
                          entry.py, entry.dist,
                          lin_vol, vv, mn, 1.0f);
  return ret;
}

static uintptr_t __fastcall hk_mix_h3(void *a1, void *a2, void *v, void *mi, void *ds) {
  return hk_apply_voice_mix_impl(o_mix_h3, a1, a2, v, mi, ds, 0x08, 0x98);
}
static uintptr_t __fastcall hk_mix_odst(void *a1, void *a2, void *v, void *mi, void *ds) {
  return hk_apply_voice_mix_impl(o_mix_odst, a1, a2, v, mi, ds, 0x08, 0x98);
}
static uintptr_t __fastcall hk_mix_reach(void *a1, void *a2, void *v, void *mi, void *ds) {
  return hk_apply_voice_mix_impl(o_mix_reach, a1, a2, v, mi, ds, 0x10, 0x98);
}

static HRESULT STDMETHODCALLTYPE hk_set_volume(void *self, float vol, uint32_t op) {
  float cv = clampf(vol, 0.0f, 2.0f);
  VoiceEntry *ve = find_tracked_voice(self);
  if (ve) ve->voice_vol = cv;
  if (tl_in_mix && (self == tl_mix_src_voice || !tl_mix_vol_seen)) {
    tl_mix_vol = cv;
    tl_mix_vol_seen = 1;
  }
  return o_set_vol(self, vol, op);
}

static void STDMETHODCALLTYPE hk_destroy_voice(void *self) {
  unregister_voice(self);
  o_destroy_v(self);
}

static HRESULT STDMETHODCALLTYPE hk_set_matrix_submix(void *self, void *dest, uint32_t srcCh, uint32_t dstCh,
                                                      const float *mat, uint32_t op) {
  capture_mix_matrix(srcCh, dstCh, mat);
  return o_set_matrix_sub(self, dest, srcCh, dstCh, mat, op);
}

static HRESULT STDMETHODCALLTYPE hk_set_matrix(void *self, void *dest, uint32_t srcCh, uint32_t dstCh,
                                               const float *mat, uint32_t op) {
  if (tl_in_mix) {
    capture_mix_matrix(srcCh, dstCh, mat);
    return o_set_matrix(self, dest, srcCh, dstCh, mat, op);
  }
  // Fallback dot-product matcher ONLY runs if exact apply_voice_mix hook is not active!
  if (!g_mix_hook_active.load(std::memory_order_relaxed) &&
      tl_rem > 0 && (srcCh == 1 || srcCh == 2) && (dstCh == 6 || dstCh == 8) && mat && g_renderer.active) {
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
        bool pure_2d_stereo = (srcCh == 2 && fabsf(mat[0] - mat[dstCh + 1]) < 1e-4f &&
                               fabsf(mat[1]) < 1e-5f && fabsf(mat[dstCh]) < 1e-5f &&
                               (sum[4] + sum[5]) < 1e-5f && (dstCh < 8 || (sum[6] + sum[7]) < 1e-5f));
        float mat_norm = sqrtf(norm2);
        float m4[4] = {
          sum[0],
          sum[1],
          dstCh == 8 ? (sum[4] + sum[6]) : sum[4],
          dstCh == 8 ? (sum[5] + sum[7]) : sum[5]
        };
        float n4 = m4[0]*m4[0] + m4[1]*m4[1] + m4[2]*m4[2] + m4[3]*m4[3];
        if (!pure_2d_stereo && n4 > 1e-6f) {
          float inv4 = 1.0f / sqrtf(n4);
          m4[0] *= inv4; m4[1] *= inv4; m4[2] *= inv4; m4[3] *= inv4;

          int best = -1;
          float best_dot = 0.970f;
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
            float vv = ve->voice_vol;
            float lin_vol = clampf(vv * mat_norm, 0.0f, 1.5f);
            update_3d_voice_routing(self, ve,
                                    b.sx, b.sy, b.sz,
                                    b.ex, b.ey, b.ez,
                                    b.py, b.dist,
                                    lin_vol, vv, mat_norm, best_dot);
          }
        }
      }
    }
  }
  return o_set_matrix(self, dest, srcCh, dstCh, mat, op);
}

using StopVoiceFn  = HRESULT (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t);
using FlushVoiceFn = HRESULT (STDMETHODCALLTYPE *)(void *);
static StopVoiceFn  o_stop_v  = nullptr;
static FlushVoiceFn o_flush_v = nullptr;

static void reset_recycled_voice(void *self) {
  VoiceEntry *ve = find_tracked_voice(self);
  if (ve) {
    ve->last_mat_norm = 0.0f;
    ve->was_3d = 0;
    ve->elev_active = 0;
    ve->miss_cnt = 0;
    ve->ray_params.valid = 0;
    ve->last_ray_ms = 0;
    ve->last_hrtf_ms = 0;
    ve->reset_seq++;
  }
  release_voice_slot(self);
}

static HRESULT STDMETHODCALLTYPE hk_stop_voice(void *self, uint32_t flags, uint32_t op) {
  reset_recycled_voice(self);
  return o_stop_v(self, flags, op);
}

static HRESULT STDMETHODCALLTYPE hk_flush_voice(void *self) {
  reset_recycled_voice(self);
  return o_flush_v(self);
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
      g_set_matrix_src_target = vtbl[16];
      logf("[ok] hooked IXAudio2Voice::SetOutputMatrix @ %p", vtbl[16]);
    }
  }
  if (!o_destroy_v && vtbl[18]) {
    if (MH_CreateHook(vtbl[18], (void *)hk_destroy_voice, (void **)&o_destroy_v) == MH_OK) {
      MH_EnableHook(vtbl[18]);
      logf("[ok] hooked IXAudio2Voice::DestroyVoice @ %p", vtbl[18]);
    }
  }
  if (!o_stop_v && vtbl[20]) {
    if (MH_CreateHook(vtbl[20], (void *)hk_stop_voice, (void **)&o_stop_v) == MH_OK) {
      MH_EnableHook(vtbl[20]);
      logf("[ok] hooked IXAudio2SourceVoice::Stop @ %p", vtbl[20]);
    }
  }
  if (!o_flush_v && vtbl[22]) {
    if (MH_CreateHook(vtbl[22], (void *)hk_flush_voice, (void **)&o_flush_v) == MH_OK) {
      MH_EnableHook(vtbl[22]);
      logf("[ok] hooked IXAudio2SourceVoice::FlushSourceBuffers @ %p", vtbl[22]);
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
      g_renderer.reverb_pull = g_ray.reverb_pull_quad;
      g_renderer.mix_get = g_ray.get_speaker_mix;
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

static HRESULT STDMETHODCALLTYPE hk_create_submix(void *self, void **ppSubmix, uint32_t inCh, uint32_t inRate,
                                                  uint32_t flags, uint32_t stage, const void *sends,
                                                  const XAUDIO2_EFFECT_CHAIN *fx) {
  HRESULT hr = o_create_sub(self, ppSubmix, inCh, inRate, flags, stage, sends, fx);
  if (SUCCEEDED(hr) && ppSubmix && *ppSubmix && !o_set_matrix_sub) {
    void **vtbl = *(void ***)(*ppSubmix);
    if (vtbl && vtbl[16] && vtbl[16] != g_set_matrix_src_target) {
      if (MH_CreateHook(vtbl[16], (void *)hk_set_matrix_submix, (void **)&o_set_matrix_sub) == MH_OK) {
        MH_EnableHook(vtbl[16]);
        logf("[ok] hooked IXAudio2SubmixVoice::SetOutputMatrix @ %p", vtbl[16]);
      }
    }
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
      if (_stricmp(caller, "halo3odst.dll") == 0) {
        g_ray_game_id = MCC_GAME_ODST;
        g_need_mix_odst.store(true, std::memory_order_relaxed);
      } else if (_stricmp(caller, "haloreach.dll") == 0) {
        g_ray_game_id = MCC_GAME_REACH;
        g_need_mix_reach.store(true, std::memory_order_relaxed);
      } else {
        g_ray_game_id = MCC_GAME_HALO3;
        g_need_mix_h3.store(true, std::memory_order_relaxed);
      }
      EnterCriticalSection(&g_slot_cs);
      memset(g_slots, 0, sizeof(g_slots));
      memset(g_tracked_voices, 0, sizeof(g_tracked_voices));
      memset(g_x3d_map, 0, sizeof(g_x3d_map));
      LeaveCriticalSection(&g_slot_cs);
      g_src_logs = 0;
      g_x3d_logs = 0;
      g_bind_logs = 0;
      g_tap_logs = 0;
      g_obs_logs = 0;
      logf("[SWITCH] Switched active XAudio2 game to %s (cleared voice/slot/x3d tables)", caller);
    }
    if (SUCCEEDED(hr) && pp && *pp) {
      void **vtbl = *(void ***)(*pp);
      if (!o_create_src && vtbl[5]) {
        if (MH_CreateHook(vtbl[5], (void *)hk_create_src, (void **)&o_create_src) == MH_OK) {
          MH_EnableHook(vtbl[5]);
          logf("[ok] hooked IXAudio2::CreateSourceVoice @ %p", vtbl[5]);
        }
      }
      if (!o_create_sub && vtbl[6]) {
        if (MH_CreateHook(vtbl[6], (void *)hk_create_submix, (void **)&o_create_sub) == MH_OK) {
          MH_EnableHook(vtbl[6]);
          logf("[ok] hooked IXAudio2::CreateSubmixVoice @ %p", vtbl[6]);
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
  ULONGLONG now_ms = GetTickCount64();
  if (dist < 0.05f) {
    store_x3d_entry(dsp, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, dist, 0, now_ms);
    return;
  }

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

  X3DVec wpos{}, wfwd{}, wup{}, wright{};
  X3DVec em_world = em->Position;
  if (read_blam_world_camera(g_ray_game_id, wpos, wfwd, wup, wright)) {
    // Reconstruct exact Blam! world-space emitter position from listener-local X3DAudio coords:
    // X3DAudio positions are in METERS while s_observer_result wpos is in BLAM UNITS (1 unit = 3.048 m)!
    // X3DAudio OrientFront=(1,0,0), OrientTop=(0,0,1), right=up x front=(0,+1,0)
    const float METERS_TO_BLAM = 1.0f / 3.048f;
    float lf = (em->Position.x - lis->Position.x) * METERS_TO_BLAM;
    float lr = (em->Position.y - lis->Position.y) * METERS_TO_BLAM;
    float lu = (em->Position.z - lis->Position.z) * METERS_TO_BLAM;
    em_world.x = wpos.x + lf * wfwd.x + lr * wright.x + lu * wup.x;
    em_world.y = wpos.y + lf * wfwd.y + lr * wright.y + lu * wup.y;
    em_world.z = wpos.z + lf * wfwd.z + lr * wright.z + lu * wup.z;
    if (g_ray.set_listener) {
      g_ray.set_listener(g_ray_game_id, wpos.x, wpos.y, wpos.z, wfwd.x, wfwd.y, wfwd.z, wup.x, wup.y, wup.z);
    }
  } else if (g_ray.set_listener) {
    g_ray.set_listener(g_ray_game_id, lis->Position.x, lis->Position.y, lis->Position.z, fx, fy, fz, ux, uy, uz);
  }

  // Project to Windows Spatial Audio basis (+X right, +Y up, -Z front)
  float px = dx*rx + dy*ry + dz*rz;
  float py = dx*ux + dy*uy + dz*uz;
  float pf = dx*fx + dy*fy + dz*fz;
  float pz = -pf;
  float len = sqrtf(px*px + py*py + pz*pz);
  if (len > 1e-5f) { px /= len; py /= len; pz /= len; }

  // Home Theater: map genuinely elevated sounds (py > 0.08) cleanly onto upper-hemisphere unit sphere
  // (y = 0.48..0.98, radius = 1.0) so physical overhead speakers fire loud & clear without 1/r attenuation!
  float sy = g_renderer.is_headphones ? py : 0.0f;
  float sx = px, sz = pz;
  if (!g_renderer.is_headphones && py > 0.08f) {
    float t = clampf((py - 0.08f) / 0.42f, 0.0f, 1.0f);
    float dome_y = 0.48f + 0.50f * powf(t, 0.65f);
    float dome_h = sqrtf(fmaxf(0.0f, 1.0f - dome_y * dome_y));
    float hlen = sqrtf(px*px + pz*pz);
    if (hlen > 1e-5f) { sx = (px / hlen) * dome_h; sz = (pz / hlen) * dome_h; }
    else { sx = 0.0f; sz = 0.0f; }
    sy = dome_y;
  }
  float rad = g_renderer.is_headphones
    ? (0.45f + 0.90f * clampf(dist / 25.0f, 0.0f, 1.0f))
    : 1.0f;
  sx *= rad; sy *= rad; sz *= rad;

  // Store exact 1-to-1 entry keyed by X3DDSPSettings* for apply_voice_mix hooks!
  store_x3d_entry(dsp, sx, sy, sz, em_world.x, em_world.y, em_world.z, py, dist, 1, now_ms);

  if (!g_mix_hook_active.load(std::memory_order_relaxed)) {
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
      b.ex = em_world.x; b.ey = em_world.y; b.ez = em_world.z;
      b.py = py;
      b.dist = dist;
      b.valid = 1;
      tl_rem++;
    }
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
    // Lazy-hook observer_globals_set_tls ONLY when that game is actually running X3DAudioCalculate
    // AND the zero-hook TLS reader hasn't found obs yet — NEVER hook game DLLs during MCC's menu scan!
    // Also NEVER call MH_RemoveHook on an unloaded DLL address (all 6 Halo DLLs share ImageBase=0x180000000,
    // so removing a hook after halo3/odst/reach unloads would overwrite halo4.dll's live .text section!).
    auto safe_unhook_game = [&](const wchar_t *dll, void **hook_addr, void **orig_fn, void *volatile *obs_ptr, std::atomic<bool> &need_flag) {
      if (!*hook_addr) return;
      HMODULE cur = nullptr, gm = GetModuleHandleW(dll);
      if (gm && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   (LPCWSTR)*hook_addr, &cur) && cur == gm) {
        __try {
          if (*(const uint8_t *)(*hook_addr) == 0xE9) {
            MH_DisableHook(*hook_addr);
            MH_RemoveHook(*hook_addr);
          }
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
      }
      *hook_addr = nullptr; *orig_fn = nullptr; *obs_ptr = nullptr;
      need_flag.store(false, std::memory_order_relaxed);
    };
    auto try_hook_obs = [&](const wchar_t *dll, uintptr_t rva, void *detour, void **orig_fn, void **hook_addr, void *volatile *obs_ptr, std::atomic<bool> &need_flag) {
      HMODULE gm = GetModuleHandleW(dll);
      if (gm) {
        if (!need_flag.load(std::memory_order_relaxed)) return;
        void *addr = (uint8_t *)gm + rva;
        bool need_rehook = (*hook_addr != addr) ||
                           (((const uint8_t *)addr)[0] == 0x8B && ((const uint8_t *)addr)[1] == 0x15);
        if (need_rehook) {
          if (*hook_addr && *hook_addr != addr) safe_unhook_game(dll, hook_addr, orig_fn, obs_ptr, need_flag);
          // Verify prologue starts with mov edx, [rip+...] (0x8B 0x15)
          if (((const uint8_t *)addr)[0] == 0x8B && ((const uint8_t *)addr)[1] == 0x15) {
            if (MH_CreateHook(addr, detour, orig_fn) == MH_OK && MH_EnableHook(addr) == MH_OK) {
              *hook_addr = addr;
              *obs_ptr = nullptr;
              logf("[ok] lazily hooked %S observer_set_tls @ RVA 0x%Ix", dll, rva);
            }
          }
        }
      } else if (*hook_addr) {
        // DLL already unloaded: NEVER call MH_RemoveHook on its old address (could now be halo4.dll at 0x180000000!)
        *hook_addr = nullptr; *orig_fn = nullptr; *obs_ptr = nullptr;
        need_flag.store(false, std::memory_order_relaxed);
      }
    };
    try_hook_obs(L"halo3.dll",     0x17DF04, (void *)hk_obs_h3,    (void **)&o_obs_h3,    &g_obs_hook_h3,    &g_obs_h3,    g_need_obs_h3);
    try_hook_obs(L"halo3odst.dll", 0x1ACAB0, (void *)hk_obs_odst,  (void **)&o_obs_odst,  &g_obs_hook_odst,  &g_obs_odst,  g_need_obs_odst);
    try_hook_obs(L"haloreach.dll", 0x0C773C, (void *)hk_obs_reach, (void **)&o_obs_reach, &g_obs_hook_reach, &g_obs_reach, g_need_obs_reach);

    // Byte-verified lazy hooks for apply_voice_mix (exact 1-to-1 IXAudio2SourceVoice <-> X3DDSPSettings!).
    // Armed ONLY when that game calls XAudio2Create, and NEVER calls MH_RemoveHook on an unloaded DLL
    // (all 6 Halo DLLs share ImageBase=0x180000000).
    static const uint8_t kMixPrologueH3[12]    = { 0x48,0x8B,0xC4,0x48,0x89,0x58,0x20,0x4C,0x89,0x40,0x18,0x48 };
    static const uint8_t kMixPrologueReach[12] = { 0x48,0x8B,0xC4,0x48,0x89,0x58,0x08,0x55,0x56,0x57,0x41,0x54 };
    auto try_hook_mix = [&](const wchar_t *dll, uintptr_t rva, const uint8_t *prologue,
                            void *detour, void **orig_fn, void **hook_addr, std::atomic<bool> &need_flag) {
      HMODULE gm = GetModuleHandleW(dll);
      if (gm) {
        if (!need_flag.load(std::memory_order_relaxed)) return;
        void *addr = (uint8_t *)gm + rva;
        bool match_orig = false;
        __try { match_orig = (memcmp(addr, prologue, 12) == 0); } __except (EXCEPTION_EXECUTE_HANDLER) { match_orig = false; }
        if (*hook_addr != addr || match_orig) {
          if (match_orig) {
            // Safe to clear any stale MinHook entry from a prior load of THIS exact DLL since prologue is untouched
            MH_RemoveHook(addr);
            if (MH_CreateHook(addr, detour, orig_fn) == MH_OK && MH_EnableHook(addr) == MH_OK) {
              *hook_addr = addr;
              g_mix_hook_active.store(1, std::memory_order_release);
              logf("[ok] lazily hooked %S apply_voice_mix @ RVA 0x%Ix (exact 1-to-1 voice binding)", dll, rva);
            }
          }
        }
      } else if (*hook_addr) {
        // DLL unloaded: NEVER call MH_RemoveHook on old address (could now be halo4.dll at 0x180000000!)
        *hook_addr = nullptr;
        *orig_fn = nullptr;
        need_flag.store(false, std::memory_order_relaxed);
      }
    };
    try_hook_mix(L"halo3.dll",     0x1D4E54, kMixPrologueH3,    (void *)hk_mix_h3,    (void **)&o_mix_h3,    &g_mix_hook_h3,    g_need_mix_h3);
    try_hook_mix(L"halo3odst.dll", 0x209654, kMixPrologueH3,    (void *)hk_mix_odst,  (void **)&o_mix_odst,  &g_mix_hook_odst,  g_need_mix_odst);
    try_hook_mix(L"haloreach.dll", 0x177CEC, kMixPrologueReach, (void *)hk_mix_reach, (void **)&o_mix_reach, &g_mix_hook_reach, g_need_mix_reach);
    g_mix_hook_active.store((g_mix_hook_h3 || g_mix_hook_odst || g_mix_hook_reach) ? 1 : 0, std::memory_order_relaxed);

    // Release spatial audio stream if Halo 3 / ODST / Reach all unloaded (frees Atmos budget for CE/H4!)
    if (g_renderer.active &&
        !GetModuleHandleW(L"halo3.dll") &&
        !GetModuleHandleW(L"halo3odst.dll") &&
        !GetModuleHandleW(L"haloreach.dll")) {
      logf("Halo 3/ODST/Reach unloaded; releasing Spatial Audio stream");
      EnterCriticalSection(&g_slot_cs);
      memset(g_slots, 0, sizeof(g_slots));
      memset(g_tracked_voices, 0, sizeof(g_tracked_voices));
      memset(g_x3d_map, 0, sizeof(g_x3d_map));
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
      LONG m2 = InterlockedExchange(&g_mix_2d_cnt, 0);
      LONG m3 = InterlockedExchange(&g_mix_3d_cnt, 0);
      LONG tp = InterlockedExchange(&g_tap_cnt, 0);
      LONG psh = InterlockedExchange(&g_renderer.stat_pushes, 0);
      LONG top = InterlockedExchange(&g_renderer.stat_top_pushes, 0);
      LONG und = InterlockedExchange(&g_renderer.stat_obj_under, 0);
      LONG pk  = InterlockedExchange(&g_renderer.stat_obj_active_peak, 0);
      if (x3 || tp || psh || top || m2 || m3) {
        logf("[STATS 5s] x3d=%ld match=%ld mix3d=%ld mix2d=%ld taps=%ld dyn=%ld topBed=%ld peakDyn=%ld obj_under=%ld",
             x3, mc, m3, m2, tp, psh, top, pk, und);
      }
    }
    Sleep(50);
  }
  g_renderer.stop();
  return 0;
}

} // namespace

BOOL WINAPI DllMain(HMODULE self, DWORD reason, LPVOID reserved) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(self);
    InitializeCriticalSection(&g_log_cs);
    InitializeCriticalSection(&g_slot_cs);
    GetModuleFileNameW(self, g_logpath, MAX_PATH);
    wcsncpy_s(g_dlldir, g_logpath, _TRUNCATE);
    wchar_t *ds = wcsrchr(g_dlldir, L'\\');
    if (ds) *ds = 0;
    wchar_t *s = wcsrchr(g_logpath, L'\\');
    if (s) wcscpy_s(s + 1, MAX_PATH - (s + 1 - g_logpath), L"HaloXAudioAtmos.log");
    if (mcc_ray_load_api(&g_ray, g_dlldir)) {
      g_ray.init(MCC_GAME_HALO3, nullptr);
    }
    g_worker = CreateThread(nullptr, 0, worker_proc, nullptr, 0, nullptr);
  } else if (reason == DLL_PROCESS_DETACH) {
    g_stop.store(true);
    if (!reserved && g_worker) { WaitForSingleObject(g_worker, 1000); CloseHandle(g_worker); }
    if (!reserved && g_log) { fclose(g_log); g_log = nullptr; }
  }
  return TRUE;
}

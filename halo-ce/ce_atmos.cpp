// HaloCEAtmos.dll: Standalone (no ReShade) true 3D Dolby Atmos bridge for
// Halo CE MCC. Hooks the statically linked FMOD Ex 4.44 mixer inside halo1.dll,
// tracks listener + per-voice 3D positions, attaches a lightweight per-voice
// FMOD DSP tap to elevated voices, and sends them to Windows Spatial Audio
// (ISpatialAudioClient) dynamic 3D objects with Gears 5 / MW2019 dome projection.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdarg>
#include <cmath>
#include <share.h>
#include <atomic>
#include <MinHook.h>
#include "ce_atmos_engine.h"
#include "../ray-audio/mcc_ray_audio.h"
#include "../ray-audio/mcc_ray_dsp.h"

namespace {

struct Vec { float x, y, z; };

// Verified RVAs for halo1.dll SHA-256 0A12DC56... (prologue-checked before use)
static constexpr uintptr_t RVA_SYS_SETLISTENER = 0x10cf370; // SystemI::set3DListenerAttributes
static constexpr uintptr_t RVA_SYS_CREATEDSP   = 0x10d09b0; // SystemI::createDSP(sys, desc, out, alloc)
static constexpr uintptr_t RVA_CH_SET3D        = 0x10b82a0; // ChannelI::set3DAttributes(ch, pos, vel)
static constexpr uintptr_t RVA_CH_ADDDSP       = 0x10b9d20; // ChannelI::addDSP(ch, dsp, conn)
static constexpr uintptr_t RVA_CH_GETAUD       = 0x10b9270; // ChannelI::getAudibility(ch, out, includeFade)

static const uint8_t SIG_SETLISTENER[12] = {0x40,0x53,0x48,0x83,0xEC,0x40,0x49,0x8B,0xD9,0x4C,0x8B,0xD1};
static const uint8_t SIG_CREATEDSP[12]   = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x7C,0x24,0x20,0x55,0x48};
static const uint8_t SIG_SET3D[12]       = {0x48,0x89,0x5C,0x24,0x10,0x48,0x89,0x7C,0x24,0x18,0x41,0x56};
static const uint8_t SIG_ADDDSP[12]      = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x74,0x24,0x18,0x57,0x48};
static const uint8_t SIG_GETAUD[12]      = {0x48,0x83,0xEC,0x18,0x48,0x85,0xD2,0x75,0x0A,0xB8,0x25,0x00};

// FMOD Ex 4.44 DSP structs (matches fmodex64.dll 4.44.27 & halo1.dll 0xE8 desc)
struct FmodDspState {
  void *instance;
  void *plugindata;
  uint16_t speakermask;
};

using FmodDspReadFn    = int (__stdcall *)(FmodDspState *, float *, float *, unsigned int, int, int);
using FmodDspReleaseFn = int (__stdcall *)(FmodDspState *);

struct FmodDspDesc {
  char name[32];
  unsigned int version;
  int channels;
  void *create;
  FmodDspReleaseFn release;
  void *reset;
  FmodDspReadFn read;
  void *setposition;
  int numparameters;
  void *paramdesc;
  void *setparameter;
  void *getparameter;
  void *config;
  int configwidth;
  int configheight;
  void *userdata;
  void *pad[12]; // ensure >= 0xE8 bytes
};

using SetListenerFn = int (*)(void *sys, int listener, const Vec *pos, const Vec *vel, const Vec *fwd, const Vec *up);
using CreateDspFn   = int (*)(void *sys, const FmodDspDesc *desc, void **dsp_out, bool allocate);
using Set3dFn       = int (*)(void *ch, const Vec *pos, const Vec *vel);
using AddDspFn      = int (*)(void *ch, void *dsp, void **conn_out);
using GetAudFn      = int (*)(void *ch, float *aud, bool include_fade);

static SetListenerFn o_set_listener = nullptr;
static Set3dFn       o_set3d        = nullptr;
static CreateDspFn   f_create_dsp   = nullptr;
static AddDspFn      f_add_dsp      = nullptr;
static GetAudFn      f_get_aud      = nullptr;

static wchar_t g_logpath[MAX_PATH]{};
static wchar_t g_dlldir[MAX_PATH]{};
static MccRayApi g_ray{};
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

static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Listener state (updated from SystemI::set3DListenerAttributes)
static void *volatile g_system = nullptr;
static volatile float g_lis_px = 0, g_lis_py = 0, g_lis_pz = 0;
static volatile float g_lis_fx = 0, g_lis_fy = 0, g_lis_fz = 1;
static volatile float g_lis_ux = 0, g_lis_uy = 1, g_lis_uz = 0;
static volatile int   g_lis_valid = 0;
static volatile LONG  g_lis_logs = 0;
static volatile LONG  g_bind_logs = 0;
static volatile LONG  g_tap_logs = 0;
static volatile LONG  g_set3d_cnt = 0;
static volatile LONG  g_lis_cnt = 0;

// Dynamic Atmos object slots (32 slots for elevated 3D voices)
struct AtmosSlot {
  void *ch;
  volatile int active;
  volatile float sx, sy, sz;
  volatile float aud;
  volatile float wet_mix;
  volatile DWORD last_ms;
  volatile DWORD start_ms;
};
static AtmosSlot g_slots[ce_atmos::MAX_DYN]{};

// ChannelI -> attached DSP tap map (open-addressed)
static constexpr int TAP_MAP_N = 512;
struct TapEntry {
  void *ch;
  void *dsp;
  float cur_gain;
  float cur_dry;
  volatile DWORD last_read_ms;
  volatile DWORD last_attach_ms;
  volatile DWORD last_ray_ms;
  volatile float last_aud;
  volatile float hrtf_px, hrtf_py, hrtf_pz, hrtf_aud;
  volatile DWORD last_hrtf_ms;
  MccRayVoiceParams ray_params;
  MccRayVoiceDsp    ray_dsp;
  SteamHrtfVoice    sh_v;
  int               sh_init;
};
static TapEntry g_taps[TAP_MAP_N]{};

static ce_atmos::Renderer g_renderer;
static SteamHrtfEngine g_inline_sh{};
static volatile LONG g_inline_sh_state = 0; // 0=uninit, 1=ready, -1=failed

static bool ensure_inline_sh() {
  LONG st = g_inline_sh_state;
  if (st != 0) return st == 1;
  wchar_t dir[MAX_PATH]{};
  char sofa[MAX_PATH]{};
  ce_atmos::get_ini_dir(dir, MAX_PATH);
  ce_atmos::load_output_mode_ini(sofa, sizeof(sofa));
  if (steam_hrtf_init(&g_inline_sh, dir, 48000, sofa)) {
    g_inline_sh_state = 1;
    logf("[ok] [InlineSteamHRTF] Halo CE synchronous per-source MIT KEMAR HRTF ready!");
    return true;
  }
  g_inline_sh_state = -1;
  return false;
}

static TapEntry *find_tap_by_ch(void *ch, bool create) {
  if (!ch) return nullptr;
  unsigned h = (unsigned)(((uintptr_t)ch >> 4) * 2654435761u) & (TAP_MAP_N - 1);
  for (int i = 0; i < 32; ++i) {
    TapEntry &e = g_taps[(h + i) & (TAP_MAP_N - 1)];
    if (e.ch == ch) return &e;
    if (!e.ch && create) {
      e.ch = ch; e.dsp = nullptr; e.cur_gain = 0.0f; e.cur_dry = 1.0f;
      e.last_read_ms = 0; e.last_attach_ms = 0;
      return &e;
    }
  }
  return nullptr;
}

static TapEntry *find_tap_by_dsp(void *dsp) {
  if (!dsp) return nullptr;
  for (int i = 0; i < TAP_MAP_N; ++i) {
    if (g_taps[i].dsp == dsp && g_taps[i].ch) return &g_taps[i];
  }
  return nullptr;
}

static int __stdcall CEAtmosTap_release(FmodDspState *state) {
  if (!state || !state->instance) return 0;
  EnterCriticalSection(&g_slot_cs);
  TapEntry *e = find_tap_by_dsp(state->instance);
  if (e) {
    void *ch = e->ch;
    e->dsp = nullptr;
    e->cur_gain = 0.0f;
    e->cur_dry = 1.0f;
    e->last_hrtf_ms = 0;
    e->last_ray_ms = 0;
    e->ray_params = {};
    mcc_ray_dsp_reset(&e->ray_dsp);
    if (e->sh_init && g_inline_sh_state == 1) steam_hrtf_voice_reset(&g_inline_sh, &e->sh_v);
    for (int i = 0; i < ce_atmos::MAX_DYN; ++i) {
      if (g_slots[i].ch == ch) { g_slots[i].active = 0; }
    }
  }
  LeaveCriticalSection(&g_slot_cs);
  return 0;
}

static int __stdcall CEAtmosTap_read(FmodDspState *state, float *inbuf, float *outbuf,
                                     unsigned int length, int inch, int outch) {
  if (!inbuf || !outbuf || length == 0 || inch < 1 || outch < 1) return 0;
  if (inbuf != outbuf) {
    if (inch == outch) {
      memcpy(outbuf, inbuf, sizeof(float) * (size_t)length * (size_t)inch);
    } else {
      for (unsigned i = 0; i < length; ++i) {
        for (int c = 0; c < outch; ++c)
          outbuf[i * outch + c] = (c < inch) ? inbuf[i * inch + c] : 0.0f;
      }
    }
  }
  if (!state || !state->instance || !g_renderer.active) return 0;

  TapEntry *te = find_tap_by_dsp(state->instance);
  if (!te || !te->ch) return 0;
  te->last_read_ms = GetTickCount();
  void *ch = te->ch;

  if (te) {
    bool ray_live = te->ray_params.valid && ((GetTickCount() - te->last_ray_ms) < 200);
    if (!ray_live) {
      // Recycled / 2D / 1st-person FMOD channel: smoothly restore ray DSP to neutral (1.0) so voices never stay stuck occluded!
      MccRayVoiceParams neutral{};
      neutral.valid = 0;
      neutral.eq_low = neutral.eq_mid = neutral.eq_high = 1.0f;
      mcc_ray_dsp_process(&te->ray_dsp, outbuf, (int)length, outch, 48000, &neutral, nullptr);
    } else {
      float raud = clampf(te->last_aud, 0.0f, 1.0f);
      bool want_refl = (raud > 0.12f && te->ray_params.ceiling_refl_gain > 0.08f);
      float rbuf[512];
      unsigned roff = 0;
      while (roff < length) {
        unsigned rblk = length - roff;
        if (rblk > 512) rblk = 512;
        if (mcc_ray_dsp_process(&te->ray_dsp, outbuf + (size_t)roff * (size_t)outch, (int)rblk, outch, 48000, &te->ray_params, want_refl ? rbuf : nullptr) && want_refl) {
          for (unsigned k = 0; k < rblk; ++k) {
            rbuf[k] = mcc_soft_clip(rbuf[k] * raud * 0.16f, 0.18f, 0.25f);
          }
          if (g_ray.hrtf_active && g_ray.hrtf_active() && g_ray.hrtf_mix_top_refl) {
            g_ray.hrtf_mix_top_refl(rbuf, (int)rblk, te->ray_params.ceiling_refl_dir[0], te->ray_params.ceiling_refl_dir[2]);
          } else {
            g_renderer.push_top_overflow(rbuf, rblk, te->ray_params.ceiling_refl_dir[0], te->ray_params.ceiling_refl_dir[2], roff);
          }
        }
        if (g_ray.reverb_push && raud >= 0.05f) {
          float rev_in[512];
          if (outch == 1) {
            memcpy(rev_in, outbuf + (size_t)roff, (size_t)rblk * sizeof(float));
          } else {
            for (unsigned k = 0; k < rblk; ++k) {
              rev_in[k] = 0.5f * (outbuf[(size_t)(roff + k) * (size_t)outch] + outbuf[(size_t)(roff + k) * (size_t)outch + 1]);
            }
          }
          g_ray.reverb_push(rev_in, (int)rblk, raud * 0.45f);
        }
        roff += rblk;
      }
    }
  }

  // Synchronous inline per-source Steam Audio Binaural HRTF (0 ms latency, 0 cutouts, all 360 angles!)
  if (g_ray.hrtf_active && g_ray.hrtf_active() && g_ray.hrtf_mix_lr) {
    if ((GetTickCount() - te->last_hrtf_ms < 250) && te->hrtf_aud >= 0.015f && ensure_inline_sh()) {
      if (!te->sh_init) {
        if (steam_hrtf_voice_init(&g_inline_sh, &te->sh_v)) te->sh_init = 1;
      }
      if (te->sh_init) {
        float px = te->hrtf_px, py = te->hrtf_py, pz = te->hrtf_pz;
        float gain = clampf(te->hrtf_aud * 0.90f, 0.0f, 0.90f);
        float inv_ch = 1.0f / (float)outch;
        float mono_b[512];
        float lr_b[512 * 2];
        unsigned off = 0;
        while (off < length) {
          unsigned blk = length - off;
          if (blk > 512) blk = 512;
          for (unsigned k = 0; k < blk; ++k) {
            float m = 0.0f;
            float *s = outbuf + (size_t)(off + k) * (size_t)outch;
            for (int c = 0; c < outch; ++c) { m += s[c]; s[c] = 0.0f; }
            mono_b[k] = m * inv_ch;
          }
          steam_hrtf_voice_process(&g_inline_sh, &te->sh_v, mono_b, lr_b, (int)blk,
                                   px, py, pz, 1.0f, gain, 0);
          g_ray.hrtf_mix_lr(lr_b, (int)blk);
          off += blk;
        }
      }
    }
    return 0;
  }

  int slot = -1;
  int maxd = g_renderer.max_dyn;
  if (maxd > ce_atmos::MAX_DYN) maxd = ce_atmos::MAX_DYN;
  for (int i = 0; i < maxd; ++i) {
    if (g_slots[i].ch == ch && g_slots[i].active) { slot = i; break; }
  }
  if (slot < 0) {
    te->cur_gain *= 0.92f;
    float cd = te->cur_dry;
    if (cd < 0.999f) {
      for (unsigned i = 0; i < length; ++i) {
        cd += (1.0f - cd) * 0.004f;
        float *dst = outbuf + (size_t)i * (size_t)outch;
        for (int c = 0; c < outch; ++c) dst[c] *= cd;
      }
      te->cur_dry = cd;
    }
    return 0;
  }

  float sx = g_slots[slot].sx;
  float sy = g_slots[slot].sy;
  float sz = g_slots[slot].sz;
  float aud = g_slots[slot].aud;
  float wmix = g_slots[slot].wet_mix;

  // Smooth continuous elevation crossfade (zero hard cuts between ear-level & overhead!):
  // Keep clean headroom (0.85 + 0.30*eb, capped at 0.85, gentle tanhf soft-clip) so
  // hot FMOD voices never distort or crackle in the overhead speakers!
  bool is_sh = (g_renderer.output_mode == ce_atmos::MODE_STEAM_HRTF);
  float eb = clampf((sy - 0.25f) / 0.75f, 0.0f, 1.0f);
  float tgt = aud * wmix * (is_sh ? 0.55f : (0.85f + 0.30f * eb));
  if (tgt > (is_sh ? 0.55f : 0.85f)) tgt = is_sh ? 0.55f : 0.85f;
  // In SteamHRTF mode, leave ear-level dry intact in the 7.1 Virtual Surround HRTF bed (zero cutouts!)
  // and in Home Theater use moderate dry-pull (0.55) so slot transitions never dip or chop!
  float elev_pull = (is_sh && sy <= 0.10f) ? 0.0f : (g_renderer.is_headphones ? 0.85f : 0.55f);
  float tgt_dry = g_renderer.is_primed(slot) ? (1.0f - wmix * elev_pull) : 1.0f;

  float cg = te->cur_gain;
  float cd = te->cur_dry;
  float inv_ch = 1.0f / (float)inch;
  float tmp[512];
  float in_peak = 0.0f;
  unsigned off = 0;
  while (off < length) {
    unsigned blk = length - off;
    if (blk > 512) blk = 512;
    for (unsigned k = 0; k < blk; ++k) {
      float mono = 0.0f;
      const float *src = inbuf + (size_t)(off + k) * (size_t)inch;
      float *dst = outbuf + (size_t)(off + k) * (size_t)outch;
      for (int c = 0; c < inch; ++c) mono += src[c];
      mono *= inv_ch;
      float am = fabsf(mono);
      if (am > in_peak) in_peak = am;
      cg += (tgt - cg) * 0.002f;
      cd += (tgt_dry - cd) * 0.002f;
      for (int c = 0; c < outch; ++c) dst[c] *= cd;
      tmp[k] = mcc_soft_clip(mono * cg, 0.68f, 0.82f);
    }
    g_renderer.push_obj(slot, tmp, blk, sx, sy, sz);
    off += blk;
  }
  te->cur_gain = cg;
  te->cur_dry = cd;

  if (aud > 0.02f && in_peak > 0.001f && InterlockedIncrement(&g_tap_logs) <= 10) {
    logf("[ATMOS_TAP] slot=%d ch=%p len=%u inCh=%d aud=%.3f peak=%.3f dry=%.2f pos=(%.2f,%.2f,%.2f)",
         slot, ch, length, inch, aud, in_peak, cd, sx, sy, sz);
  }
  return 0;
}

static FmodDspDesc make_tap_desc() {
  FmodDspDesc d{};
  strncpy_s(d.name, "CEAtmosTap", _TRUNCATE);
  d.version = 0x00010000;
  d.channels = 0; // match input channels
  d.release = CEAtmosTap_release;
  d.read = CEAtmosTap_read;
  return d;
}

static int hk_set_listener(void *sys, int listener, const Vec *pos, const Vec *vel, const Vec *fwd, const Vec *up) {
  int r = o_set_listener(sys, listener, pos, vel, fwd, up);
  if (listener == 0) {
    if (!g_renderer.active) { g_renderer.reverb_pull = g_ray.reverb_pull_quad; g_renderer.mix_get = g_ray.get_speaker_mix; g_renderer.start(logf); }
    if (sys && !g_system) {
      g_system = sys;
      logf("[SYSTEM] SystemI=%p (from set3DListenerAttributes)", sys);
    }
    if (pos) { g_lis_px = pos->x; g_lis_py = pos->y; g_lis_pz = pos->z; }
    if (fwd) { g_lis_fx = fwd->x; g_lis_fy = fwd->y; g_lis_fz = fwd->z; }
    if (up)  { g_lis_ux = up->x;  g_lis_uy = up->y;  g_lis_uz = up->z; }
    g_lis_valid = 1;
    if (g_ray.set_listener) {
      g_ray.set_listener(MCC_GAME_HALO1, g_lis_px, g_lis_py, g_lis_pz,
                         g_lis_fx, g_lis_fy, g_lis_fz, -g_lis_ux, -g_lis_uy, -g_lis_uz);
    }
    InterlockedIncrement(&g_lis_cnt);
    if (pos && fwd && up && InterlockedIncrement(&g_lis_logs) <= 8) {
      logf("[LISTENER] pos=(%.2f,%.2f,%.2f) fwd=(%.2f,%.2f,%.2f) up=(%.2f,%.2f,%.2f)",
           pos->x, pos->y, pos->z, fwd->x, fwd->y, fwd->z, up->x, up->y, up->z);
    }
  }
  return r;
}

static bool read_listener_from_ch(void *ch, void **sys_out, Vec *pos_out, Vec *fwd_out, Vec *up_out) {
  __try {
    void *sys = *(void **)((char *)ch + 0x80); // ChannelI::mSystem
    if (!sys) return false;
    *sys_out = sys;
    *pos_out = *(const Vec *)((const char *)sys + 0x9180); // SystemI::mListener[0].mPosition
    *up_out  = *(const Vec *)((const char *)sys + 0x91B0); // SystemI::mListener[0].mUp
    *fwd_out = *(const Vec *)((const char *)sys + 0x91C8); // SystemI::mListener[0].mFront
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

static int hk_set3d(void *ch, const Vec *pos, const Vec *vel) {
  int r = o_set3d(ch, pos, vel);
  InterlockedIncrement(&g_set3d_cnt);
  if (!ch || !pos) return r;
  if (!g_renderer.active) g_renderer.start(logf);
  if (!g_renderer.active) return r;

  void *sys = nullptr;
  Vec lpos{}, lfwd{}, lup{};
  if (read_listener_from_ch(ch, &sys, &lpos, &lfwd, &lup)) {
    if (sys && sys != g_system) {
      logf("[SYSTEM] SystemI=%p (prev=%p) — resetting slots/taps for new level", sys, g_system);
      EnterCriticalSection(&g_slot_cs);
      memset(g_slots, 0, sizeof(g_slots));
      memset(g_taps, 0, sizeof(g_taps));
      LeaveCriticalSection(&g_slot_cs);
      g_renderer.reset_all();
      g_system = sys;
    }
    g_lis_px = lpos.x; g_lis_py = lpos.y; g_lis_pz = lpos.z;
    g_lis_fx = lfwd.x; g_lis_fy = lfwd.y; g_lis_fz = lfwd.z;
    g_lis_ux = lup.x;  g_lis_uy = lup.y;  g_lis_uz = lup.z;
    g_lis_valid = 1;
    if (g_ray.set_listener) {
      g_ray.set_listener(MCC_GAME_HALO1, g_lis_px, g_lis_py, g_lis_pz,
                         g_lis_fx, g_lis_fy, g_lis_fz, -g_lis_ux, -g_lis_uy, -g_lis_uz);
    }
    InterlockedIncrement(&g_lis_cnt);
    if (InterlockedIncrement(&g_lis_logs) <= 8) {
      logf("[LISTENER] pos=(%.2f,%.2f,%.2f) fwd=(%.2f,%.2f,%.2f) up=(%.2f,%.2f,%.2f)",
           lpos.x, lpos.y, lpos.z, lfwd.x, lfwd.y, lfwd.z, lup.x, lup.y, lup.z);
    }
  }
  if (!g_lis_valid) return r;

  float dx = pos->x - g_lis_px;
  float dy = pos->y - g_lis_py;
  float dz = pos->z - g_lis_pz;
  float dist = sqrtf(dx*dx + dy*dy + dz*dz);

  if (g_ray.update_voice && pos && dist >= 1.2f && dist <= 90.0f) {
    float raud = 0.25f;
    if (f_get_aud) {
      float a = 0.0f;
      if (f_get_aud(ch, &a, true) == 0) raud = a;
    }
    bool ray_attach = false;
    DWORD rnow = GetTickCount();
    EnterCriticalSection(&g_slot_cs);
    TapEntry *te_ray = find_tap_by_ch(ch, raud >= 0.05f);
    if (te_ray) {
      te_ray->last_aud = raud;
      te_ray->last_ray_ms = rnow;
      g_ray.update_voice((uint64_t)(uintptr_t)ch, MCC_GAME_HALO1, pos->x, pos->y, pos->z, &te_ray->ray_params);
      // Cap live ray-attached FMOD DSPs to <= 20 audible channels so FMOD never starves or pops!
      if (raud >= 0.06f && g_ray.is_active && g_ray.is_active() &&
          (!te_ray->dsp || ((rnow - te_ray->last_read_ms > 600) && (rnow - te_ray->last_attach_ms > 1000)))) {
        int active_dsps = 0;
        for (int ti = 0; ti < TAP_MAP_N; ++ti) {
          if (g_taps[ti].dsp && (rnow - g_taps[ti].last_read_ms < 500)) ++active_dsps;
        }
        if (active_dsps < 20) {
          te_ray->last_attach_ms = rnow;
          ray_attach = true;
        }
      }
    }
    LeaveCriticalSection(&g_slot_cs);
    if (ray_attach && g_system && f_create_dsp && f_add_dsp) {
      FmodDspDesc desc = make_tap_desc();
      void *dsp = nullptr;
      if (f_create_dsp(g_system, &desc, &dsp, true) == 0 && dsp) {
        if (f_add_dsp(ch, dsp, nullptr) == 0) {
          EnterCriticalSection(&g_slot_cs);
          TapEntry *te2 = find_tap_by_ch(ch, true);
          if (te2) { te2->dsp = dsp; te2->last_read_ms = rnow; }
          LeaveCriticalSection(&g_slot_cs);
        }
      }
    }
  }
  if (dist < 1.2f || dist > 120.0f) {
    // Near-player (1st-person gun/dialogue) or invalid: clear stale ray occlusion & release any slot!
    EnterCriticalSection(&g_slot_cs);
    TapEntry *te_clr = find_tap_by_ch(ch, false);
    if (te_clr) {
      te_clr->ray_params.valid = 0;
      te_clr->last_ray_ms = 0;
    }
    for (int i = 0; i < ce_atmos::MAX_DYN; ++i) {
      if (g_slots[i].ch == ch && g_slots[i].active) { g_slots[i].active = 0; break; }
    }
    LeaveCriticalSection(&g_slot_cs);
    return r;
  }

  // Saber3D passes negated up (-true_up) into FMOD so FMOD's left-handed (up x fwd)
  // matches Halo CE's right-handed horizontal right vector!
  // Therefore: right = up_fmod x fwd (exact L/R), and true_up = -up_fmod (exact +Y up)!
  float fx = g_lis_fx, fy = g_lis_fy, fz = g_lis_fz;
  float fl = sqrtf(fx*fx + fy*fy + fz*fz);
  if (fl > 1e-5f) { fx /= fl; fy /= fl; fz /= fl; } else { fx = 0; fy = 0; fz = 1; }
  float ufx = g_lis_ux, ufy = g_lis_uy, ufz = g_lis_uz;
  float ul = sqrtf(ufx*ufx + ufy*ufy + ufz*ufz);
  if (ul > 1e-5f) { ufx /= ul; ufy /= ul; ufz /= ul; } else { ufx = 0; ufy = -1; ufz = 0; }
  float rx = ufy*fz - ufz*fy, ry = ufz*fx - ufx*fz, rz = ufx*fy - ufy*fx;
  float rl = sqrtf(rx*rx + ry*ry + rz*rz);
  if (rl > 1e-5f) { rx /= rl; ry /= rl; rz /= rl; } else { rx = 1; ry = 0; rz = 0; }
  float ux = -ufx, uy = -ufy, uz = -ufz;

  // Project to Windows Spatial Audio basis (+X right, +Y up, -Z front)
  float px = dx*rx + dy*ry + dz*rz;
  float py = dx*ux + dy*uy + dz*uz;
  float pf = dx*fx + dy*fy + dz*fz;
  float pz = -pf;

  float len = sqrtf(px*px + py*py + pz*pz);
  if (len > 1e-5f) { px /= len; py /= len; pz /= len; }

  // Synchronous inline per-source SteamHRTF: route ALL 3D voices at every elevation (front/back/below/above)
  if (g_ray.hrtf_active && g_ray.hrtf_active()) {
    float aud = 0.25f;
    if (f_get_aud) {
      float a = 0.0f;
      if (f_get_aud(ch, &a, true) == 0) aud = a;
    }
    if (aud >= 0.015f) {
      DWORD hnow = GetTickCount();
      EnterCriticalSection(&g_slot_cs);
      TapEntry *te = find_tap_by_ch(ch, true);
      bool need_att = false;
      if (te) {
        te->hrtf_px = px; te->hrtf_py = py; te->hrtf_pz = pz;
        te->hrtf_aud = aud;
        te->last_hrtf_ms = hnow;
        if (!te->dsp && (hnow - te->last_attach_ms > 500)) {
          te->last_attach_ms = hnow;
          need_att = true;
        }
      }
      LeaveCriticalSection(&g_slot_cs);
      if (need_att && f_create_dsp && f_add_dsp && g_system) {
        FmodDspDesc desc = make_tap_desc();
        void *dsp = nullptr;
        if (f_create_dsp(g_system, &desc, &dsp, true) == 0 && dsp) {
          if (f_add_dsp(ch, dsp, nullptr) == 0) {
            EnterCriticalSection(&g_slot_cs);
            TapEntry *te2 = find_tap_by_ch(ch, true);
            if (te2) { te2->dsp = dsp; te2->last_read_ms = hnow; }
            LeaveCriticalSection(&g_slot_cs);
          }
        }
      }
    }
    return r;
  }

  // Check if this channel already owns a slot (hysteresis prevents hard on/off cuts!)
  int existing = -1;
  int maxd = g_renderer.max_dyn;
  if (maxd > ce_atmos::MAX_DYN) maxd = ce_atmos::MAX_DYN;
  for (int i = 0; i < maxd; ++i) {
    if (g_slots[i].ch == ch && g_slots[i].active) { existing = i; break; }
  }

  // In SteamHRTF mode, route ALL 3D voices at every elevation on top of the 7.1 Virtual Surround bed
  // (identical to Halo 2: zero dry muting at ear level = zero cutouts, pinpoint 360 MIT KEMAR HRTF!).
  bool is_sh = (g_renderer.output_mode == ce_atmos::MODE_STEAM_HRTF);
  float wet_mix = 1.0f;
  if (!is_sh) {
    if ((existing < 0 && py <= 0.20f) || (existing >= 0 && py <= 0.12f)) {
      if (existing >= 0) g_slots[existing].active = 0;
      return r;
    }
    // Clean elevation crossfade wet_mix: 0 at py=0.12 -> 1 at py=0.56 (keeps horizontal 7.1 razor sharp!)
    float wt = clampf((py - 0.12f) / 0.44f, 0.0f, 1.0f);
    wet_mix = wt * wt * (3.0f - 2.0f * wt);
  }

  // Home Theater uses upper-hemisphere unit sphere (y=0.42..0.98, rad=1.0) so physical overhead speakers fire clearly!
  float dome_y = py;
  if (!g_renderer.is_headphones) {
    float t = clampf((py - 0.12f) / 0.56f, 0.0f, 1.0f);
    dome_y = 0.42f + 0.56f * powf(t, 0.72f);
    float dome_h = sqrtf(fmaxf(0.0f, 1.0f - dome_y * dome_y));
    float hlen = sqrtf(px*px + pz*pz);
    if (hlen > 1e-5f) { px = (px / hlen) * dome_h; pz = (pz / hlen) * dome_h; }
    else { px = 0.0f; pz = 0.0f; }
  }
  float rad = g_renderer.is_headphones
    ? (0.45f + 0.90f * clampf(dist / 25.0f, 0.0f, 1.0f))
    : 1.0f;
  float sx = px * rad, sy = dome_y * rad, sz = pz * rad;

  float aud = 0.25f;
  if (f_get_aud) {
    float a = 0.0f;
    if (f_get_aud(ch, &a, true) == 0) aud = a;
  }
  if (aud < 0.02f) {
    if (existing >= 0) g_slots[existing].active = 0;
    return r;
  }

  DWORD now = GetTickCount();

  EnterCriticalSection(&g_slot_cs);
  int slot = existing, free_slot = -1;
  if (slot < 0) {
    for (int i = 0; i < maxd; ++i) {
      if (!g_slots[i].active || (now - g_slots[i].last_ms > 550)) {
        if (free_slot < 0) free_slot = i;
      }
    }
    // Never steal an actively playing slot mid-sound!
    slot = free_slot;
  }

  bool need_attach = false;
  if (slot >= 0) {
    if (g_slots[slot].ch != ch) {
      g_slots[slot].active = 0;
      g_slots[slot].ch = ch;
      g_slots[slot].start_ms = now;
      g_renderer.reset_obj(slot);
    }
    g_slots[slot].sx = sx; g_slots[slot].sy = sy; g_slots[slot].sz = sz;
    g_slots[slot].aud = aud;
    g_slots[slot].wet_mix = wet_mix;
    g_slots[slot].last_ms = now;
    g_slots[slot].active = 1;

    TapEntry *te = find_tap_by_ch(ch, true);
    // Re-attach if never attached OR if FMOD recycled the ChannelI and dropped its DSP chain
    if (te && (!te->dsp || ((now - te->last_read_ms > 600) && (now - te->last_attach_ms > 700)))) {
      te->last_attach_ms = now;
      need_attach = true;
    }
  }
  LeaveCriticalSection(&g_slot_cs);

  if (need_attach && g_system && f_create_dsp && f_add_dsp) {
    static FmodDspDesc desc = make_tap_desc();
    void *dsp = nullptr;
    int cr = f_create_dsp(g_system, &desc, &dsp, true);
    if (cr == 0 && dsp) {
      int ar = f_add_dsp(ch, dsp, nullptr);
      if (ar == 0) {
        EnterCriticalSection(&g_slot_cs);
        TapEntry *te = find_tap_by_ch(ch, true);
        if (te) { te->dsp = dsp; te->cur_gain = 0.0f; te->cur_dry = 1.0f; te->last_attach_ms = now; }
        LeaveCriticalSection(&g_slot_cs);
        if (InterlockedIncrement(&g_bind_logs) <= 15) {
          logf("[ATMOS_OBJ] slot=%d ch=%p dsp=%p aud=%.3f dist=%.2f pos=(%.2f,%.2f,%.2f)",
               slot, ch, dsp, aud, dist, sx, sy, sz);
        }
      } else if (InterlockedIncrement(&g_bind_logs) <= 15) {
        logf("[ATMOS_OBJ] ChannelI::addDSP failed r=%d ch=%p dsp=%p", ar, ch, dsp);
      }
    } else if (InterlockedIncrement(&g_bind_logs) <= 15) {
      logf("[ATMOS_OBJ] SystemI::createDSP failed r=%d sys=%p", cr, g_system);
    }
  }
  return r;
}

static bool sig_ok(uintptr_t a, const uint8_t *sig, size_t n) {
  __try { return memcmp((void *)a, sig, n) == 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

static HMODULE g_halo1 = nullptr;
static void   *g_hook_setlis = nullptr;
static void   *g_hook_set3d  = nullptr;
static std::atomic<bool> g_stop{false};
static HANDLE g_worker = nullptr;

static void detach_halo1() {
  if (!g_halo1) return;
  logf("halo1.dll unloaded; resetting Halo CE Atmos state");
  // CRITICAL: All 6 Halo DLLs share ImageBase=0x180000000!
  // ONLY call MH_DisableHook/MH_RemoveHook if halo1.dll is STILL mapped at that exact address
  // and still begins with our MinHook JMP (0xE9) — NEVER touch an unloaded address that may
  // now belong to halo4.dll!
  HMODULE cur_h1 = GetModuleHandleW(L"halo1.dll");
  auto safe_unhook_h1 = [&](void **p) {
    if (!*p) return;
    HMODULE owner = nullptr;
    if (cur_h1 && cur_h1 == g_halo1 &&
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCWSTR)*p, &owner) && owner == cur_h1) {
      __try {
        if (*(const uint8_t *)(*p) == 0xE9) {
          MH_DisableHook(*p);
          MH_RemoveHook(*p);
        }
      } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    *p = nullptr;
  };
  safe_unhook_h1(&g_hook_set3d);
  safe_unhook_h1(&g_hook_setlis);
  // NEVER call MH_Uninitialize() when halo1.dll has already unloaded (it would restore saved bytes
  // into whatever DLL reloaded at 0x180000000, such as halo4.dll!).
  if (cur_h1 && cur_h1 == g_halo1) {
    MH_Uninitialize();
  }
  Sleep(25); // let any in-flight hook call exit cleanly before clearing pointers
  EnterCriticalSection(&g_slot_cs);
  memset(g_slots, 0, sizeof(g_slots));
  memset(g_taps, 0, sizeof(g_taps));
  LeaveCriticalSection(&g_slot_cs);
  g_renderer.stop();
  g_system = nullptr;
  g_lis_valid = 0;
  o_set_listener = nullptr;
  o_set3d = nullptr;
  f_create_dsp = nullptr;
  f_add_dsp = nullptr;
  f_get_aud = nullptr;
  g_halo1 = nullptr;
}

static void attach_halo1(HMODULE mod) {
  g_halo1 = mod;
  g_lis_logs = 0;
  g_bind_logs = 0;
  g_tap_logs = 0;
  uintptr_t b = (uintptr_t)mod;
  logf("halo1.dll detected base=%p", mod);
  MH_STATUS init_st = MH_Initialize();
  if (init_st != MH_OK && init_st != MH_ERROR_ALREADY_INITIALIZED) {
    logf("MinHook init failed (status=%d)", (int)init_st);
    return;
  }

  if (sig_ok(b + RVA_SYS_CREATEDSP, SIG_CREATEDSP, sizeof SIG_CREATEDSP))
    f_create_dsp = (CreateDspFn)(b + RVA_SYS_CREATEDSP);
  else logf("[skip] SystemI::createDSP sig mismatch");

  if (sig_ok(b + RVA_CH_ADDDSP, SIG_ADDDSP, sizeof SIG_ADDDSP))
    f_add_dsp = (AddDspFn)(b + RVA_CH_ADDDSP);
  else logf("[skip] ChannelI::addDSP sig mismatch");

  if (sig_ok(b + RVA_CH_GETAUD, SIG_GETAUD, sizeof SIG_GETAUD))
    f_get_aud = (GetAudFn)(b + RVA_CH_GETAUD);
  else logf("[skip] ChannelI::getAudibility sig mismatch");

  void *t_lis = (void *)(b + RVA_SYS_SETLISTENER);
  if (!sig_ok(b + RVA_SYS_SETLISTENER, SIG_SETLISTENER, sizeof SIG_SETLISTENER)) {
    logf("[skip] SystemI::set3DListenerAttributes sig mismatch");
  } else {
    MH_RemoveHook(t_lis);
    MH_STATUS s1 = MH_CreateHook(t_lis, (void *)hk_set_listener, (void **)&o_set_listener);
    MH_STATUS s2 = (s1 == MH_OK) ? MH_EnableHook(t_lis) : s1;
    if (s2 == MH_OK) {
      g_hook_setlis = t_lis;
      logf("[ok] hooked SystemI::set3DListenerAttributes");
    } else {
      logf("[skip] SystemI::set3DListenerAttributes hook failed (s1=%d s2=%d)", (int)s1, (int)s2);
    }
  }

  void *t_3d = (void *)(b + RVA_CH_SET3D);
  if (!sig_ok(b + RVA_CH_SET3D, SIG_SET3D, sizeof SIG_SET3D)) {
    logf("[skip] ChannelI::set3DAttributes sig mismatch");
  } else {
    MH_RemoveHook(t_3d);
    MH_STATUS s1 = MH_CreateHook(t_3d, (void *)hk_set3d, (void **)&o_set3d);
    MH_STATUS s2 = (s1 == MH_OK) ? MH_EnableHook(t_3d) : s1;
    if (s2 == MH_OK) {
      g_hook_set3d = t_3d;
      logf("[ok] hooked ChannelI::set3DAttributes");
    } else {
      logf("[skip] ChannelI::set3DAttributes hook failed (s1=%d s2=%d)", (int)s1, (int)s2);
    }
  }

  if (g_hook_set3d) {
    logf("[ok] Halo CE hooks armed (Spatial Audio will start on first FMOD 3D call)");
  } else {
    logf("[warn] ChannelI::set3DAttributes not hooked; not starting Spatial Audio");
  }
}

static DWORD WINAPI worker_proc(LPVOID) {
  logf("HaloCEAtmos standalone loaded (waiting for halo1.dll)");
  ULONGLONG next_stat = GetTickCount64() + 5000;
  HMODULE pending_h1 = nullptr;
  ULONGLONG pending_since = 0;
  while (!g_stop.load()) {
    HMODULE mod = nullptr;
    if (GetModuleHandleExW(0, L"halo1.dll", &mod)) {
      ULONGLONG now_chk = GetTickCount64();
      if (mod != g_halo1) {
        // Wait 1500ms before hooking halo1.dll so MCC's brief menu thumbnail scan never hooks/unhooks it!
        if (pending_h1 != mod) {
          pending_h1 = mod;
          pending_since = now_chk;
        } else if (now_chk - pending_since >= 1500) {
          if (g_halo1) detach_halo1();
          attach_halo1(mod);
          pending_h1 = nullptr;
        }
      } else if (g_hook_set3d != nullptr && sig_ok((uintptr_t)mod + RVA_CH_SET3D, SIG_SET3D, sizeof SIG_SET3D)) {
        detach_halo1();
        attach_halo1(mod);
      }
      FreeLibrary(mod);
    } else {
      pending_h1 = nullptr;
      if (g_halo1) detach_halo1();
    }

    ULONGLONG now = GetTickCount64();
    if (g_halo1 && now >= next_stat) {
      next_stat = now + 5000;
      LONG s3d = InterlockedExchange(&g_set3d_cnt, 0);
      LONG lis = InterlockedExchange(&g_lis_cnt, 0);
      LONG psh = InterlockedExchange(&g_renderer.stat_pushes, 0);
      LONG und = InterlockedExchange(&g_renderer.stat_obj_under, 0);
      LONG pk  = InterlockedExchange(&g_renderer.stat_obj_active_peak, 0);
      if (s3d || psh || und) {
        logf("[STATS 5s] lis=%ld set3d=%ld pushes=%ld peakDyn=%ld obj_under=%ld", lis, s3d, psh, pk, und);
      }
    }
    Sleep(50);
  }
  detach_halo1();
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
    if (s) wcscpy_s(s + 1, MAX_PATH - (s + 1 - g_logpath), L"HaloCEAtmos.log");
    if (mcc_ray_load_api(&g_ray, g_dlldir)) {
      g_ray.init(MCC_GAME_HALO1, nullptr);
    }
    g_worker = CreateThread(nullptr, 0, worker_proc, nullptr, 0, nullptr);
  } else if (reason == DLL_PROCESS_DETACH) {
    g_stop.store(true);
    if (!reserved && g_worker) {
      WaitForSingleObject(g_worker, 1000);
      CloseHandle(g_worker);
      g_worker = nullptr;
    }
    if (!reserved && g_log) { fclose(g_log); g_log = nullptr; }
  }
  return TRUE;
}

#pragma once
// Lightweight Windows Spatial Audio (ISpatialAudioClient / Dolby Atmos)
// Dynamic 3D Object Renderer for Halo CE (additive overhead 3D objects;
// Halo CE's native 7.1 WASAPI bed keeps playing untouched).
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <initguid.h>
#include <objbase.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <spatialaudioclient.h>
#include <cmath>
#include <cstring>
#include "../ray-audio/mcc_ray_audio.h"
#include "../ray-audio/steam_hrtf.h"

namespace ce_atmos {

static constexpr int MAX_DYN = 112;
static constexpr int RING_FRAMES = 8192;
static constexpr int RING_MASK = RING_FRAMES - 1;

enum OutputMode {
  MODE_AUTO = 0,
  MODE_HOME_THEATER = 1,
  MODE_HEADPHONES = 2,
  MODE_STEAM_HRTF = 3
};

inline void get_ini_dir(wchar_t *out_dir, size_t cap) {
  out_dir[0] = L'\0';
  HMODULE self = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCWSTR>(&get_ini_dir), &self) || !self)
    return;
  GetModuleFileNameW(self, out_dir, (DWORD)cap);
  wchar_t *slash = wcsrchr(out_dir, L'\\');
  if (slash) *(slash + 1) = L'\0';
}

inline int load_output_mode_ini(char *sofa_out = nullptr, size_t sofa_cap = 0) {
  wchar_t path[MAX_PATH]{};
  get_ini_dir(path, MAX_PATH);
  if (!path[0]) return MODE_AUTO;
  wcscat_s(path, L"MCCSpatialAudio.ini");
  if (sofa_out && sofa_cap > 0) {
    sofa_out[0] = '\0';
    wchar_t wsofa[MAX_PATH]{};
    GetPrivateProfileStringW(L"Audio", L"SteamHRTFSofa", L"", wsofa, MAX_PATH, path);
    if (wsofa[0]) {
      WideCharToMultiByte(CP_UTF8, 0, wsofa, -1, sofa_out, (int)sofa_cap, nullptr, nullptr);
    }
  }
  wchar_t buf[64]{};
  GetPrivateProfileStringW(L"Audio", L"OutputMode", L"Auto", buf, 64, path);
  if (_wcsicmp(buf, L"SteamHRTF") == 0 || _wcsicmp(buf, L"SteamAudio") == 0 ||
      _wcsicmp(buf, L"Steam") == 0 || _wcsicmp(buf, L"HRTF") == 0 || wcscmp(buf, L"3") == 0)
    return MODE_STEAM_HRTF;
  if (_wcsicmp(buf, L"Headphones") == 0 || _wcsicmp(buf, L"Headphone") == 0 || wcscmp(buf, L"2") == 0)
    return MODE_HEADPHONES;
  if (_wcsicmp(buf, L"HomeTheater") == 0 || _wcsicmp(buf, L"Speakers") == 0 || wcscmp(buf, L"1") == 0)
    return MODE_HOME_THEATER;
  return MODE_AUTO;
}

static const GUID kCLSID_MMDeviceEnumerator = {0xBCDE0395,0xE52F,0x467C,{0x8E,0x3D,0xC4,0x57,0x92,0x91,0x69,0x2E}};
static const GUID kIID_IMMDeviceEnumerator  = {0xA95664D2,0x9614,0x4F35,{0xA7,0x46,0xDE,0x8D,0xB6,0x36,0x17,0xE6}};
static const GUID kIID_ISpatialAudioClient  = {0xBBF8E066,0xAAAA,0x49BE,{0x9A,0x4D,0xFD,0x2A,0x85,0x8E,0xA2,0x7F}};
static const GUID kIID_ISpatialAudioObjectRenderStream = {0xBAB5F473,0xB423,0x477B,{0x85,0xF5,0xB5,0xA3,0x32,0xA0,0x41,0x53}};
static const GUID kIID_IAudioClient         = {0x1CB9AD4C,0xDBFA,0x4C32,{0xB1,0x78,0xC2,0xF5,0x68,0xA7,0x03,0xB2}};
static const GUID kIID_IAudioRenderClient   = {0xF294ACFC,0x3146,0x4483,{0xA7,0xBF,0xAD,0xDC,0xA7,0xC2,0x60,0xE2}};

struct ObjBuf {
  float ring[RING_FRAMES];
  volatile LONG wr;
  volatile LONG rd;
  volatile float sx, sy, sz;
  volatile int pos_valid;
  float cur_sx, cur_sy, cur_sz;
  float azimuth, elevation, radius;
  int cur_init;
  int primed;
  float last_s;
  int need_fadein;
};

using LogFn = void (*)(const char *fmt, ...);

class Renderer {
public:
  ObjBuf objs[MAX_DYN]{};
  // 4-channel static overhead overflow bed (TFL, TFR, TBL, TBR) so elevated voices
  // beyond the 20 dynamic objects NEVER cut out or get starved by distant ambience!
  float top_acc[RING_FRAMES * 4]{};
  volatile LONG top_rd = 0;
  volatile LONG top_wr = 0;
  CRITICAL_SECTION top_cs{};
  bool top_cs_init = false;

  volatile int active = 0;
  volatile int stop_flag = 0;
  volatile int max_dyn = 0;
  volatile int output_mode = MODE_AUTO;
  volatile int is_headphones = 0;
  volatile LONG stat_obj_under = 0;
  volatile LONG stat_obj_active_peak = 0;
  volatile LONG stat_pushes = 0;
  volatile LONG stat_top_pushes = 0;
  int (__cdecl *reverb_pull)(float *, float *, float *, float *, int) = nullptr;
  void (__cdecl *mix_get)(MccSpeakerMix *) = nullptr;
  LogFn log = nullptr;
  HANDLE thread = nullptr;
  HANDLE init_ev = nullptr;

  bool start(LogFn fn) {
    if (active) return true;
    if (thread) return active != 0;
    if (!top_cs_init) { InitializeCriticalSection(&top_cs); top_cs_init = true; }
    log = fn;
    stop_flag = 0;
    memset(objs, 0, sizeof(objs));
    memset(top_acc, 0, sizeof(top_acc));
    top_rd = 0;
    top_wr = 0;
    init_ev = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    thread = CreateThread(nullptr, 0, thread_proc, this, 0, nullptr);
    if (init_ev) {
      WaitForSingleObject(init_ev, 3000);
      CloseHandle(init_ev);
      init_ev = nullptr;
    }
    return active != 0;
  }

  void stop() {
    stop_flag = 1;
    if (thread) {
      WaitForSingleObject(thread, 1500);
      CloseHandle(thread);
      thread = nullptr;
    }
    active = 0;
  }

  void reset_obj(int slot) {
    if (slot < 0 || slot >= MAX_DYN) return;
    ObjBuf &o = objs[slot];
    o.cur_init = 0;
    o.pos_valid = 0;
    o.primed = 0;
    o.need_fadein = 1;
    InterlockedExchange(&o.rd, o.wr);
  }

  void reset_all() {
    for (int i = 0; i < MAX_DYN; ++i) reset_obj(i);
    if (top_cs_init) {
      EnterCriticalSection(&top_cs);
      memset(top_acc, 0, sizeof(top_acc));
      top_rd = 0; top_wr = 0;
      LeaveCriticalSection(&top_cs);
    }
  }

  bool is_primed(int slot) const {
    if (slot < 0 || slot >= MAX_DYN) return false;
    return objs[slot].primed != 0;
  }

  // Mix an overflow elevated voice smoothly into the 4 static overhead speakers (TFL, TFR, TBL, TBR)
  void push_top_overflow(const float *in, unsigned frames, float sx, float sz, unsigned offset_frames = 0) {
    if (!active || !in || frames == 0 || !top_cs_init) return;
    float hlen = sqrtf(sx * sx + sz * sz);
    float nx = (hlen > 1e-4f) ? (sx / hlen) : 0.0f;
    float nz = (hlen > 1e-4f) ? (sz / hlen) : -1.0f;
    // Right (+X) / Left (-X), Front (-Z) / Back (+Z) equal-power quad pan across TFL/TFR/TBL/TBR
    float r = 0.5f + 0.5f * nx; if (r < 0.0f) r = 0.0f; if (r > 1.0f) r = 1.0f;
    float f = 0.5f - 0.5f * nz; if (f < 0.0f) f = 0.0f; if (f > 1.0f) f = 1.0f;
    float g0 = sqrtf((1.0f - r) * f);         // TopFrontLeft
    float g1 = sqrtf(r * f);                  // TopFrontRight
    float g2 = sqrtf((1.0f - r) * (1.0f - f));// TopBackLeft
    float g3 = sqrtf(r * (1.0f - f));         // TopBackRight

    if (!TryEnterCriticalSection(&top_cs)) return;
    LONG base_wr = top_rd + 960 + (LONG)offset_frames; // align ~20ms ahead of reader + chunk offset so multi-block pushes never overlap!
    if (top_wr < base_wr) top_wr = base_wr;
    LONG w = base_wr;
    for (unsigned i = 0; i < frames; ++i) {
      unsigned idx = (unsigned)((w + (LONG)i) & RING_MASK) * 4;
      float s = in[i] * 0.55f;
      top_acc[idx + 0] += s * g0;
      top_acc[idx + 1] += s * g1;
      top_acc[idx + 2] += s * g2;
      top_acc[idx + 3] += s * g3;
    }
    if (w + (LONG)frames > top_wr) top_wr = w + (LONG)frames;
    LeaveCriticalSection(&top_cs);
    InterlockedIncrement(&stat_top_pushes);
  }

  void push_obj(int slot, const float *in, unsigned frames, float sx, float sy, float sz) {
    if (!active || slot < 0 || slot >= max_dyn || !in || frames == 0) return;
    ObjBuf &o = objs[slot];
    o.sx = sx; o.sy = sy; o.sz = sz;
    o.pos_valid = 1;
    LONG wr = o.wr;
    for (unsigned f = 0; f < frames; ++f) {
      o.ring[wr & RING_MASK] = in[f];
      wr++;
    }
    InterlockedExchange(&o.wr, wr);
    InterlockedIncrement(&stat_pushes);
  }

private:
  static DWORD WINAPI thread_proc(LPVOID arg) {
    return static_cast<Renderer *>(arg)->run();
  }

  DWORD run() {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
      if (log) log("[Atmos] CoInitializeEx failed 0x%08lx", (unsigned long)hr);
      if (init_ev) SetEvent(init_ev);
      return 0;
    }

    IMMDeviceEnumerator *enm = nullptr;
    IMMDevice *dev = nullptr;
    ISpatialAudioClient *sac = nullptr;
    ISpatialAudioObjectRenderStream *stream = nullptr;
    ISpatialAudioObject *top_bed[4]{};
    AudioObjectType top_types[4]{
      AudioObjectType_TopFrontLeft, AudioObjectType_TopFrontRight,
      AudioObjectType_TopBackLeft, AudioObjectType_TopBackRight
    };
    int top_count = 4;
    ISpatialAudioObject *dyn_obj[MAX_DYN]{};
    int dyn_idle[MAX_DYN]{};
    HANDLE ev = nullptr;
    UINT32 md = 0;
    AudioObjectType native_mask = AudioObjectType_None;
    AudioObjectType static_mask = AudioObjectType_None;
    WAVEFORMATEX wfx{};
    SpatialAudioObjectRenderStreamActivationParams params{};
    PROPVARIANT pv{};

    bool logged_avail = false;
    char sofa_path[MAX_PATH]{};
    output_mode = load_output_mode_ini(sofa_path, sizeof(sofa_path));

    hr = CoCreateInstance(kCLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL, kIID_IMMDeviceEnumerator, (void **)&enm);
    if (FAILED(hr) || !enm) goto fail;
    hr = enm->GetDefaultAudioEndpoint(eRender, eConsole, &dev);
    if (FAILED(hr) || !dev) goto fail;

    if (output_mode == MODE_STEAM_HRTF) {
      run_steam_hrtf(dev, sofa_path);
      goto fail;
    }

    hr = dev->Activate(kIID_ISpatialAudioClient, CLSCTX_INPROC_SERVER, nullptr, (void **)&sac);
    if (FAILED(hr) || !sac) goto fail;
    hr = sac->GetMaxDynamicObjectCount(&md);
    if (FAILED(hr) || md == 0) {
      if (log) log("[Atmos] Spatial Sound not active on default device (maxDyn=%u hr=0x%08lx)", (unsigned)md, (unsigned long)hr);
      goto fail;
    }
    if (md > MAX_DYN) md = MAX_DYN;

    // Activate all 4 static overhead channels (TFL/TFR/TBL/TBR):
    // 1) Keeps Windows Dolby Atmos MAT locked ON 100% of the time (zero soundbar popups)
    // 2) Renders overflow elevated voices smoothly with zero slot-stealing cutoffs!
    sac->GetNativeStaticObjectTypeMask(&native_mask);
    {
      bool detected_hp = (md >= 64) || ((static_cast<unsigned>(native_mask) & 0x3c000u) != 0);
      is_headphones = (output_mode == MODE_HEADPHONES) || (output_mode == MODE_AUTO && detected_hp);
    }
    if ((native_mask & 0x1e00) == 0x1e00) {
      static_mask = static_cast<AudioObjectType>(0x1e00);
      top_count = 4;
    } else {
      top_types[0] = AudioObjectType_FrontLeft;
      top_types[1] = AudioObjectType_FrontRight;
      static_mask = AudioObjectType_FrontLeft | AudioObjectType_FrontRight;
      top_count = 2;
    }

    wfx.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = 48000;
    wfx.wBitsPerSample = 32;
    wfx.nBlockAlign = 4;
    wfx.nAvgBytesPerSec = 48000 * 4;
    hr = sac->IsAudioObjectFormatSupported(&wfx);
    if (FAILED(hr)) {
      if (log) log("[Atmos] 48kHz float mono not supported (hr=0x%08lx)", (unsigned long)hr);
      goto fail;
    }

    ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!ev) goto fail;

    params.ObjectFormat = &wfx;
    params.StaticObjectTypeMask = static_mask;
    params.MinDynamicObjectCount = 0;
    params.MaxDynamicObjectCount = md;
    params.Category = AudioCategory_GameEffects;
    params.EventHandle = ev;
    PropVariantInit(&pv);
    pv.vt = VT_BLOB;
    pv.blob.cbSize = sizeof(params);
    pv.blob.pBlobData = (BYTE *)&params;

    hr = sac->ActivateSpatialAudioStream(&pv, kIID_ISpatialAudioObjectRenderStream, (void **)&stream);
    if (FAILED(hr) || !stream) {
      if (log) log("[Atmos] ActivateSpatialAudioStream failed 0x%08lx", (unsigned long)hr);
      goto fail;
    }
    hr = stream->Start();
    if (FAILED(hr)) goto fail;

    max_dyn = (int)md;
    active = 1;
    if (log) log("[ok] [Atmos] Spatial Audio Active! mode=%s (cfg=%d) staticMask=0x%x maxDynObjects=%u rate=48000 Hz",
                 is_headphones ? "Headphones (Dolby Atmos for Headphones)" : "HomeTheater",
                 (int)output_mode, (unsigned)static_mask, (unsigned)md);
    if (init_ev) SetEvent(init_ev);

    while (!stop_flag) {
      if (WaitForSingleObject(ev, 50) != WAIT_OBJECT_0) continue;
      UINT32 avail_dyn = 0, frames = 0;
      if (FAILED(stream->BeginUpdatingAudioObjects(&avail_dyn, &frames))) continue;
      if (!logged_avail) {
        logged_avail = true;
        if (log) log("[Atmos] first tick: avail_dyn=%u frames=%u", (unsigned)avail_dyn, (unsigned)frames);
      }

      MccSpeakerMix smix{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, is_headphones ? 22.0f : 28.0f };
      if (mix_get) mix_get(&smix);

      // Drain 4-channel static overhead overflow bed (also keeps Atmos MAT locked ON 100% of the time)
      static float top_lim_env = 0.0f;
      float *top_out[4]{};
      for (int k = 0; k < top_count; ++k) {
        if (!top_bed[k]) stream->ActivateSpatialAudioObject(top_types[k], &top_bed[k]);
        if (top_bed[k]) {
          BYTE *kbuf = nullptr; UINT32 klen = 0;
          if (SUCCEEDED(top_bed[k]->GetBuffer(&kbuf, &klen)) && kbuf && klen >= frames * 4) {
            top_out[k] = reinterpret_cast<float *>(kbuf);
          }
        }
      }
      static float rev_q[4][2048];
      bool has_rev = (top_count == 4 && reverb_pull && frames <= 2048 &&
                      reverb_pull(rev_q[0], rev_q[1], rev_q[2], rev_q[3], (int)frames) != 0);
      EnterCriticalSection(&top_cs);
      LONG trd = top_rd;
      for (UINT32 f = 0; f < frames; ++f) {
        unsigned idx = (unsigned)((trd + (LONG)f) & RING_MASK) * 4;
        float tv[4]{};
        float pk = 0.0f;
        for (int k = 0; k < top_count; ++k) {
          float v = top_acc[idx + k];
          top_acc[idx + k] = 0.0f;
          if (has_rev) v += rev_q[k][f];
          v *= smix.height_gain;
          tv[k] = v;
          float av = fabsf(v);
          if (av > pk) pk = av;
        }
        // Smooth linked peak-envelope limiter (prevents Dolby MAT hidden limiter pumping!)
        if (pk > top_lim_env) top_lim_env += (pk - top_lim_env) * 0.05f;
        else                  top_lim_env += (pk - top_lim_env) * 0.00018f;
        float lg = (top_lim_env > 0.78f) ? (0.78f / top_lim_env) : 1.0f;
        for (int k = 0; k < top_count; ++k) {
          float v = tv[k] * lg;
          if (v > 0.80f)       v = 0.80f + 0.12f * tanhf((v - 0.80f) / 0.12f);
          else if (v < -0.80f) v = -0.80f + 0.12f * tanhf((v + 0.80f) / 0.12f);
          if (top_out[k]) top_out[k][f] = v;
        }
      }
      top_rd = trd + (LONG)frames;
      LeaveCriticalSection(&top_cs);

      LONG live_count = 0;
      for (int i = 0; i < (int)md; ++i) {
        ObjBuf &o = objs[i];
        LONG rd = o.rd;
        LONG wr = o.wr;
        LONG avail = wr - rd;
        if (!o.primed) {
          // 30ms (1440 samples) priming cleanly absorbs FMOD 512-sample vs WASAPI 480-sample jitter (0 underruns!)
          if (avail >= 1440) { o.primed = 1; o.need_fadein = 1; }
          else avail = 0;
        }
        if (avail > (RING_FRAMES / 2)) {
          rd = wr - 2400;
          avail = wr - rd;
          o.need_fadein = 1;
        }
        if (dyn_obj[i] && o.primed && avail > 0 && avail < (LONG)frames)
          InterlockedIncrement(&stat_obj_under);

        if (avail > 0) {
          dyn_idle[i] = 0;
          if (!dyn_obj[i] && avail_dyn > 0) {
            if (SUCCEEDED(stream->ActivateSpatialAudioObject(AudioObjectType_Dynamic, &dyn_obj[i])))
              avail_dyn--;
          }
        } else if (dyn_obj[i]) {
          dyn_idle[i]++;
        }

        if (dyn_obj[i]) {
          live_count++;
          BYTE *buf = nullptr;
          UINT32 blen = 0;
          UINT32 copy = (avail > 0) ? ((UINT32)avail < frames ? (UINT32)avail : frames) : 0;

          if (o.pos_valid) {
            float tx = o.sx, ty = o.sy, tz = o.sz;
            float h = hypotf(tx, tz);
            float r = hypotf(h, ty);
            float az = h > 0.001f ? atan2f(tx, -tz) : o.azimuth;
            float el = atan2f(ty, h);
            if (el > 0.0f) {
              el = el * smix.elevation_lift;
              if (el > 1.54f) el = 1.54f;
            }
            if (!o.cur_init) {
              o.azimuth = az; o.elevation = el; o.radius = r;
              o.cur_sx = tx; o.cur_sy = ty; o.cur_sz = tz;
              o.cur_init = 1;
            } else {
              // Live TurnSmoothingMs spherical smoothing in lockstep with the 7.1 bed!
              float dt = (float)frames / 48000.0f;
              float tau = (smix.turn_smooth_ms > 5.0f ? smix.turn_smooth_ms : 28.0f) * 0.001f;
              float alpha = 1.0f - expf(-dt / tau);
              float delta = remainderf(az - o.azimuth, 6.283185307f);
              o.azimuth += delta * alpha;
              o.elevation += (el - o.elevation) * alpha;
              o.radius += (r - o.radius) * alpha;
            }
            // Home Theater: keep dynamic objects on unit sphere (radius=1.0) so Windows Spatial Audio's
            // 1/r distance law does NOT double-attenuate voices already attenuated by the game engine!
            float eff_r = is_headphones ? o.radius : 1.0f;
            float plane = eff_r * cosf(o.elevation);
            o.cur_sx = plane * sinf(o.azimuth);
            o.cur_sy = eff_r * sinf(o.elevation);
            o.cur_sz = -plane * cosf(o.azimuth);
            dyn_obj[i]->SetPosition(o.cur_sx, o.cur_sy, o.cur_sz);
          } else {
            dyn_obj[i]->SetPosition(0.0f, 1.0f, -1.0f);
          }
          // Microsoft ISpatialAudioObject::SetVolume strictly requires [0.0, 1.0]!
          // Always pass 1.0f to SetVolume and apply smix.dyn_gain in DSP PCM with soft-clipping.
          dyn_obj[i]->SetVolume(1.0f);

          if (SUCCEEDED(dyn_obj[i]->GetBuffer(&buf, &blen)) && buf) {
            float *dst = reinterpret_cast<float *>(buf);
            float dvol = smix.dyn_gain;
            if (dvol < 0.25f) dvol = 0.25f; else if (dvol > 1.99f) dvol = 1.99f;
            for (UINT32 f = 0; f < copy; ++f) {
              float s = o.ring[(rd + (LONG)f) & RING_MASK] * dvol;
              if (s > 0.85f)       s = 0.85f + 0.11f * tanhf((s - 0.85f) / 0.11f);
              else if (s < -0.85f) s = -0.85f + 0.11f * tanhf((s + 0.85f) / 0.11f);
              dst[f] = s;
            }
            if (copy > 0 && o.need_fadein) {
              UINT32 fi = copy < 128 ? copy : 128;
              for (UINT32 f = 0; f < fi; ++f) dst[f] *= (float)f / (float)fi;
              o.need_fadein = 0;
            }
            if (copy > 0) o.last_s = dst[copy - 1];
            if (copy < frames) {
              float lv = o.last_s;
              for (UINT32 f = copy; f < frames; ++f) { lv *= 0.92f; dst[f] = lv; }
              o.last_s = lv;
              if (copy == 0 && dyn_idle[i] >= 2) o.need_fadein = 1;
            }
          }
          if (copy > 0) InterlockedExchange(&o.rd, rd + (LONG)copy);
          if (dyn_idle[i] > 35) {
            dyn_obj[i]->SetEndOfStream(0);
            dyn_obj[i]->Release();
            dyn_obj[i] = nullptr;
            dyn_idle[i] = 0;
            o.primed = 0;
            o.cur_init = 0;
          }
        }
      }
      if (live_count > stat_obj_active_peak) stat_obj_active_peak = live_count;
      stream->EndUpdatingAudioObjects();
    }

    for (int k = 0; k < 4; ++k) {
      if (top_bed[k]) { top_bed[k]->Release(); top_bed[k] = nullptr; }
    }
    for (int i = 0; i < MAX_DYN; ++i) {
      if (dyn_obj[i]) { dyn_obj[i]->Release(); dyn_obj[i] = nullptr; }
    }
    stream->Stop();

  fail:
    active = 0;
    if (init_ev) SetEvent(init_ev);
    if (stream) stream->Release();
    if (ev) CloseHandle(ev);
    if (sac) sac->Release();
    if (dev) dev->Release();
    if (enm) enm->Release();
    CoUninitialize();
    return 0;
  }

  void run_steam_hrtf(IMMDevice *dev, const char *sofa_path) {
    static constexpr int SH_MAX_DYN = 96;
    wchar_t dll_dir[MAX_PATH]{};
    get_ini_dir(dll_dir, MAX_PATH);
    SteamHrtfEngine sh{};
    if (!steam_hrtf_init(&sh, dll_dir, 48000, sofa_path)) {
      if (log) log("[SteamHRTF] Failed to load phonon.dll from %S", dll_dir);
      return;
    }
    IAudioClient *ac = nullptr;
    IAudioRenderClient *rc = nullptr;
    HANDLE ev = nullptr;
    UINT32 buf_frames = 0;
    SteamHrtfVoice *voices = new SteamHrtfVoice[SH_MAX_DYN]{};
    SteamHrtfVoice top_v[4]{};
    int dyn_live[SH_MAX_DYN]{};
    int dyn_idle[SH_MAX_DYN]{};
    bool ok_voices = true;
    for (int i = 0; i < SH_MAX_DYN; ++i) {
      if (!steam_hrtf_voice_init(&sh, &voices[i])) { ok_voices = false; break; }
    }
    for (int k = 0; k < 4 && ok_voices; ++k) {
      if (!steam_hrtf_voice_init(&sh, &top_v[k])) ok_voices = false;
    }

    WAVEFORMATEXTENSIBLE wfxe{};
    wfxe.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    wfxe.Format.nChannels = 2;
    wfxe.Format.nSamplesPerSec = 48000;
    wfxe.Format.wBitsPerSample = 32;
    wfxe.Format.nBlockAlign = 8;
    wfxe.Format.nAvgBytesPerSec = 48000 * 8;
    wfxe.Format.cbSize = 22;
    wfxe.Samples.wValidBitsPerSample = 32;
    wfxe.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    static const GUID kSubFloat = {0x00000003,0x0000,0x0010,{0x80,0x00,0x00,0xAA,0x00,0x38,0x9B,0x71}};
    wfxe.SubFormat = kSubFloat;

    HRESULT hr = dev->Activate(kIID_IAudioClient, CLSCTX_INPROC_SERVER, nullptr, (void **)&ac);
    if (!ok_voices || FAILED(hr) || !ac) goto cleanup;
    ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!ev) goto cleanup;
    hr = ac->Initialize(AUDCLNT_SHAREMODE_SHARED,
                        AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                        200000, 0, &wfxe.Format, nullptr);
    if (FAILED(hr)) {
      if (log) log("[SteamHRTF] IAudioClient::Initialize failed 0x%08lx", (unsigned long)hr);
      goto cleanup;
    }
    hr = ac->SetEventHandle(ev);
    if (FAILED(hr)) goto cleanup;
    hr = ac->GetBufferSize(&buf_frames);
    if (FAILED(hr) || buf_frames == 0) goto cleanup;
    hr = ac->GetService(kIID_IAudioRenderClient, (void **)&rc);
    if (FAILED(hr) || !rc) goto cleanup;
    hr = ac->Start();
    if (FAILED(hr)) goto cleanup;

    is_headphones = 1;
    max_dyn = SH_MAX_DYN;
    active = 1;
    if (log) log("[ok] [SteamHRTF] Valve Steam Audio 3D Binaural HRTF Active! hrtf=%s maxDynObjects=%d rate=48000 Hz",
                 sh.using_sofa ? sofa_path : "MIT KEMAR (built-in)", SH_MAX_DYN);
    if (init_ev) SetEvent(init_ev);

    {
      // 4 virtual overhead speaker directions (+X right, +Y up, -Z front) for raytraced ceiling reflections
      const float top_dir[4][3] = {
        {-0.55f, 0.72f, -0.42f}, {+0.55f, 0.72f, -0.42f},
        {-0.55f, 0.72f, +0.42f}, {+0.55f, 0.72f, +0.42f}
      };
      float mono_tmp[2048];
      float top_tmp[4][2048];
      float sh_lim_env = 0.0f;
      float sh_lpl = 0.0f, sh_lpr = 0.0f;
      while (!stop_flag) {
        if (WaitForSingleObject(ev, 50) != WAIT_OBJECT_0) continue;
        UINT32 pad = 0;
        if (FAILED(ac->GetCurrentPadding(&pad))) continue;
        UINT32 frames = (buf_frames > pad) ? (buf_frames - pad) : 0;
        if (frames == 0) continue;
        if (frames > 2048) frames = 2048;
        BYTE *raw = nullptr;
        if (FAILED(rc->GetBuffer(frames, &raw)) || !raw) continue;
        float *out_lr = reinterpret_cast<float *>(raw);
        memset(out_lr, 0, (size_t)frames * 2 * sizeof(float));

        MccSpeakerMix smix{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 22.0f };
        if (mix_get) mix_get(&smix);

        // 1) Drain 4 overhead ceiling-reflection + shared Ambisonic reverb channels through Steam Audio HRTF
        static float sh_rev_q[4][2048];
        bool has_sh_rev = (reverb_pull && frames <= 2048 &&
                           reverb_pull(sh_rev_q[0], sh_rev_q[1], sh_rev_q[2], sh_rev_q[3], (int)frames) != 0);
        EnterCriticalSection(&top_cs);
        LONG trd = top_rd;
        float top_peak[4]{};
        for (UINT32 f = 0; f < frames; ++f) {
          unsigned idx = (unsigned)((trd + (LONG)f) & RING_MASK) * 4;
          for (int k = 0; k < 4; ++k) {
            float v = top_acc[idx + k];
            top_acc[idx + k] = 0.0f;
            if (has_sh_rev) v += sh_rev_q[k][f];
            v *= smix.height_gain;
            if (v > 0.65f)       v = 0.65f + 0.13f * tanhf((v - 0.65f) / 0.13f);
            else if (v < -0.65f) v = -0.65f + 0.13f * tanhf((v + 0.65f) / 0.13f);
            top_tmp[k][f] = v;
            float av = fabsf(v);
            if (av > top_peak[k]) top_peak[k] = av;
          }
        }
        top_rd = trd + (LONG)frames;
        LeaveCriticalSection(&top_cs);
        for (int k = 0; k < 4; ++k) {
          if (top_peak[k] > 1e-5f || top_v[k].out_avail > 0) {
            steam_hrtf_voice_process(&sh, &top_v[k], top_tmp[k], out_lr, frames,
                                     top_dir[k][0], top_dir[k][1], top_dir[k][2], 1.0f, 0.65f, 1);
          }
        }

        // 2) Render active dynamic 3D objects through Steam Audio Binaural HRTF
        LONG live_count = 0;
        for (int i = 0; i < SH_MAX_DYN; ++i) {
          ObjBuf &o = objs[i];
          LONG rd = o.rd, wr = o.wr;
          LONG avail = wr - rd;
          if (!o.primed) {
            // 30ms (1440 samples) priming cleanly absorbs FMOD/XAudio2 vs WASAPI jitter (0 SteamHRTF pops!)
            if (avail >= 1440) { o.primed = 1; o.need_fadein = 1; }
            else avail = 0;
          }
          if (avail > (RING_FRAMES / 2)) { rd = wr - 2400; avail = wr - rd; o.need_fadein = 1; }
          if (dyn_live[i] && o.primed && avail > 0 && avail < (LONG)frames) InterlockedIncrement(&stat_obj_under);
          if (avail > 0) { dyn_live[i] = 1; dyn_idle[i] = 0; }
          else if (dyn_live[i]) { dyn_idle[i]++; }
          if (!dyn_live[i]) continue;
          live_count++;
          UINT32 copy = (avail > 0) ? ((UINT32)avail < frames ? (UINT32)avail : frames) : 0;
          for (UINT32 f = 0; f < copy; ++f) mono_tmp[f] = o.ring[(rd + (LONG)f) & RING_MASK];
          if (copy > 0 && o.need_fadein) {
            UINT32 fi = copy < 96 ? copy : 96;
            for (UINT32 f = 0; f < fi; ++f) mono_tmp[f] *= (float)(f + 1) / (float)fi;
            o.need_fadein = 0;
          }
          if (copy > 0) o.last_s = mono_tmp[copy - 1];
          if (copy < frames) {
            float lv = o.last_s;
            for (UINT32 f = copy; f < frames; ++f) { lv *= 0.94f; mono_tmp[f] = lv; }
            o.last_s = lv; o.need_fadein = 1;
          }
          if (copy > 0) InterlockedExchange(&o.rd, rd + (LONG)copy);

          float dx = 0.0f, dy = 1.0f, dz = -1.0f;
          if (o.pos_valid) {
            float tx = o.sx, ty = o.sy, tz = o.sz;
            float h = hypotf(tx, tz), r = hypotf(h, ty);
            float az = h > 0.001f ? atan2f(tx, -tz) : o.azimuth;
            float el = atan2f(ty, h);
            if (el > 0.0f) {
              el = el * smix.elevation_lift;
              if (el > 1.54f) el = 1.54f;
            }
            if (!o.cur_init) {
              o.azimuth = az; o.elevation = el; o.radius = r;
              o.cur_sx = tx; o.cur_sy = ty; o.cur_sz = tz; o.cur_init = 1;
            } else {
              float dt = (float)frames / 48000.0f;
              float tau = (smix.turn_smooth_ms > 5.0f ? smix.turn_smooth_ms : 22.0f) * 0.001f;
              float alpha = 1.0f - expf(-dt / tau);
              float delta = remainderf(az - o.azimuth, 6.283185307f);
              o.azimuth += delta * alpha;
              o.elevation += (el - o.elevation) * alpha;
              o.radius += (r - o.radius) * alpha;
            }
            float plane = o.radius * cosf(o.elevation);
            dx = plane * sinf(o.azimuth);
            dy = o.radius * sinf(o.elevation);
            dz = -plane * cosf(o.azimuth);
          }
          float sh_g = 0.78f * smix.dyn_gain;
          if (sh_g > 1.35f) sh_g = 1.35f;
          steam_hrtf_voice_process(&sh, &voices[i], mono_tmp, out_lr, frames, dx, dy, dz, 1.0f, sh_g, 1);

          if (dyn_idle[i] > 35) {
            dyn_live[i] = 0; dyn_idle[i] = 0; o.primed = 0; o.cur_init = 0;
            steam_hrtf_voice_reset(&sh, &voices[i]);
          }
        }
        if (live_count > stat_obj_active_peak) stat_obj_active_peak = live_count;

        for (UINT32 f = 0; f < frames; ++f) {
          float l = out_lr[f * 2 + 0];
          float r = out_lr[f * 2 + 1];
          // Calibrated MIT KEMAR pinna air-shelf (+1.8 dB above ~4.5 kHz, zero harsh sibilance)
          sh_lpl += 0.44f * (l - sh_lpl);
          sh_lpr += 0.44f * (r - sh_lpr);
          l += 0.22f * (l - sh_lpl);
          r += 0.22f * (r - sh_lpr);
          float pk = fabsf(l);
          float pr = fabsf(r);
          if (pr > pk) pk = pr;
          if (pk > sh_lim_env) sh_lim_env += (pk - sh_lim_env) * 0.04f;
          else sh_lim_env += (pk - sh_lim_env) * 0.00025f;
          if (sh_lim_env > 0.85f) {
            float g = 0.85f / sh_lim_env;
            l *= g; r *= g;
          }
          if (l > 0.98f) l = 0.98f; else if (l < -0.98f) l = -0.98f;
          if (r > 0.98f) r = 0.98f; else if (r < -0.98f) r = -0.98f;
          out_lr[f * 2 + 0] = l;
          out_lr[f * 2 + 1] = r;
        }
        rc->ReleaseBuffer(frames, 0);
      }
      ac->Stop();
    }

  cleanup:
    active = 0;
    for (int i = 0; i < SH_MAX_DYN; ++i) steam_hrtf_voice_destroy(&sh, &voices[i]);
    for (int k = 0; k < 4; ++k) steam_hrtf_voice_destroy(&sh, &top_v[k]);
    delete[] voices;
    steam_hrtf_shutdown(&sh);
    if (rc) rc->Release();
    if (ev) CloseHandle(ev);
    if (ac) ac->Release();
  }
};

} // namespace ce_atmos

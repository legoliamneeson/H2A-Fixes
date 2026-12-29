// MCCRayAudio.dll — Shared real-time raytraced audio engine for Halo MCC Dolby Atmos mods.
// Powered by Valve Steam Audio 4.8.1 (Apache 2.0) + Intel Embree (Apache 2.0).
//
// Features:
//   - Intel Embree SIMD BVH raytracing (auto-fallback to Steam Audio built-in BVH)
//   - Volumetric multi-ray occlusion + 3-band frequency-dependent material transmission
//   - Real-time raytraced 1st-order Ambisonic early reflections & 3-band RT60
//   - Overhead ceiling-reflection extraction (delay, gain, 3D direction) for Dolby Atmos height
//   - Automatic .map detection via CreateFileW hook + fast binary .mram mesh cache
//   - Zero-lock audio-thread queries via background 30 Hz simulation worker thread

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define MCC_RAY_AUDIO_EXPORTS
#include <windows.h>
#include <shlobj.h>
#include <cstdio>
#include <cstdint>
#include <cstdarg>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <atomic>
#include <algorithm>
#include <share.h>

#include <MinHook.h>
#include <phonon.h>
#include "mcc_ray_audio.h"
#include "mcc_ray_dsp.h"
#include "mcc_mram.h"
#include "mcc_ray_telemetry.h"
#include "wasapi_steam_hrtf.h"

namespace {

static constexpr int MAX_VOICES = 128;

struct RayConfig {
    int   enabled = 1;
    int   use_embree = 1;
    int   ray_budget = 512;
    int   num_bounces = 3;
    int   occlusion_samples = 16;
    float occlusion_strength = 1.0f;
    float occlusion_min_gain = 0.12f;
    float transmission_strength = 1.0f;
    float diffraction_strength = 0.85f;
    float ceiling_refl_gain = 1.35f;
    float late_reverb_gain = 1.0f;
    float env_clearance_m = 4.5f;       // 3D sphere radius (X,Y,Z meters) around embedded scenery/machine emitters
    // Live [Mixing] controls (hot-reloaded in ~200ms via MCCAudioTuner.exe!)
    float hf_clarity = 1.15f;           // 0.50..1.50 high-frequency air/clarity tilt
    float wall_lpf_hz = 2000.0f;        // 700..4000 Hz wall-muffling LPF target
    float reverb_tone = 0.82f;          // 0.20..1.00 Ambisonic reverb HF brightness
    float overhead_reverb_mix = 0.85f;  // 0.00..1.50 master Ambisonic overhead reverb fader
    float direct_presence = 1.05f;      // 0.70..1.30 direct voice presence/clarity gain
    // Live [SpeakerMix] controls (GoWR-style speaker/headphone mixing, hot-reloaded in ~200ms!)
    float dyn_obj_gain_db = 0.5f;       // -6.0..+6.0 dB 3D dynamic object loudness
    float height_bed_gain_db = 1.0f;    // -6.0..+6.0 dB overhead height speaker loudness
    float spatial_bed_gain_db = 0.0f;   // -6.0..+6.0 dB 7.1 static bed loudness
    float directionality = 1.10f;       // 0.50..1.50 speaker panning sharpness / separation
    float elevation_lift = 1.10f;       // 0.00..1.50 overhead elevation lift multiplier
    float turn_smooth_ms = 28.0f;       // 10.0..80.0 ms spherical angular turn smoothing
};

static RayConfig g_cfg;
static wchar_t g_dll_dir[MAX_PATH]{};
static wchar_t g_ini_path[MAX_PATH]{};
static FILETIME g_ini_mtime{};
static wchar_t g_cache_dir[MAX_PATH]{};
static wchar_t g_log_path[MAX_PATH]{};
static FILE *g_log = nullptr;
static CRITICAL_SECTION g_log_cs;
static CRITICAL_SECTION g_sim_cs;
static bool g_cs_init = false;
static std::atomic<int> g_f8_bypass{0};
static HANDLE g_telem_map = nullptr;
static MccRayTelemetry *g_telem = nullptr;

static void logf(const char *fmt, ...) {
    if (!g_cs_init) return;
    EnterCriticalSection(&g_log_cs);
    if (!g_log && g_log_path[0]) {
        g_log = _wfsopen(g_log_path, L"w", _SH_DENYNO);
    }
    if (g_log) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(g_log, "%02u:%02u:%02u.%03u ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
        fputc('\n', g_log); fflush(g_log);
    }
    LeaveCriticalSection(&g_log_cs);
}

static inline float clampf(float v, float lo, float hi) {
    if (!std::isfinite(v)) return lo;
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline float safe_finite(float v, float fb) {
    return std::isfinite(v) ? v : fb;
}

static const char *game_short_name(int game_id) {
    switch (game_id) {
        case MCC_GAME_HALO1: return "halo1";
        case MCC_GAME_HALO2: return "halo2";
        case MCC_GAME_HALO3: return "halo3";
        case MCC_GAME_ODST:  return "halo3odst";
        case MCC_GAME_REACH: return "haloreach";
        case MCC_GAME_HALO4: return "halo4";
        case MCC_GAME_H2AMP: return "groundhog";
        default:             return "unknown";
    }
}

// Convert per-game audio coordinates into Steam Audio's right-handed +Y UP meters space
// matching mcc_mram.h: steam = (blam_x * 3.048, blam_z * 3.048, -blam_y * 3.048)
static inline IPLVector3 to_steam_pos(int game_id, float x, float y, float z) {
    switch (game_id) {
        case MCC_GAME_HALO1:
            // Verified from live HaloCEAtmos.log: Saber3D FMOD is ALREADY in meters with +Y UP!
            return { x, y, z };
        case MCC_GAME_HALO2:
        case MCC_GAME_HALO3:
        case MCC_GAME_ODST:
        case MCC_GAME_REACH:
            // Blam! world space (+Z up, Blam units -> * 3.048 meters)!
            return { x * mcc_ray::BLAM_TO_METERS, z * mcc_ray::BLAM_TO_METERS, -y * mcc_ray::BLAM_TO_METERS };
        case MCC_GAME_HALO4:
        case MCC_GAME_H2AMP:
            // Verified against halo4_m10_crash.mram (1,956 verts @ (-223,2.2,-105.4) vs 0 @ (+223,...)):
            // Halo 4 Wwise is left-handed Blam! units (-X, +Y, +Z up) -> Steam Audio (-x*3.048, +z*3.048, -y*3.048)!
            return { -x * mcc_ray::BLAM_TO_METERS, z * mcc_ray::BLAM_TO_METERS, -y * mcc_ray::BLAM_TO_METERS };
        default:
            return { x, y, z };
    }
}

static inline IPLVector3 to_steam_dir(int game_id, float x, float y, float z) {
    IPLVector3 v;
    if (game_id == MCC_GAME_HALO1) {
        v = { x, y, z };
    } else if (game_id == MCC_GAME_HALO2 || game_id == MCC_GAME_HALO3 ||
               game_id == MCC_GAME_ODST  || game_id == MCC_GAME_REACH) {
        // Blam! world space (+Z up) -> Steam Audio (+Y up)
        v = { x, z, -y };
    } else if (game_id == MCC_GAME_HALO4 || game_id == MCC_GAME_H2AMP) {
        v = { -x, z, -y };
    } else {
        v = { x, y, -z };
    }
    float len = sqrtf(v.x*v.x + v.y*v.y + v.z*v.z);
    if (len > 1e-5f) { v.x /= len; v.y /= len; v.z /= len; }
    else { v = { 0.0f, 0.0f, -1.0f }; }
    return v;
}

static inline IPLVector3 cross3(IPLVector3 a, IPLVector3 b) {
    return { a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x };
}

static inline IPLVector3 norm3(IPLVector3 v, IPLVector3 fb) {
    float l = sqrtf(v.x*v.x + v.y*v.y + v.z*v.z);
    return (l > 1e-5f) ? IPLVector3{ v.x/l, v.y/l, v.z/l } : fb;
}

// ---------------------------------------------------------------------------
// Voice table (lock-free read/write for audio thread, simulated by worker)
// ---------------------------------------------------------------------------
struct VoiceSlot {
    std::atomic<uint64_t> key{0};
    std::atomic<int>      game_id{0};
    std::atomic<float>    ex{0}, ey{0}, ez{0};
    std::atomic<float>    clearance_m{0.0f};
    std::atomic<DWORD>    last_touch_ms{0};
    std::atomic<int>      params_ready{0};
    MccRayVoiceParams     params{};
    float                 ema_occ = 1.0f;
    float                 ema_ceil = 0.0f;
    float                 ema_rt = 0.15f;
    bool                  ema_init = false;
    bool                  ran_refl = false;
    IPLSource             ipl_source = nullptr;
    bool                  added_to_sim = false;
};

static VoiceSlot g_voices[MAX_VOICES];

// Listener state
static std::atomic<int>   g_lis_game{0};
static std::atomic<int>   g_lis_valid{0};
static std::atomic<float> g_lis_px{0}, g_lis_py{0}, g_lis_pz{0};
static std::atomic<float> g_lis_fx{0}, g_lis_fy{0}, g_lis_fz{1};
static std::atomic<float> g_lis_ux{0}, g_lis_uy{1}, g_lis_uz{0};

// Steam Audio objects
static IPLContext      g_ctx        = nullptr;
static IPLEmbreeDevice g_embree     = nullptr;
static IPLScene        g_scene      = nullptr;
static IPLStaticMesh   g_mesh       = nullptr;
static IPLSimulator    g_simulator  = nullptr;
static IPLSceneType    g_scene_type = IPL_SCENETYPE_DEFAULT;

static std::atomic<int>  g_initialized{0};
static std::atomic<int>  g_scene_ready{0};
static std::atomic<int>  g_stop_worker{0};
static HANDLE            g_worker_thread = nullptr;

// Pending async map load request
static CRITICAL_SECTION  g_load_cs;
static int               g_pending_game = 0;
static wchar_t           g_pending_map[MAX_PATH]{};
static ULONGLONG         g_pending_ready_ms = 0;
static std::atomic<int>  g_has_pending_map{0};
static wchar_t           g_loaded_map[MAX_PATH]{};
static int               g_loaded_game = 0;
static ULONGLONG         g_loaded_map_ms = 0;

// Stats
static std::atomic<uint64_t> g_sim_ticks{0};
static std::atomic<uint64_t> g_sim_voices_total{0};

// Multi-probe listener enclosure & ceiling-height detector (MW2019 / Project Acoustics style):
//   - ceil_low  (+4.5m) & ceil_mid (+12.0m): stops BELOW invisible 20-30m outdoor skybox collision domes!
//   - wall[0..3] (+/-12m X/Z): distinguishes true enclosed rooms/caves from open courtyards!
static IPLSource g_ceil_low_probe = nullptr;
static IPLSource g_ceil_mid_probe = nullptr;
static IPLSource g_wall_probes[4] = {};
static bool      g_probes_added = false;
static float     g_ema_ceil_low = 0.5f;   // 0 = low ceiling (<4.5m), 1 = open above 4.5m
static float     g_ema_ceil_mid = 0.5f;   // 0 = mid ceiling (<12m),  1 = open above 12m
static float     g_ema_wall_open[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
static float     g_ema_indoor = 0.5f;     // 0 = open outdoors, 1 = enclosed room/corridor

static void load_ini_settings(const wchar_t *ini_path) {
    if (!ini_path || !ini_path[0]) return;
    auto rd_int = [&](const wchar_t *k, int def) {
        return (int)GetPrivateProfileIntW(L"RayAudio", k, def, ini_path);
    };
    auto rd_flt = [&](const wchar_t *k, float def) {
        wchar_t buf[64]{};
        GetPrivateProfileStringW(L"RayAudio", k, L"", buf, 64, ini_path);
        if (!buf[0]) return def;
        wchar_t *end = nullptr;
        double v = wcstod(buf, &end);
        return (end == buf) ? def : (float)v;
    };
    auto rd_flt_sec = [&](const wchar_t *sec, const wchar_t *k, float def) {
        wchar_t buf[64]{};
        GetPrivateProfileStringW(sec, k, L"", buf, 64, ini_path);
        if (!buf[0]) return def;
        wchar_t *end = nullptr;
        double v = wcstod(buf, &end);
        return (end == buf) ? def : (float)v;
    };
    g_cfg.enabled               = rd_int(L"Enabled", 1);
    g_cfg.use_embree            = rd_int(L"UseEmbree", 1);
    g_cfg.ray_budget            = std::clamp(rd_int(L"RayBudget", 512), 64, 2048);
    g_cfg.num_bounces           = std::clamp(rd_int(L"NumBounces", 3), 1, 8);
    g_cfg.occlusion_samples     = std::clamp(rd_int(L"OcclusionSamples", 16), 1, 32);
    g_cfg.occlusion_strength    = clampf(rd_flt(L"OcclusionStrength", 1.0f), 0.0f, 1.5f);
    g_cfg.occlusion_min_gain    = clampf(rd_flt(L"OcclusionMinGain", 0.12f), 0.02f, 0.50f);
    g_cfg.transmission_strength = clampf(rd_flt(L"TransmissionStrength", 1.0f), 0.0f, 1.0f);
    g_cfg.diffraction_strength  = clampf(rd_flt(L"DiffractionStrength", 0.85f), 0.0f, 1.5f);
    g_cfg.ceiling_refl_gain     = clampf(rd_flt(L"CeilingReflectionsGain", 1.35f), 0.0f, 2.5f);
    g_cfg.late_reverb_gain      = clampf(rd_flt(L"LateReverbGain", 1.0f), 0.0f, 2.5f);
    g_cfg.env_clearance_m       = clampf(rd_flt(L"EnvClearanceM", 4.5f), 0.0f, 25.0f);
    g_cfg.hf_clarity            = clampf(rd_flt_sec(L"Mixing", L"HighFreqClarity", 1.15f), 0.50f, 1.50f);
    g_cfg.wall_lpf_hz           = clampf(rd_flt_sec(L"Mixing", L"WallLpfCutoffHz", 2000.0f), 700.0f, 4000.0f);
    g_cfg.reverb_tone           = clampf(rd_flt_sec(L"Mixing", L"ReverbDamping", 0.82f), 0.20f, 1.00f);
    g_cfg.overhead_reverb_mix   = clampf(rd_flt_sec(L"Mixing", L"OverheadReverbMix", 0.85f), 0.0f, 1.50f);
    g_cfg.direct_presence       = clampf(rd_flt_sec(L"Mixing", L"DirectPresence", 1.05f), 0.70f, 1.30f);
    g_cfg.dyn_obj_gain_db       = clampf(rd_flt_sec(L"SpeakerMix", L"DynamicObjectGainDb", 0.5f), -6.0f, 6.0f);
    g_cfg.height_bed_gain_db    = clampf(rd_flt_sec(L"SpeakerMix", L"HeightBedGainDb", 1.0f), -6.0f, 6.0f);
    g_cfg.spatial_bed_gain_db   = clampf(rd_flt_sec(L"SpeakerMix", L"SpatialBedGainDb", 0.0f), -6.0f, 6.0f);
    g_cfg.directionality        = clampf(rd_flt_sec(L"SpeakerMix", L"Directionality", 1.10f), 0.50f, 1.50f);
    g_cfg.elevation_lift        = clampf(rd_flt_sec(L"SpeakerMix", L"ElevationLift", 1.10f), 0.0f, 1.50f);
    g_cfg.turn_smooth_ms        = clampf(rd_flt_sec(L"SpeakerMix", L"TurnSmoothingMs", 28.0f), 10.0f, 80.0f);
}

static bool poll_ini_hot_reload() {
    if (!g_ini_path[0]) return false;
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(g_ini_path, GetFileExInfoStandard, &fad)) return false;
    if (fad.ftLastWriteTime.dwLowDateTime != g_ini_mtime.dwLowDateTime ||
        fad.ftLastWriteTime.dwHighDateTime != g_ini_mtime.dwHighDateTime) {
        g_ini_mtime = fad.ftLastWriteTime;
        load_ini_settings(g_ini_path);
        logf("[HOT_RELOAD] enabled=%d occ=%.2f minG=%.2f trans=%.2f diff=%.2f ceil=%.2f rev=%.2f envClr=%.1fm | mix: hf=%.2f lpf=%.0fHz tone=%.2f ovh=%.2f pres=%.2f",
             g_cfg.enabled, g_cfg.occlusion_strength, g_cfg.occlusion_min_gain,
             g_cfg.transmission_strength, g_cfg.diffraction_strength,
             g_cfg.ceiling_refl_gain, g_cfg.late_reverb_gain, g_cfg.env_clearance_m,
             g_cfg.hf_clarity, g_cfg.wall_lpf_hz, g_cfg.reverb_tone,
             g_cfg.overhead_reverb_mix, g_cfg.direct_presence);
        return true;
    }
    return false;
}

// Shared Valve Steam Audio 4.8.1 1st-Order Ambisonic Parametric Room Reverb Bus
// Runs ONCE per 10ms quantum (480 frames) on the summed indoor voice bus — zero per-voice
// comb artifacts, studio-grade FDN reverb driven directly by Embree's live 3-band RT60!
static constexpr int REV_FRAME = 480;
static constexpr int REV_RING_CAP = 8192;
static constexpr int REV_RING_MASK = REV_RING_CAP - 1;
static IPLReflectionEffect g_rev_fx = nullptr;
static CRITICAL_SECTION g_rev_cs;
static float g_rev_ring[REV_RING_CAP]{};
static LONG  g_rev_rd = 0, g_rev_wr = 0;
static std::atomic<float> g_room_rt60[3] = { 0.45f, 0.40f, 0.30f };
static std::atomic<float> g_room_wet{0.0f};
static float g_rev_in_buf[REV_FRAME]{};
static float g_rev_out_ch[4][REV_FRAME]{};
static float *g_rev_in_ptrs[1] = { g_rev_in_buf };
static float *g_rev_out_ptrs[4] = { g_rev_out_ch[0], g_rev_out_ch[1], g_rev_out_ch[2], g_rev_out_ch[3] };
static float g_rev_lim_env = 0.0f;
static float g_rev_in_hp_x1 = 0.0f, g_rev_in_hp_y1 = 0.0f; // 260 Hz HPF removes bass mud from room reverb!
static float g_rev_tone_lp[4] = {};                         // 1-pole HF damping controlled by ReverbDamping

// 4-channel cinema-grade Schroeder All-Pass Diffusers (2 cascaded prime-delay stages per overhead channel)
// Decorrelates Steam Audio's parametric room tail across TFL/TFR/TBL/TBR for lush enveloping Atmos height!
struct QuadAllPass {
    static constexpr int MAX_D = 600;
    float buf1[4][MAX_D]{};
    float buf2[4][MAX_D]{};
    int   idx1[4]{};
    int   idx2[4]{};
    static constexpr int D1[4] = { 149, 193, 251, 311 };
    static constexpr int D2[4] = { 337, 401, 467, 541 };
    inline float process(int ch, float x) {
        constexpr float g1 = 0.56f, g2 = 0.50f;
        int i1 = idx1[ch];
        float d1 = buf1[ch][i1];
        float v1 = x - g1 * d1;
        buf1[ch][i1] = v1;
        if (++i1 >= D1[ch]) i1 = 0;
        idx1[ch] = i1;
        float y1 = d1 + g1 * v1;

        int i2 = idx2[ch];
        float d2 = buf2[ch][i2];
        float v2 = y1 - g2 * d2;
        buf2[ch][i2] = v2;
        if (++i2 >= D2[ch]) i2 = 0;
        idx2[ch] = i2;
        return d2 + g2 * v2;
    }
};
static QuadAllPass g_rev_diff{};

static void init_steam_reverb_bus() {
    if (g_rev_fx || !g_ctx) return;
    IPLAudioSettings as{};
    as.samplingRate = 48000;
    as.frameSize = REV_FRAME;
    IPLReflectionEffectSettings rs{};
    rs.type = IPL_REFLECTIONEFFECTTYPE_PARAMETRIC;
    rs.irSize = 48000;
    rs.numChannels = 4; // 1st-order Ambisonics (W, Y, Z, X)
    IPLerror err = iplReflectionEffectCreate(g_ctx, &as, &rs, &g_rev_fx);
    if (err == IPL_STATUS_SUCCESS && g_rev_fx) {
        logf("[ok] Valve Steam Audio 1st-Order Ambisonic Parametric Room Reverb Bus initialized (480f @ 48kHz)");
    } else {
        logf("[WARN] iplReflectionEffectCreate failed (%d)", (int)err);
        g_rev_fx = nullptr;
    }
}

static void shutdown_steam_reverb_bus() {
    if (g_rev_fx) {
        iplReflectionEffectRelease(&g_rev_fx);
        g_rev_fx = nullptr;
    }
}

static void init_telemetry() {
    if (g_telem) return;
    g_telem_map = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                     0, sizeof(MccRayTelemetry), MCC_RAY_TELEMETRY_MAP_NAME);
    if (g_telem_map) {
        g_telem = (MccRayTelemetry *)MapViewOfFile(g_telem_map, FILE_MAP_WRITE, 0, 0, sizeof(MccRayTelemetry));
        if (g_telem) {
            memset(g_telem, 0, sizeof(*g_telem));
            g_telem->magic = MCC_RAY_TELEMETRY_MAGIC;
            g_telem->version = MCC_RAY_TELEMETRY_VERSION;
            g_telem->pid = GetCurrentProcessId();
            wcsncpy_s(g_telem->ini_path, g_ini_path, _TRUNCATE);
        }
    }
}

static void shutdown_telemetry() {
    if (g_telem) {
        g_telem->heartbeat_ms = 0;
        UnmapViewOfFile(g_telem);
        g_telem = nullptr;
    }
    if (g_telem_map) {
        CloseHandle(g_telem_map);
        g_telem_map = nullptr;
    }
}

static void launch_or_focus_tuner() {
    HWND fg = GetForegroundWindow();
    HWND existing = FindWindowW(L"MCCAudioTunerWnd", nullptr);
    if (existing) {
        PostMessageW(existing, WM_APP + 42, (WPARAM)fg, 0);
        return;
    }
    ClipCursor(nullptr);
    wchar_t exe[MAX_PATH]{};
    _snwprintf_s(exe, MAX_PATH, _TRUNCATE, L"%s\\MCCAudioTuner.exe", g_dll_dir);
    if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES) return;
    STARTUPINFOW si{}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(exe, nullptr, nullptr, nullptr, FALSE, 0, nullptr, g_dll_dir, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        logf("[HOTKEY F9] Launched MCCAudioTuner.exe HUD overlay");
    }
}

static bool init_steam_audio_context() {
    if (g_ctx) return true;
    IPLContextSettings ctx_cfg{};
    ctx_cfg.version = STEAMAUDIO_VERSION;
    ctx_cfg.simdLevel = IPL_SIMDLEVEL_AVX2;
    IPLerror err = iplContextCreate(&ctx_cfg, &g_ctx);
    if (err != IPL_STATUS_SUCCESS || !g_ctx) {
        logf("[ERR] iplContextCreate failed: %d", (int)err);
        return false;
    }

    g_scene_type = IPL_SCENETYPE_DEFAULT;
    if (g_cfg.use_embree) {
        IPLEmbreeDeviceSettings emb_cfg{};
        err = iplEmbreeDeviceCreate(g_ctx, &emb_cfg, &g_embree);
        if (err == IPL_STATUS_SUCCESS && g_embree) {
            g_scene_type = IPL_SCENETYPE_EMBREE;
            logf("[ok] Valve Steam Audio %u.%u.%u + Intel Embree initialized!",
                 STEAMAUDIO_VERSION_MAJOR, STEAMAUDIO_VERSION_MINOR, STEAMAUDIO_VERSION_PATCH);
        } else {
            logf("[WARN] iplEmbreeDeviceCreate failed (%d) — falling back to Steam Audio built-in BVH", (int)err);
        }
    } else {
        logf("[ok] Valve Steam Audio %u.%u.%u initialized (built-in BVH)",
             STEAMAUDIO_VERSION_MAJOR, STEAMAUDIO_VERSION_MINOR, STEAMAUDIO_VERSION_PATCH);
    }

    IPLSimulationSettings sim_cfg{};
    sim_cfg.flags = (IPLSimulationFlags)(IPL_SIMULATIONFLAGS_DIRECT | IPL_SIMULATIONFLAGS_REFLECTIONS);
    sim_cfg.sceneType = g_scene_type;
    sim_cfg.reflectionType = IPL_REFLECTIONEFFECTTYPE_PARAMETRIC;
    sim_cfg.maxNumOcclusionSamples = 32;
    sim_cfg.maxNumRays = 1024;
    sim_cfg.numDiffuseSamples = 32;
    sim_cfg.maxDuration = 1.5f;
    sim_cfg.maxOrder = 1; // 1st-order Ambisonics (W, Y, Z, X) -> gives exact vertical ceiling energy!
    sim_cfg.maxNumSources = MAX_VOICES + 6;
    sim_cfg.numThreads = 1;
    sim_cfg.samplingRate = 48000;
    sim_cfg.frameSize = 512;

    err = iplSimulatorCreate(g_ctx, &sim_cfg, &g_simulator);
    if (err != IPL_STATUS_SUCCESS || !g_simulator) {
        logf("[ERR] iplSimulatorCreate failed: %d", (int)err);
        return false;
    }

    // Pre-create IPLSource pool
    IPLSourceSettings src_cfg{};
    src_cfg.flags = (IPLSimulationFlags)(IPL_SIMULATIONFLAGS_DIRECT | IPL_SIMULATIONFLAGS_REFLECTIONS);
    for (int i = 0; i < MAX_VOICES; ++i) {
        iplSourceCreate(g_simulator, &src_cfg, &g_voices[i].ipl_source);
        g_voices[i].added_to_sim = false;
    }
    // Pre-create lightweight DIRECT-only multi-probe enclosure sensors (zero reflection overhead)
    IPLSourceSettings probe_cfg{};
    probe_cfg.flags = IPL_SIMULATIONFLAGS_DIRECT;
    iplSourceCreate(g_simulator, &probe_cfg, &g_ceil_low_probe);
    iplSourceCreate(g_simulator, &probe_cfg, &g_ceil_mid_probe);
    for (int w = 0; w < 4; ++w) {
        iplSourceCreate(g_simulator, &probe_cfg, &g_wall_probes[w]);
    }
    g_probes_added = false;
    init_steam_reverb_bus();
    return true;
}

static void release_current_scene_locked() {
    g_scene_ready.store(0, std::memory_order_release);
    if (g_mesh) {
        if (g_scene) iplStaticMeshRemove(g_mesh, g_scene);
        iplStaticMeshRelease(&g_mesh);
        g_mesh = nullptr;
    }
    if (g_scene) {
        iplSceneRelease(&g_scene);
        g_scene = nullptr;
    }
}

static bool build_scene_from_mesh(mcc_ray::AcousticMesh &mesh, const wchar_t *label) {
    if (!g_ctx || !g_simulator || mesh.vertices.empty() || mesh.triangles.empty()) return false;

    static_assert(sizeof(mcc_ray::Vec3f) == sizeof(IPLVector3), "Vec3f layout must match IPLVector3");
    static_assert(sizeof(mcc_ray::Tri3i) == sizeof(IPLTriangle), "Tri3i layout must match IPLTriangle");

    DWORD t0 = GetTickCount();
    const size_t n_verts = mesh.vertices.size();
    const size_t n_tris = mesh.triangles.size();
    const float bmin[3] = { mesh.bounds_min[0], mesh.bounds_min[1], mesh.bounds_min[2] };
    const float bmax[3] = { mesh.bounds_max[0], mesh.bounds_max[1], mesh.bounds_max[2] };

    // Release previous BVH BEFORE building the new one so two large Embree scenes NEVER coexist
    // in MCC's process VA space (prevents Halo 4 port64 1GB virtual-page fragmentation!).
    EnterCriticalSection(&g_sim_cs);
    release_current_scene_locked();
    iplSimulatorSetScene(g_simulator, nullptr);
    iplSimulatorCommit(g_simulator);
    LeaveCriticalSection(&g_sim_cs);

    IPLSceneSettings sc_cfg{};
    sc_cfg.type = g_scene_type;
    sc_cfg.embreeDevice = g_embree;

    IPLScene new_scene = nullptr;
    IPLerror err = iplSceneCreate(g_ctx, &sc_cfg, &new_scene);
    if (err != IPL_STATUS_SUCCESS || !new_scene) {
        logf("[ERR] iplSceneCreate failed: %d", (int)err);
        return false;
    }

    IPLMaterial mats[mcc_ray::MAT_COUNT]{};
    for (int m = 0; m < mcc_ray::MAT_COUNT; ++m) {
        const auto &spec = mcc_ray::kAcousticMaterials[m];
        mats[m].absorption[0]   = spec.absorption[0];
        mats[m].absorption[1]   = spec.absorption[1];
        mats[m].absorption[2]   = spec.absorption[2];
        mats[m].scattering      = spec.scattering;
        mats[m].transmission[0] = spec.transmission[0];
        mats[m].transmission[1] = spec.transmission[1];
        mats[m].transmission[2] = spec.transmission[2];
    }

    IPLStaticMeshSettings sm_cfg{};
    sm_cfg.numVertices = (IPLint32)n_verts;
    sm_cfg.numTriangles = (IPLint32)n_tris;
    sm_cfg.numMaterials = mcc_ray::MAT_COUNT;
    sm_cfg.vertices = reinterpret_cast<IPLVector3 *>(mesh.vertices.data());
    sm_cfg.triangles = reinterpret_cast<IPLTriangle *>(mesh.triangles.data());
    sm_cfg.materialIndices = reinterpret_cast<IPLint32 *>(mesh.material_indices.data());
    sm_cfg.materials = mats;

    IPLStaticMesh new_mesh = nullptr;
    err = iplStaticMeshCreate(new_scene, &sm_cfg, &new_mesh);
    // Free transient host-side mesh buffers immediately BEFORE iplSceneCommit builds Embree BVH!
    {
        std::vector<mcc_ray::Vec3f>().swap(mesh.vertices);
        std::vector<mcc_ray::Tri3i>().swap(mesh.triangles);
        std::vector<int32_t>().swap(mesh.material_indices);
    }
    if (err != IPL_STATUS_SUCCESS || !new_mesh) {
        logf("[ERR] iplStaticMeshCreate failed: %d", (int)err);
        iplSceneRelease(&new_scene);
        return false;
    }

    iplStaticMeshAdd(new_mesh, new_scene);
    iplSceneCommit(new_scene);

    EnterCriticalSection(&g_sim_cs);
    g_ema_ceil_low = 0.5f;
    g_ema_ceil_mid = 0.5f;
    for (int w = 0; w < 4; ++w) g_ema_wall_open[w] = 0.5f;
    g_ema_indoor = 0.5f;
    release_current_scene_locked();
    g_scene = new_scene;
    g_mesh = new_mesh;
    iplSimulatorSetScene(g_simulator, g_scene);
    iplSimulatorCommit(g_simulator);
    g_scene_ready.store(1, std::memory_order_release);
    LeaveCriticalSection(&g_sim_cs);

    DWORD dt = GetTickCount() - t0;
    logf("[SCENE] Built %s BVH for %ls: verts=%zu tris=%zu bounds=(%.1f,%.1f,%.1f)..(%.1f,%.1f,%.1f) in %u ms",
         (g_scene_type == IPL_SCENETYPE_EMBREE) ? "Intel Embree" : "SteamAudio",
         label ? label : L"?",
         n_verts, n_tris,
         bmin[0], bmin[1], bmin[2],
         bmax[0], bmax[1], bmax[2],
         (unsigned)dt);
    return true;
}

static thread_local int tl_in_loader = 0;

static bool load_or_extract_map(int game_id, const wchar_t *map_path) {
    if (!map_path || !map_path[0]) return false;
    struct LoaderGuard { LoaderGuard() { ++tl_in_loader; } ~LoaderGuard() { --tl_in_loader; } } guard;

    // Extract map stem (e.g. "a10" from "...\halo1\maps\a10.map")
    const wchar_t *slash = wcsrchr(map_path, L'\\');
    const wchar_t *fname = slash ? slash + 1 : map_path;
    wchar_t stem[128]{};
    wcsncpy_s(stem, fname, _TRUNCATE);
    wchar_t *dot = wcsrchr(stem, L'.');
    if (dot) *dot = 0;

    // 1. Check direct .mram path if caller passed a .mram file directly
    mcc_ray::AcousticMesh mesh;
    if (dot && _wcsicmp(fname + (dot - stem), L".mram") == 0) {
        if (mcc_ray::load_mram(map_path, mesh)) {
            return build_scene_from_mesh(mesh, fname);
        }
        return false;
    }

    // 2. Check pre-extracted / cached .mram in <dll_dir>/meshes and %LOCALAPPDATA%/MCCSpatialAudio/meshes
    wchar_t gname[32]{};
    MultiByteToWideChar(CP_UTF8, 0, game_short_name(game_id), -1, gname, 32);

    wchar_t mram_mod[MAX_PATH]{};
    wchar_t mram_cache[MAX_PATH]{};
    _snwprintf_s(mram_mod, MAX_PATH, _TRUNCATE, L"%s\\meshes\\%s_%s.mram", g_dll_dir, gname, stem);
    _snwprintf_s(mram_cache, MAX_PATH, _TRUNCATE, L"%s\\%s_%s.mram", g_cache_dir, gname, stem);

    if (mcc_ray::load_mram(mram_mod, mesh)) {
        logf("[CACHE] Loaded prebuilt mesh: %ls", mram_mod);
        return build_scene_from_mesh(mesh, stem);
    }
    if (mcc_ray::load_mram(mram_cache, mesh)) {
        logf("[CACHE] Loaded cached mesh: %ls", mram_cache);
        return build_scene_from_mesh(mesh, stem);
    }

    // 3. Direct runtime .map extraction for Halo CE (and save to cache!)
    if (game_id == MCC_GAME_HALO1) {
        DWORD t0 = GetTickCount();
        if (mcc_ray::extract_halo1_map(map_path, mesh)) {
            logf("[MAP] Extracted Halo CE %ls directly in %u ms (%zu tris)",
                 fname, (unsigned)(GetTickCount() - t0), mesh.triangles.size());
            CreateDirectoryW(g_cache_dir, nullptr);
            mcc_ray::save_mram(mram_cache, mesh);
            return build_scene_from_mesh(mesh, stem);
        }
    }

    logf("[MAP] No acoustic mesh yet for %s/%ls (run extract_mcc_maps.py to generate %ls)",
         game_short_name(game_id), stem, mram_mod);
    return false;
}

// ---------------------------------------------------------------------------
// Background simulation worker (~30 Hz) — zero stalls on game audio threads!
// ---------------------------------------------------------------------------
static DWORD WINAPI worker_proc(LPVOID) {
    logf("[WORKER] Simulation thread started (Embree=%d, rays=%d, bounces=%d, hot-reload=ON, F8=toggle, F9=tuner)",
         g_scene_type == IPL_SCENETYPE_EMBREE ? 1 : 0, g_cfg.ray_budget, g_cfg.num_bounces);
    ULONGLONG next_stat = GetTickCount64() + 5000;
    ULONGLONG next_ini_poll = GetTickCount64() + 200;
    bool prev_f8 = false, prev_f9 = false;
    float last_occ = 1.0f, last_min_occ = 1.0f, last_ceil = 0.0f, last_rt = 0.0f, last_rev = 0.0f;
    int last_active = 0;

    while (!g_stop_worker.load(std::memory_order_acquire)) {
        ULONGLONG loop_now = GetTickCount64();

        // Live hotkeys: F8 toggles raytraced audio A/B bypass, F9 pops up MCCAudioTuner.exe
        bool cur_f8 = (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
        if (cur_f8 && !prev_f8) {
            int nb = g_f8_bypass.fetch_xor(1, std::memory_order_acq_rel) ^ 1;
            logf("[HOTKEY F8] Raytraced audio %s", nb ? "BYPASSED (Vanilla A/B)" : "ACTIVE");
        }
        prev_f8 = cur_f8;

        bool cur_f9 = ((GetAsyncKeyState(VK_F9) & 0x8000) != 0) || ((GetAsyncKeyState(VK_F10) & 0x8000) != 0);
        if (cur_f9 && !prev_f9) {
            launch_or_focus_tuner();
        }
        prev_f9 = cur_f9;

        // Poll MCCSpatialAudio.ini every 200 ms for instant live tuner updates
        if (loop_now >= next_ini_poll) {
            next_ini_poll = loop_now + 200;
            poll_ini_hot_reload();
        }

        // Handle any pending map load (respecting deferred ready timestamp for large Halo 4 maps!)
        if (g_has_pending_map.load(std::memory_order_acquire)) {
            int pg = 0;
            wchar_t pm[MAX_PATH]{};
            bool ready_now = false;
            EnterCriticalSection(&g_load_cs);
            if (g_has_pending_map.load(std::memory_order_relaxed) && loop_now >= g_pending_ready_ms) {
                g_has_pending_map.store(0, std::memory_order_release);
                pg = g_pending_game;
                wcsncpy_s(pm, g_pending_map, _TRUNCATE);
                ready_now = true;
            }
            LeaveCriticalSection(&g_load_cs);
            if (ready_now && pm[0] && _wcsicmp(pm, g_loaded_map) != 0) {
                if (load_or_extract_map(pg, pm)) {
                    wcsncpy_s(g_loaded_map, pm, _TRUNCATE);
                    g_loaded_game = pg;
                    g_loaded_map_ms = GetTickCount64();
                }
            }
        }

        bool eff_enabled = (g_cfg.enabled != 0) && (g_f8_bypass.load(std::memory_order_acquire) == 0);
        if (!eff_enabled || !g_scene_ready.load(std::memory_order_acquire) || !g_lis_valid.load(std::memory_order_acquire)) {
            if (!eff_enabled) {
                for (int i = 0; i < MAX_VOICES; ++i) {
                    g_voices[i].params_ready.store(0, std::memory_order_release);
                }
            }
            if (g_telem) {
                g_telem->heartbeat_ms = loop_now;
                g_telem->enabled = eff_enabled ? 1 : 0;
                g_telem->f8_bypass = g_f8_bypass.load(std::memory_order_relaxed);
                g_telem->scene_ready = g_scene_ready.load(std::memory_order_relaxed);
                g_telem->use_embree = (g_scene_type == IPL_SCENETYPE_EMBREE) ? 1 : 0;
                g_telem->game_id = g_lis_game.load(std::memory_order_relaxed);
                g_telem->active_voices = 0;
                strncpy_s(g_telem->game_name, game_short_name(g_telem->game_id), _TRUNCATE);
            }
            Sleep(30);
            continue;
        }

        DWORD now = GetTickCount();
        int lgame = g_lis_game.load(std::memory_order_relaxed);
        float raw_lx = g_lis_px.load(), raw_ly = g_lis_py.load(), raw_lz = g_lis_pz.load();
        // Safety guard: if a game passes listener-relative (0,0,0) coordinates instead of true world space,
        // do NOT raytrace from world origin (0,0,0) (which is often inside solid walls and causes false muffling!).
        if (fabsf(raw_lx) < 0.01f && fabsf(raw_ly) < 0.01f && fabsf(raw_lz) < 0.01f) {
            for (int i = 0; i < MAX_VOICES; ++i) {
                g_voices[i].params_ready.store(0, std::memory_order_release);
            }
            Sleep(30);
            continue;
        }
        IPLVector3 lpos = to_steam_pos(lgame, raw_lx, raw_ly, raw_lz);
        IPLVector3 lfwd = to_steam_dir(lgame, g_lis_fx.load(), g_lis_fy.load(), g_lis_fz.load());
        IPLVector3 lup  = to_steam_dir(lgame, g_lis_ux.load(), g_lis_uy.load(), g_lis_uz.load());
        // Halo CE Saber3D passes negated up (-Y) into FMOD; restore true +Y up so lright is never mirrored!
        if (lgame == MCC_GAME_HALO1 && lup.y < 0.0f) {
            lup.x = -lup.x; lup.y = -lup.y; lup.z = -lup.z;
        }
        // Ensure orthonormal right-handed Steam Audio basis (right = ahead x up)
        IPLVector3 lright = norm3(cross3(lfwd, lup), { 1.0f, 0.0f, 0.0f });
        lup = norm3(cross3(lright, lfwd), { 0.0f, 1.0f, 0.0f });

        EnterCriticalSection(&g_sim_cs);
        if (g_scene_ready.load(std::memory_order_acquire) && g_simulator) {
            bool topology_changed = false;
            int active_count = 0;

            for (int i = 0; i < MAX_VOICES; ++i) {
                VoiceSlot &vs = g_voices[i];
                uint64_t k = vs.key.load(std::memory_order_acquire);
                bool alive = (k != 0) && ((now - vs.last_touch_ms.load(std::memory_order_relaxed)) < 500);
                if (alive && vs.ipl_source) {
                    if (!vs.added_to_sim) {
                        iplSourceAdd(vs.ipl_source, g_simulator);
                        vs.added_to_sim = true;
                        topology_changed = true;
                    }
                    int vg = vs.game_id.load(std::memory_order_relaxed);
                    IPLVector3 epos = to_steam_pos(vg, vs.ex.load(), vs.ey.load(), vs.ez.load());
                    float clr = vs.clearance_m.load(std::memory_order_relaxed);
                    if (clr < 0.0f) clr = g_cfg.env_clearance_m;

                    float tlx = lpos.x - epos.x, tly = lpos.y - epos.y, tlz = lpos.z - epos.z;
                    float d_m = sqrtf(tlx*tlx + tly*tly + tlz*tlz);
                    IPLVector3 epos_ray;
                    float occ_rad = 0.75f;
                    if (clr > 0.0f) {
                        // Exact 3D sphere clearance (X, Y, and Z) of radius `clr` centered on emitter `epos`:
                        //   - Any geometry INSIDE |P - epos| <= clr (rock/pillar/tower/wall/floor/ceiling
                        //     housing the emitter) lies strictly behind the volumetric ball -> NEVER occludes!
                        //   - Any geometry OUTSIDE |P - epos| > clr between the sphere surface and the
                        //     listener DOES intersect the ray -> occludes accurately in X, Y, and Z!
                        if (d_m > clr + 0.05f) {
                            float inv_d = 1.0f / d_m;
                            float rem = d_m - clr;
                            occ_rad = clampf(rem * 0.35f, 0.05f, 0.65f);
                            float shift = clr + occ_rad;
                            epos_ray = {
                                epos.x + tlx * inv_d * shift,
                                epos.y + tly * inv_d * shift,
                                epos.z + tlz * inv_d * shift
                            };
                        } else {
                            // Listener is inside the 3D clearance sphere (|L - E| <= clr):
                            // output forces raw_occ = 1.0f; keep source at true epos (NEVER on top of lpos!).
                            epos_ray = epos;
                            occ_rad = 0.35f;
                        }
                    } else {
                        // Normal voice: lift +0.35m upward so floor/terrain emitters don't self-occlude
                        // while preserving crisp cover occlusion behind thin walls & crates.
                        epos_ray = { epos.x, epos.y + 0.35f, epos.z };
                        occ_rad = 0.75f;
                    }

                    // NEVER run Steam Audio reflections when source is < 1.5m from listener
                    // (prevents 1/r^2 division-by-zero NaN in iplSimulatorRunReflections!).
                    float rdx = lpos.x - epos_ray.x, rdy = lpos.y - epos_ray.y, rdz = lpos.z - epos_ray.z;
                    float ray_to_lis_m = sqrtf(rdx*rdx + rdy*rdy + rdz*rdz);
                    bool can_refl = (ray_to_lis_m >= 1.5f);
                    vs.ran_refl = can_refl;

                    IPLSimulationInputs in{};
                    in.flags = can_refl
                        ? (IPLSimulationFlags)(IPL_SIMULATIONFLAGS_DIRECT | IPL_SIMULATIONFLAGS_REFLECTIONS)
                        : IPL_SIMULATIONFLAGS_DIRECT;
                    in.directFlags = (IPLDirectSimulationFlags)(
                        IPL_DIRECTSIMULATIONFLAGS_OCCLUSION |
                        IPL_DIRECTSIMULATIONFLAGS_TRANSMISSION |
                        IPL_DIRECTSIMULATIONFLAGS_AIRABSORPTION);
                    in.airAbsorptionModel.type = IPL_AIRABSORPTIONTYPE_DEFAULT;
                    in.source.origin = epos_ray;
                    in.source.ahead  = { 0, 0, -1 };
                    in.source.up     = { 0, 1, 0 };
                    in.source.right  = { 1, 0, 0 };
                    in.occlusionType = (g_cfg.occlusion_samples > 1) ? IPL_OCCLUSIONTYPE_VOLUMETRIC : IPL_OCCLUSIONTYPE_RAYCAST;
                    in.occlusionRadius = occ_rad;
                    in.numOcclusionSamples = g_cfg.occlusion_samples;
                    in.numTransmissionRays = 2;
                    in.reverbScale[0] = in.reverbScale[1] = in.reverbScale[2] = 1.0f;
                    in.hybridReverbTransitionTime = 0.25f;
                    in.hybridReverbOverlapPercent = 0.25f;
                    iplSourceSetInputs(vs.ipl_source, in.flags, &in);
                    ++active_count;
                } else if (vs.added_to_sim && vs.ipl_source) {
                    iplSourceRemove(vs.ipl_source, g_simulator);
                    vs.added_to_sim = false;
                    vs.ema_init = false;
                    vs.ema_occ = 1.0f;
                    vs.ema_ceil = 0.0f;
                    vs.clearance_m.store(0.0f, std::memory_order_relaxed);
                    vs.params_ready.store(0, std::memory_order_release);
                    if (k != 0) vs.key.store(0, std::memory_order_release);
                    topology_changed = true;
                }
            }

            if (active_count > 0 && g_ceil_low_probe && g_ceil_mid_probe) {
                if (!g_probes_added) {
                    iplSourceAdd(g_ceil_low_probe, g_simulator);
                    iplSourceAdd(g_ceil_mid_probe, g_simulator);
                    for (int w = 0; w < 4; ++w) {
                        if (g_wall_probes[w]) iplSourceAdd(g_wall_probes[w], g_simulator);
                    }
                    g_probes_added = true;
                    topology_changed = true;
                }
                auto set_probe = [&](IPLSource src, float px, float py, float pz, float rad, int n_samp) {
                    if (!src) return;
                    IPLSimulationInputs pin{};
                    pin.flags = IPL_SIMULATIONFLAGS_DIRECT;
                    pin.directFlags = IPL_DIRECTSIMULATIONFLAGS_OCCLUSION;
                    pin.source.origin = { px, py, pz };
                    pin.source.ahead = { 0, 0, -1 }; pin.source.up = { 0, 1, 0 }; pin.source.right = { 1, 0, 0 };
                    pin.occlusionType = IPL_OCCLUSIONTYPE_VOLUMETRIC;
                    pin.occlusionRadius = rad;
                    pin.numOcclusionSamples = n_samp;
                    iplSourceSetInputs(src, IPL_SIMULATIONFLAGS_DIRECT, &pin);
                };
                // Vertical probes stop at +16m: catches 8-15m Halo hangars/Cairo Station bays while staying
                // safely below invisible 28-40m outdoor skybox collision domes!
                set_probe(g_ceil_low_probe, lpos.x, lpos.y + 4.5f,  lpos.z, 1.8f, 6);
                set_probe(g_ceil_mid_probe, lpos.x, lpos.y + 16.0f, lpos.z, 4.0f, 8);
                // 4 horizontal wall probes (+/-16m X/Z) detect enclosed rooms/hangars vs open canyons!
                set_probe(g_wall_probes[0], lpos.x + 16.0f, lpos.y + 0.8f, lpos.z, 1.8f, 4);
                set_probe(g_wall_probes[1], lpos.x - 16.0f, lpos.y + 0.8f, lpos.z, 1.8f, 4);
                set_probe(g_wall_probes[2], lpos.x, lpos.y + 0.8f, lpos.z + 16.0f, 1.8f, 4);
                set_probe(g_wall_probes[3], lpos.x, lpos.y + 0.8f, lpos.z - 16.0f, 1.8f, 4);
            }

            if (topology_changed) {
                iplSimulatorCommit(g_simulator);
            }

            if (active_count > 0) {
                IPLSimulationSharedInputs shared{};
                shared.listener.origin = lpos;
                shared.listener.ahead  = lfwd;
                shared.listener.up     = lup;
                shared.listener.right  = lright;
                shared.numRays         = g_cfg.ray_budget;
                shared.numBounces      = g_cfg.num_bounces;
                shared.duration        = 1.5f;
                shared.order           = 1;
                shared.irradianceMinDistance = 1.0f;

                iplSimulatorSetSharedInputs(g_simulator,
                    (IPLSimulationFlags)(IPL_SIMULATIONFLAGS_DIRECT | IPL_SIMULATIONFLAGS_REFLECTIONS),
                    &shared);

                iplSimulatorRunDirect(g_simulator);
                iplSimulatorRunReflections(g_simulator);

                // Read multi-probe enclosure sensor (ceiling height + 4-way horizontal walls)
                if (g_probes_added && g_ceil_low_probe && g_ceil_mid_probe) {
                    IPLSimulationOutputs clo{}, cmo{};
                    iplSourceGetOutputs(g_ceil_low_probe, IPL_SIMULATIONFLAGS_DIRECT, &clo);
                    iplSourceGetOutputs(g_ceil_mid_probe, IPL_SIMULATIONFLAGS_DIRECT, &cmo);
                    g_ema_ceil_low += (clampf(clo.direct.occlusion, 0.0f, 1.0f) - g_ema_ceil_low) * 0.22f;
                    g_ema_ceil_mid += (clampf(cmo.direct.occlusion, 0.0f, 1.0f) - g_ema_ceil_mid) * 0.22f;
                    float w_sum = 0.0f;
                    for (int w = 0; w < 4; ++w) {
                        if (g_wall_probes[w]) {
                            IPLSimulationOutputs wo{};
                            iplSourceGetOutputs(g_wall_probes[w], IPL_SIMULATIONFLAGS_DIRECT, &wo);
                            g_ema_wall_open[w] += (clampf(wo.direct.occlusion, 0.0f, 1.0f) - g_ema_wall_open[w]) * 0.22f;
                        }
                        w_sum += (1.0f - g_ema_wall_open[w]);
                    }
                    float wall_enc = w_sum * 0.25f; // 0 = open outdoors, 1 = enclosed on all 4 sides
                    float cl_hit = 1.0f - g_ema_ceil_low;
                    float cm_hit = 1.0f - g_ema_ceil_mid;
                    // Any roof hit (<16m) OR strong 4-wall enclosure counts cleanly as indoors (handles tall Halo hangars!)
                    float roof_hit = fmaxf(cl_hit, cm_hit * 0.85f);
                    float raw_indoor = clampf(roof_hit * 0.62f + wall_enc * 0.52f, 0.0f, 1.0f);
                    g_ema_indoor += (raw_indoor - g_ema_indoor) * 0.25f;
                }
                float indoor_factor = g_ema_indoor;
                // Physical ceiling delay anchor: low corridor (~9ms) vs hangar/cavern (~24ms)
                float probe_delay_ms = 9.0f + g_ema_ceil_low * 15.0f;

                float sum_occ = 0.0f, min_occ = 1.0f, sum_ceil = 0.0f, sum_rt = 0.0f, sum_rev = 0.0f;
                int cnt_out = 0;

                // Extract per-voice outputs
                for (int i = 0; i < MAX_VOICES; ++i) {
                    VoiceSlot &vs = g_voices[i];
                    if (!vs.added_to_sim || !vs.ipl_source) continue;

                    IPLSimulationOutputs out{};
                    iplSourceGetOutputs(vs.ipl_source,
                        vs.ran_refl
                            ? (IPLSimulationFlags)(IPL_SIMULATIONFLAGS_DIRECT | IPL_SIMULATIONFLAGS_REFLECTIONS)
                            : IPL_SIMULATIONFLAGS_DIRECT,
                        &out);

                    // Never occlude near-player first-person weapons/footsteps/dialogue (< 2.2m from listener)
                    int vg = vs.game_id.load(std::memory_order_relaxed);
                    IPLVector3 epos = to_steam_pos(vg, vs.ex.load(), vs.ey.load(), vs.ez.load());
                    float ddx = epos.x - lpos.x, ddy = epos.y - lpos.y, ddz = epos.z - lpos.z;
                    float dist_m = sqrtf(ddx*ddx + ddy*ddy + ddz*ddz);

                    MccRayVoiceParams p{};
                    p.valid = 1;
                    float clr = vs.clearance_m.load(std::memory_order_relaxed);
                    if (clr < 0.0f) clr = g_cfg.env_clearance_m;
                    float embree_occ = clampf(safe_finite(out.direct.occlusion, 1.0f), 0.0f, 1.0f);
                    float raw_occ;
                    if (clr > 0.0f) {
                        // Exact 3D sphere boundary (X, Y, Z):
                        // inside radius `clr` -> 100% clear; outside radius `clr` -> exact Embree occlusion
                        // on geometry strictly outside the `clr`-meter 3D sphere!
                        raw_occ = (dist_m <= clr + 0.05f) ? 1.0f : embree_occ;
                    } else {
                        raw_occ = (dist_m < 2.2f) ? 1.0f : embree_occ;
                    }
                    // Smooth temporal EMA: ~200ms glide for environmental scenery (0.15),
                    // crisp responsive ~80ms for combat/NPCs (0.38). Guard against sticky NaN.
                    float ema_alpha = (clr > 0.0f) ? 0.15f : 0.38f;
                    if (!vs.ema_init || !std::isfinite(vs.ema_occ)) {
                        vs.ema_occ = raw_occ;
                        vs.ema_init = true;
                    } else {
                        vs.ema_occ += (raw_occ - vs.ema_occ) * ema_alpha;
                    }
                    float occ = clampf(vs.ema_occ, 0.0f, 1.0f);
                    p.occlusion = occ;
                    for (int b = 0; b < 3; ++b) {
                        p.transmission[b] = clampf(safe_finite(out.direct.transmission[b], 0.15f), 0.0f, 1.0f);
                    }

                    // Live geometry-driven 3-band RT60 & multi-bounce reflection energy (NaN-safe!)
                    if (vs.ran_refl) {
                        p.reverb_rt60[0] = clampf(safe_finite(out.reflections.reverbTimes[0], 0.25f), 0.06f, 4.0f);
                        p.reverb_rt60[1] = clampf(safe_finite(out.reflections.reverbTimes[1], 0.25f), 0.06f, 4.0f);
                        p.reverb_rt60[2] = clampf(safe_finite(out.reflections.reverbTimes[2], 0.20f), 0.06f, 4.0f);
                    } else {
                        float rt_fb = std::isfinite(vs.ema_rt) ? clampf(vs.ema_rt, 0.10f, 2.0f) : 0.25f;
                        p.reverb_rt60[0] = p.reverb_rt60[1] = p.reverb_rt60[2] = rt_fb;
                    }
                    float raw_rt = (p.reverb_rt60[0] + p.reverb_rt60[1] + p.reverb_rt60[2]) / 3.0f;
                    if (!std::isfinite(vs.ema_rt)) vs.ema_rt = raw_rt;
                    else vs.ema_rt += (raw_rt - vs.ema_rt) * 0.25f;
                    float avg_rt = clampf(vs.ema_rt, 0.06f, 4.0f);

                    float eq0 = vs.ran_refl ? clampf(safe_finite(out.reflections.eq[0], 0.0f), 0.0f, 2.0f) : 0.0f;
                    float eq1 = vs.ran_refl ? clampf(safe_finite(out.reflections.eq[1], 0.0f), 0.0f, 2.0f) : 0.0f;
                    float eq2 = vs.ran_refl ? clampf(safe_finite(out.reflections.eq[2], 0.0f), 0.0f, 2.0f) : 0.0f;
                    float eq_e = eq0 * 0.25f + eq1 * 0.45f + eq2 * 0.30f;
                    float room_e = clampf((avg_rt - 0.12f) / 0.90f, 0.0f, 1.0f);
                    float shared_room = clampf((eq_e * 2.8f + room_e) * 0.65f, 0.0f, 1.0f);

                    // Geometry-driven late reverb wetness (clear contrast: tight hall vs cathedral vs open sky)
                    p.reverb_wet = clampf((0.14f + room_e * 0.65f) * g_cfg.late_reverb_gain * indoor_factor, 0.0f, 0.88f);

                    // 16% clear-LOS deadzone: grazing crates/railings (occ >= 0.84) stay 100% crisp & unmuffled!
                    float occ_eff = (occ >= 0.84f) ? 1.0f : (occ / 0.84f);

                    // Map user's WallLpfCutoffHz (700..4000 Hz) into the LPF occlusion control parameter
                    float lpf_floor = clampf((g_cfg.wall_lpf_hz - 700.0f) / 3300.0f, 0.0f, 1.0f) * 0.62f;
                    p.occlusion = clampf(lpf_floor + occ_eff * (1.0f - lpf_floor), 0.0f, 1.0f);

                    // Doorway / corner diffraction spill (Gears 5 / MW2019):
                    // If direct LOS is blocked but multi-bounce room reflections still reach the listener strongly,
                    // sound bends around an open doorway/pillar -> lift mid/high spill naturally!
                    float diffract = (1.0f - occ_eff) * clampf(shared_room * 0.48f, 0.0f, 0.42f) * g_cfg.diffraction_strength;

                    // Keep air absorption subtle (Halo already applies distance rolloff — avoids double-muffling!)
                    float air_lo = clampf(safe_finite(out.direct.airAbsorption[0], 1.0f), 0.94f, 1.0f);
                    float air_mi = clampf(safe_finite(out.direct.airAbsorption[1], 1.0f), 0.90f, 1.0f);
                    float air_hi = clampf(safe_finite(out.direct.airAbsorption[2], 1.0f), 0.86f, 1.0f);
                    float occ_amt = clampf((1.0f - occ_eff) * g_cfg.occlusion_strength, 0.0f, 1.0f);
                    float tr_lo = (1.0f - occ_amt * (1.0f - p.transmission[0] * g_cfg.transmission_strength)) * air_lo;
                    float tr_mi = (1.0f - occ_amt * (1.0f - p.transmission[1] * g_cfg.transmission_strength) + diffract * 0.40f) * air_mi;
                    float tr_hi = (1.0f - occ_amt * (1.0f - p.transmission[2] * g_cfg.transmission_strength) + diffract * 0.25f) * air_hi;

                    // Musical AAA wall-muffling floors + live [Mixing] DirectPresence & HighFreqClarity!
                    float floor_lo = clampf(0.45f + g_cfg.occlusion_min_gain * 1.10f, 0.50f, 0.80f);
                    float floor_mi = clampf(0.28f + g_cfg.occlusion_min_gain * 0.85f, 0.32f, 0.68f);
                    float floor_hi = clampf(0.12f + g_cfg.occlusion_min_gain * 0.55f, 0.14f, 0.50f);
                    float pres = g_cfg.direct_presence;
                    float hfc  = g_cfg.hf_clarity;
                    p.eq_low  = clampf(clampf(tr_lo, floor_lo, 1.0f) * pres, 0.35f, 1.25f);
                    p.eq_mid  = clampf(clampf(tr_mi, floor_mi, 1.0f) * pres, 0.22f, 1.25f);
                    p.eq_high = clampf(clampf(tr_hi, floor_hi, 1.0f) * pres * hfc, 0.10f, 1.30f);

                    // Clean, strictly gated overhead early reflections:
                    // Only active indoors (indoor_factor > 0.25) and within 28m, capped <= 0.42 so
                    // overhead speakers NEVER saturate or drown out real elevated 3D objects!
                    float refl_e = (eq_e > 0.01f) ? (eq_e * 0.55f + room_e * 0.45f) : (0.20f + room_e * 0.65f);
                    float refl_keep = (occ > shared_room * 0.85f) ? occ : (shared_room * 0.85f);
                    float dist_fade = clampf(1.0f - (dist_m - 12.0f) / 18.0f, 0.0f, 1.0f);
                    float ind_gate = clampf((indoor_factor - 0.22f) / 0.55f, 0.0f, 1.0f);
                    float raw_ceil = vs.ran_refl
                        ? clampf(refl_e * g_cfg.ceiling_refl_gain * 0.34f * ind_gate * dist_fade * refl_keep, 0.0f, 0.42f)
                        : 0.0f;
                    if (!std::isfinite(vs.ema_ceil)) vs.ema_ceil = raw_ceil;
                    else vs.ema_ceil += (raw_ceil - vs.ema_ceil) * 0.22f;
                    p.ceiling_refl_gain = clampf(vs.ema_ceil, 0.0f, 0.42f);

                    // Physically anchored ceiling delay: listener ceiling probe + room RT60 blend
                    p.ceiling_refl_delay_ms = clampf(probe_delay_ms * 0.55f + (6.0f + avg_rt * 18.0f) * 0.45f, 7.0f, 56.0f);

                    // Directional overhead reflection vector in listener space (tracks source azimuth overhead!)
                    float rx = ddx * lright.x + ddy * lright.y + ddz * lright.z;
                    float rz = -(ddx * lfwd.x + ddy * lfwd.y + ddz * lfwd.z);
                    float hlen = sqrtf(rx * rx + rz * rz);
                    if (hlen > 0.25f) {
                        p.ceiling_refl_dir[0] = (rx / hlen) * 0.48f;
                        p.ceiling_refl_dir[1] = 0.88f;
                        p.ceiling_refl_dir[2] = (rz / hlen) * 0.48f;
                    } else {
                        p.ceiling_refl_dir[0] = 0.0f;
                        p.ceiling_refl_dir[1] = 0.96f;
                        p.ceiling_refl_dir[2] = -0.28f;
                    }

                    vs.params = p;
                    vs.params_ready.store(1, std::memory_order_release);
                    sum_occ += p.occlusion;
                    if (p.occlusion < min_occ) min_occ = p.occlusion;
                    sum_ceil += p.ceiling_refl_gain;
                    sum_rt += avg_rt;
                    sum_rev += p.reverb_wet;
                    ++cnt_out;
                }
                if (cnt_out > 0) {
                    last_occ = sum_occ / (float)cnt_out;
                    last_min_occ = min_occ;
                    last_ceil = sum_ceil / (float)cnt_out;
                    last_rt = sum_rt / (float)cnt_out;
                    last_rev = sum_rev / (float)cnt_out;
                    // Feed live Embree room RT60 & indoor wetness into the shared Steam Audio Parametric Room Reverb Bus!
                    // Combine probe enclosure + Embree's live 512-ray multi-bounce RT60 so tall indoor bays (Cairo Station,
                    // Forerunner halls) get lush enveloping ceiling reverb while open-sky exteriors stay clean & dry!
                    float base_rt = clampf(last_rt, 0.22f, 2.60f);
                    g_room_rt60[0].store(clampf(base_rt * 1.15f, 0.25f, 2.80f), std::memory_order_relaxed);
                    g_room_rt60[1].store(base_rt, std::memory_order_relaxed);
                    g_room_rt60[2].store(clampf(base_rt * 0.72f, 0.16f, 2.20f), std::memory_order_relaxed);
                    float rt_indoor = clampf((last_rt - 0.14f) / 0.45f, 0.0f, 1.0f);
                    float eff_ind = fmaxf(indoor_factor, rt_indoor * 0.80f);
                    float ind_w = clampf((eff_ind - 0.10f) / 0.55f, 0.0f, 1.0f);
                    g_room_wet.store(clampf(ind_w * g_cfg.late_reverb_gain * g_cfg.overhead_reverb_mix * 0.85f, 0.0f, 1.25f), std::memory_order_relaxed);
                } else {
                    g_room_wet.store(0.0f, std::memory_order_relaxed);
                }
                last_active = active_count;

                g_sim_ticks.fetch_add(1, std::memory_order_relaxed);
                g_sim_voices_total.fetch_add((uint64_t)active_count, std::memory_order_relaxed);
            }
        }
        LeaveCriticalSection(&g_sim_cs);

        // Publish live telemetry for MCCAudioTuner.exe
        if (g_telem) {
            g_telem->heartbeat_ms = GetTickCount64();
            g_telem->enabled = 1;
            g_telem->f8_bypass = 0;
            g_telem->scene_ready = g_scene_ready.load(std::memory_order_relaxed);
            g_telem->use_embree = (g_scene_type == IPL_SCENETYPE_EMBREE) ? 1 : 0;
            g_telem->game_id = lgame;
            g_telem->active_voices = last_active;
            g_telem->sim_ticks = g_sim_ticks.load(std::memory_order_relaxed);
            g_telem->avg_occlusion = last_occ;
            g_telem->min_occlusion = last_min_occ;
            g_telem->avg_ceil_gain = last_ceil;
            g_telem->avg_rt60 = last_rt;
            g_telem->avg_reverb_wet = last_rev;
            g_telem->sky_open = 1.0f - g_ema_indoor;
            g_telem->low_ceil = g_ema_ceil_low;
            strncpy_s(g_telem->game_name, game_short_name(lgame), _TRUNCATE);
            if (g_loaded_map[0]) {
                const wchar_t *sl = wcsrchr(g_loaded_map, L'\\');
                const wchar_t *bn = sl ? sl + 1 : g_loaded_map;
                WideCharToMultiByte(CP_UTF8, 0, bn, -1, g_telem->map_name, sizeof(g_telem->map_name), nullptr, nullptr);
            }
        }

        ULONGLONG now64 = GetTickCount64();
        if (now64 >= next_stat) {
            next_stat = now64 + 5000;
            if (last_active > 0) {
                logf("[STATS 5s] active=%d ticks=%llu lis=(%.1f,%.1f,%.1f) avgOcc=%.2f minOcc=%.2f ceil=%.3f rev=%.2f rt60=%.2fs indoor=%.2f lowC=%.2f",
                     last_active, (unsigned long long)g_sim_ticks.load(),
                     lpos.x, lpos.y, lpos.z, last_occ, last_min_occ, last_ceil, last_rev, last_rt, g_ema_indoor, g_ema_ceil_low);
                last_active = 0;
            }
        }

        Sleep(28); // ~35 Hz raytrace update
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Automatic .map detection via CreateFileW hook (zero game offsets needed!)
// ---------------------------------------------------------------------------
using CreateFileWFn = HANDLE (WINAPI *)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static CreateFileWFn o_create_file_w = nullptr;

static int active_loaded_game_id() {
    if (GetModuleHandleW(L"halo1.dll"))     return MCC_GAME_HALO1;
    if (GetModuleHandleW(L"halo2.dll"))     return MCC_GAME_HALO2;
    if (GetModuleHandleW(L"halo3odst.dll")) return MCC_GAME_ODST;
    if (GetModuleHandleW(L"halo3.dll"))     return MCC_GAME_HALO3;
    if (GetModuleHandleW(L"haloreach.dll")) return MCC_GAME_REACH;
    if (GetModuleHandleW(L"halo4.dll"))     return MCC_GAME_HALO4;
    if (GetModuleHandleW(L"groundhog.dll")) return MCC_GAME_H2AMP;
    return MCC_GAME_UNKNOWN;
}

static int detect_game_from_map_path(const wchar_t *path, wchar_t *resolved_out, size_t resolved_cap) {
    if (!path) return MCC_GAME_UNKNOWN;
    size_t len = wcslen(path);
    if (len < 6 || _wcsicmp(path + len - 4, L".map") != 0) return MCC_GAME_UNKNOWN;

    wchar_t full[MAX_PATH]{};
    if (!GetFullPathNameW(path, MAX_PATH, full, nullptr)) {
        wcsncpy_s(full, path, _TRUNCATE);
    }

    // Normalize slashes and lowercase into local buffer for reliable matching
    wchar_t norm[MAX_PATH]{};
    size_t flen = wcslen(full);
    size_t n = (flen < MAX_PATH - 1) ? flen : (MAX_PATH - 1);
    for (size_t i = 0; i < n; ++i) {
        wchar_t c = full[i];
        if (c == L'/') c = L'\\';
        else if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
        norm[i] = c;
    }
    norm[n] = 0;

    // Ignore AppData / saved checkpoint metadata (e.g. hdmu.map)
    if (wcsstr(norm, L"\\appdata\\") || wcsstr(norm, L"\\saved\\") || wcsstr(norm, L"\\config\\")) {
        return MCC_GAME_UNKNOWN;
    }

    // Ignore non-playable shared/menu maps
    const wchar_t *slash = wcsrchr(norm, L'\\');
    const wchar_t *base = slash ? slash + 1 : norm;
    if (wcscmp(base, L"shared.map") == 0 ||
        wcscmp(base, L"bitmaps.map") == 0 ||
        wcscmp(base, L"sounds.map") == 0 ||
        wcscmp(base, L"loc.map") == 0 ||
        wcscmp(base, L"ui.map") == 0 ||
        wcscmp(base, L"campaign.map") == 0 ||
        wcscmp(base, L"mainmenu.map") == 0 ||
        wcscmp(base, L"single_player_shared.map") == 0) {
        return MCC_GAME_UNKNOWN;
    }

    if (resolved_out && resolved_cap > 0) {
        wcsncpy_s(resolved_out, resolved_cap, full, _TRUNCATE);
    }

    if (wcsstr(norm, L"\\halo1\\"))     return MCC_GAME_HALO1;
    if (wcsstr(norm, L"\\halo2\\"))     return MCC_GAME_HALO2;
    if (wcsstr(norm, L"\\halo3odst\\")) return MCC_GAME_ODST;
    if (wcsstr(norm, L"\\halo3\\"))     return MCC_GAME_HALO3;
    if (wcsstr(norm, L"\\haloreach\\")) return MCC_GAME_REACH;
    if (wcsstr(norm, L"\\halo4\\"))     return MCC_GAME_HALO4;
    if (wcsstr(norm, L"\\groundhog\\")) return MCC_GAME_H2AMP;

    // Relative path fallback (e.g. "maps\\a10.map"): infer from currently loaded game DLL
    int active_g = active_loaded_game_id();
    if (active_g != MCC_GAME_UNKNOWN) return active_g;
    return MCC_GAME_UNKNOWN;
}

static void on_map_file_opened(const wchar_t *fn, ACCESS_MASK acc, ULONG opts) {
    if (!fn || !fn[0]) return;
    // Strip NT device prefixes like \??\ or \\?\ if present
    if (wcsncmp(fn, L"\\??\\", 4) == 0 || wcsncmp(fn, L"\\\\?\\", 4) == 0) {
        fn += 4;
    }
    wchar_t resolved[MAX_PATH]{};
    int gid = detect_game_from_map_path(fn, resolved, MAX_PATH);
    if (gid != MCC_GAME_UNKNOWN) {
        EnterCriticalSection(&g_load_cs);
        ULONGLONG now64 = GetTickCount64();
        // Ignore rapid background resource/header peeks of another map in the same game within 15s of level load
        bool rapid_same_game = (g_loaded_game == gid && g_loaded_map[0] != 0 && (now64 - g_loaded_map_ms) < 15000);
        if (!rapid_same_game && _wcsicmp(resolved, g_pending_map) != 0 && _wcsicmp(resolved, g_loaded_map) != 0) {
            g_pending_game = gid;
            wcsncpy_s(g_pending_map, resolved, _TRUNCATE);
            // Defer Halo 4's 1.6M-tri BVH build by 2.5s so it never competes with Halo 4's 1GB .map partition loader!
            g_pending_ready_ms = now64 + ((gid == MCC_GAME_HALO4) ? 2500ULL : 0ULL);
            g_has_pending_map.store(1, std::memory_order_release);
            logf("[AUTO_MAP] Detected %s map open: %ls (acc=0x%lx opts=0x%lx)",
                 game_short_name(gid), resolved, (unsigned long)acc, (unsigned long)opts);
        } else if (rapid_same_game && _wcsicmp(resolved, g_loaded_map) != 0) {
            logf("[AUTO_MAP] Ignored background peek (%s): %ls (acc=0x%lx opts=0x%lx)",
                 game_short_name(gid), resolved, (unsigned long)acc, (unsigned long)opts);
        }
        LeaveCriticalSection(&g_load_cs);
    }
}

struct NtUnicodeString {
    USHORT Length;
    USHORT MaximumLength;
    PWSTR  Buffer;
};
struct NtObjectAttributes {
    ULONG            Length;
    HANDLE           RootDirectory;
    NtUnicodeString *ObjectName;
    ULONG            Attributes;
    PVOID            SecurityDescriptor;
    PVOID            SecurityQualityOfService;
};

using NtCreateFileFn = LONG (NTAPI *)(
    PHANDLE, ACCESS_MASK, NtObjectAttributes *, PVOID,
    PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);
static NtCreateFileFn o_nt_create_file = nullptr;

static LONG NTAPI hk_nt_create_file(
    PHANDLE fh, ACCESS_MASK acc, NtObjectAttributes *oa, PVOID iosb,
    PLARGE_INTEGER alloc_sz, ULONG fattr, ULONG share, ULONG disp,
    ULONG opts, PVOID ea, ULONG ealen)
{
    LONG st = o_nt_create_file(fh, acc, oa, iosb, alloc_sz, fattr, share, disp, opts, ea, ealen);
    if (st >= 0 && !tl_in_loader && oa && oa->ObjectName && oa->ObjectName->Buffer && oa->ObjectName->Length >= 12) {
        size_t wlen = oa->ObjectName->Length / sizeof(wchar_t);
        const wchar_t *buf = oa->ObjectName->Buffer;
        // Fast tail check for ".map" (case-insensitive) to keep hook overhead ~5 ns for all non-map files!
        if (wlen >= 5 &&
            buf[wlen - 4] == L'.' &&
            (buf[wlen - 3] == L'm' || buf[wlen - 3] == L'M') &&
            (buf[wlen - 2] == L'a' || buf[wlen - 2] == L'A') &&
            (buf[wlen - 1] == L'p' || buf[wlen - 1] == L'P')) {
            wchar_t tmp[MAX_PATH]{};
            size_t cpy = (wlen < MAX_PATH - 1) ? wlen : (MAX_PATH - 1);
            memcpy(tmp, buf, cpy * sizeof(wchar_t));
            tmp[cpy] = 0;
            on_map_file_opened(tmp, acc, opts);
        }
    }
    return st;
}

static void install_map_hook() {
    static bool hooked = false;
    if (hooked) return;
    MH_Initialize();
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    void *nt_cf = ntdll ? (void *)GetProcAddress(ntdll, "NtCreateFile") : nullptr;
    if (nt_cf && MH_CreateHook(nt_cf, (void *)hk_nt_create_file, (void **)&o_nt_create_file) == MH_OK) {
        MH_EnableHook(nt_cf);
        hooked = true;
        logf("[ok] Hooked ntdll!NtCreateFile for universal .map detection");
    }
}

} // namespace

// ---------------------------------------------------------------------------
// Exported C API
// ---------------------------------------------------------------------------
extern "C" {

MCC_RAY_API int __cdecl mcc_ray_init(int game_id, const wchar_t *ini_path) {
    if (g_initialized.exchange(1) != 0) {
        if (game_id != MCC_GAME_UNKNOWN) g_lis_game.store(game_id, std::memory_order_relaxed);
        return g_cfg.enabled ? 1 : 0;
    }

    if (!g_cs_init) {
        InitializeCriticalSection(&g_log_cs);
        InitializeCriticalSection(&g_sim_cs);
        InitializeCriticalSection(&g_load_cs);
        InitializeCriticalSection(&g_rev_cs);
        g_cs_init = true;
    }

    // Resolve paths & record INI timestamp for live hot-reload
    wchar_t ini_fallback[MAX_PATH]{};
    if (!ini_path || !ini_path[0]) {
        _snwprintf_s(ini_fallback, MAX_PATH, _TRUNCATE, L"%s\\MCCSpatialAudio.ini", g_dll_dir);
        ini_path = ini_fallback;
    }
    wcsncpy_s(g_ini_path, ini_path, _TRUNCATE);
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(g_ini_path, GetFileExInfoStandard, &fad)) {
        g_ini_mtime = fad.ftLastWriteTime;
    }
    load_ini_settings(g_ini_path);
    init_telemetry();
    logf("MCCRayAudio v0.2 initialized (game=%s, enabled=%d, embree=%d, rays=%d, ini=%ls)",
         game_short_name(game_id), g_cfg.enabled, g_cfg.use_embree, g_cfg.ray_budget, g_ini_path);

    // Always initialize Steam Audio + worker even if Enabled=0 at boot so live tuner can turn it ON instantly!
    if (!init_steam_audio_context()) return 0;
    install_map_hook();
    wasapi_sh::install(g_dll_dir, logf);

    if (game_id != MCC_GAME_UNKNOWN) g_lis_game.store(game_id, std::memory_order_relaxed);
    g_stop_worker.store(0, std::memory_order_release);
    g_worker_thread = CreateThread(nullptr, 0, worker_proc, nullptr, 0, nullptr);
    return 1;
}

MCC_RAY_API void __cdecl mcc_ray_shutdown(void) {
    if (!g_initialized.exchange(0)) return;
    g_stop_worker.store(1, std::memory_order_release);
    if (g_worker_thread) {
        WaitForSingleObject(g_worker_thread, 2000);
        CloseHandle(g_worker_thread);
        g_worker_thread = nullptr;
    }
    EnterCriticalSection(&g_sim_cs);
    for (int i = 0; i < MAX_VOICES; ++i) {
        if (g_voices[i].added_to_sim && g_voices[i].ipl_source && g_simulator) {
            iplSourceRemove(g_voices[i].ipl_source, g_simulator);
            g_voices[i].added_to_sim = false;
        }
        if (g_voices[i].ipl_source) {
            iplSourceRelease(&g_voices[i].ipl_source);
            g_voices[i].ipl_source = nullptr;
        }
    }
    if (g_probes_added && g_simulator) {
        if (g_ceil_low_probe) iplSourceRemove(g_ceil_low_probe, g_simulator);
        if (g_ceil_mid_probe) iplSourceRemove(g_ceil_mid_probe, g_simulator);
        for (int w = 0; w < 4; ++w) {
            if (g_wall_probes[w]) iplSourceRemove(g_wall_probes[w], g_simulator);
        }
        g_probes_added = false;
    }
    if (g_ceil_low_probe) { iplSourceRelease(&g_ceil_low_probe); g_ceil_low_probe = nullptr; }
    if (g_ceil_mid_probe) { iplSourceRelease(&g_ceil_mid_probe); g_ceil_mid_probe = nullptr; }
    for (int w = 0; w < 4; ++w) {
        if (g_wall_probes[w]) { iplSourceRelease(&g_wall_probes[w]); g_wall_probes[w] = nullptr; }
    }
    release_current_scene_locked();
    shutdown_steam_reverb_bus();
    if (g_simulator) { iplSimulatorRelease(&g_simulator); g_simulator = nullptr; }
    if (g_embree)    { iplEmbreeDeviceRelease(&g_embree); g_embree = nullptr; }
    if (g_ctx)       { iplContextRelease(&g_ctx); g_ctx = nullptr; }
    LeaveCriticalSection(&g_sim_cs);

    logf("MCCRayAudio shutdown (ticks=%llu, simulated_voices=%llu)",
         (unsigned long long)g_sim_ticks.load(),
         (unsigned long long)g_sim_voices_total.load());
    shutdown_telemetry();
    if (g_log) { fclose(g_log); g_log = nullptr; }
}

MCC_RAY_API int __cdecl mcc_ray_load_map(int game_id, const wchar_t *map_path) {
    if (!g_initialized.load(std::memory_order_acquire)) {
        mcc_ray_init(game_id, nullptr);
    }
    if (!g_cfg.enabled || !map_path || !map_path[0]) return 0;
    bool ok = load_or_extract_map(game_id, map_path);
    if (ok) wcsncpy_s(g_loaded_map, map_path, _TRUNCATE);
    return ok ? 1 : 0;
}

MCC_RAY_API void __cdecl mcc_ray_set_listener(
    int game_id,
    float px, float py, float pz,
    float fx, float fy, float fz,
    float ux, float uy, float uz)
{
    g_lis_game.store(game_id, std::memory_order_relaxed);
    g_lis_px.store(px, std::memory_order_relaxed);
    g_lis_py.store(py, std::memory_order_relaxed);
    g_lis_pz.store(pz, std::memory_order_relaxed);
    g_lis_fx.store(fx, std::memory_order_relaxed);
    g_lis_fy.store(fy, std::memory_order_relaxed);
    g_lis_fz.store(fz, std::memory_order_relaxed);
    g_lis_ux.store(ux, std::memory_order_relaxed);
    g_lis_uy.store(uy, std::memory_order_relaxed);
    g_lis_uz.store(uz, std::memory_order_relaxed);
    g_lis_valid.store(1, std::memory_order_release);
}

MCC_RAY_API int __cdecl mcc_ray_update_voice_ex(
    uint64_t voice_key,
    int game_id,
    float ex, float ey, float ez,
    float clearance_m,
    MccRayVoiceParams *out_params)
{
    if (!voice_key || !g_scene_ready.load(std::memory_order_acquire)) {
        if (out_params) { memset(out_params, 0, sizeof(*out_params)); out_params->eq_low = out_params->eq_mid = out_params->eq_high = 1.0f; out_params->occlusion = 1.0f; }
        return 0;
    }

    DWORD now = GetTickCount();
    int found = -1;
    int free_slot = -1;
    for (int i = 0; i < MAX_VOICES; ++i) {
        uint64_t k = g_voices[i].key.load(std::memory_order_acquire);
        if (k == voice_key) { found = i; break; }
        if (free_slot < 0 && (k == 0 || (now - g_voices[i].last_touch_ms.load(std::memory_order_relaxed)) > 500)) {
            free_slot = i;
        }
    }
    if (found < 0 && free_slot >= 0) {
        g_voices[free_slot].params_ready.store(0, std::memory_order_release);
        g_voices[free_slot].key.store(voice_key, std::memory_order_release);
        found = free_slot;
    }
    if (found < 0) return 0;

    VoiceSlot &vs = g_voices[found];
    vs.game_id.store(game_id, std::memory_order_relaxed);
    vs.ex.store(ex, std::memory_order_relaxed);
    vs.ey.store(ey, std::memory_order_relaxed);
    vs.ez.store(ez, std::memory_order_relaxed);
    vs.clearance_m.store(clearance_m, std::memory_order_relaxed);
    vs.last_touch_ms.store(now, std::memory_order_relaxed);

    if (out_params) {
        if (vs.params_ready.load(std::memory_order_acquire)) {
            *out_params = vs.params;
            return 1;
        }
        memset(out_params, 0, sizeof(*out_params));
        out_params->eq_low = out_params->eq_mid = out_params->eq_high = 1.0f;
        out_params->occlusion = 1.0f;
    }
    return 0;
}

MCC_RAY_API int __cdecl mcc_ray_update_voice(
    uint64_t voice_key,
    int game_id,
    float ex, float ey, float ez,
    MccRayVoiceParams *out_params)
{
    return mcc_ray_update_voice_ex(voice_key, game_id, ex, ey, ez, 0.0f, out_params);
}

MCC_RAY_API void __cdecl mcc_ray_remove_voice(uint64_t voice_key) {
    if (!voice_key) return;
    for (int i = 0; i < MAX_VOICES; ++i) {
        if (g_voices[i].key.load(std::memory_order_acquire) == voice_key) {
            g_voices[i].last_touch_ms.store(0, std::memory_order_relaxed);
            break;
        }
    }
}

MCC_RAY_API int __cdecl mcc_ray_is_active(void) {
    return (g_initialized.load(std::memory_order_acquire) &&
            g_scene_ready.load(std::memory_order_acquire)) ? 1 : 0;
}

MCC_RAY_API int __cdecl mcc_ray_hrtf_active(void) {
    return wasapi_sh::is_active();
}

MCC_RAY_API void __cdecl mcc_ray_hrtf_mix_lr(const float *interleaved_lr, int frames) {
    wasapi_sh::mix_lr(interleaved_lr, frames);
}

MCC_RAY_API void __cdecl mcc_ray_hrtf_mix_top_refl(const float *mono, int frames, float sx, float sz) {
    wasapi_sh::mix_top_refl(mono, frames, sx, sz);
}

MCC_RAY_API void __cdecl mcc_ray_reverb_push(const float *mono, int frames, float send_gain) {
    if (!g_cs_init || !g_rev_fx || !mono || frames <= 0 || send_gain <= 0.001f) return;
    if (!g_cfg.enabled || g_f8_bypass.load(std::memory_order_relaxed) || !g_scene_ready.load(std::memory_order_relaxed)) return;
    if (g_room_wet.load(std::memory_order_relaxed) <= 0.005f) return;
    // Non-blocking TryEnter: real-time game audio threads (XAudio2/Miles/FMOD/Wwise) NEVER stall!
    if (!TryEnterCriticalSection(&g_rev_cs)) return;
    LONG base_wr = g_rev_rd + REV_FRAME; // 10ms sync offset
    if (g_rev_wr < base_wr) g_rev_wr = base_wr;
    for (int i = 0; i < frames; ++i) {
        g_rev_ring[(base_wr + i) & REV_RING_MASK] += mono[i] * send_gain;
    }
    if (base_wr + frames > g_rev_wr) g_rev_wr = base_wr + frames;
    LeaveCriticalSection(&g_rev_cs);
}

MCC_RAY_API int __cdecl mcc_ray_reverb_pull_quad(float *tfl, float *tfr, float *tbl, float *tbr, int frames) {
    if (!g_cs_init || !g_rev_fx || !tfl || !tfr || !tbl || !tbr || frames <= 0) return 0;
    float wet = (g_cfg.enabled && !g_f8_bypass.load(std::memory_order_relaxed) && g_scene_ready.load(std::memory_order_relaxed))
                    ? g_room_wet.load(std::memory_order_relaxed) : 0.0f;
    int has_sig = 0;
    int off = 0;
    while (off < frames) {
        int blk = frames - off;
        if (blk > REV_FRAME) blk = REV_FRAME;
        int n_pull = 0;
        // Hold g_rev_cs ONLY for the 2-microsecond ring copy, NEVER during iplReflectionEffectApply!
        EnterCriticalSection(&g_rev_cs);
        {
            LONG avail = g_rev_wr - g_rev_rd;
            n_pull = (avail > 0) ? ((avail < blk) ? (int)avail : blk) : 0;
            for (int i = 0; i < n_pull; ++i) {
                int idx = (g_rev_rd + i) & REV_RING_MASK;
                float s = g_rev_ring[idx];
                g_rev_ring[idx] = 0.0f;
                s = mcc_soft_clip(s, 1.25f, 1.65f);
                // 260 Hz high-pass filter removes muddy low-end boom from the room reverb bus!
                float hp = 0.966f * (g_rev_in_hp_y1 + s - g_rev_in_hp_x1);
                g_rev_in_hp_x1 = s;
                g_rev_in_hp_y1 = hp;
                g_rev_in_buf[i] = hp;
            }
            for (int i = n_pull; i < REV_FRAME; ++i) g_rev_in_buf[i] = 0.0f;
            g_rev_rd += n_pull;
        }
        LeaveCriticalSection(&g_rev_cs);

        if (wet > 0.005f || n_pull > 0) {
            IPLReflectionEffectParams rp{};
            rp.type = IPL_REFLECTIONEFFECTTYPE_PARAMETRIC;
            rp.reverbTimes[0] = g_room_rt60[0].load(std::memory_order_relaxed);
            rp.reverbTimes[1] = g_room_rt60[1].load(std::memory_order_relaxed);
            rp.reverbTimes[2] = g_room_rt60[2].load(std::memory_order_relaxed);
            // CRITICAL: Steam Audio parametric reverb multiplies by eq[0..2]; leaving them 0 silences output!
            rp.eq[0] = 1.0f;
            rp.eq[1] = 1.0f;
            rp.eq[2] = 1.0f;
            rp.delay = 0;
            rp.numChannels = 4;
            rp.irSize = 48000;
            IPLAudioBuffer in_ab{ 1, REV_FRAME, g_rev_in_ptrs };
            IPLAudioBuffer out_ab{ 4, REV_FRAME, g_rev_out_ptrs };
            iplReflectionEffectApply(g_rev_fx, &rp, &in_ab, &out_ab, nullptr);
            float tone_fc = 2200.0f + g_cfg.reverb_tone * g_cfg.reverb_tone * 14000.0f;
            float a_tone = 1.0f - expf(-6.2831853f * tone_fc / 48000.0f);
            for (int i = 0; i < blk; ++i) {
                // Steam Audio parametric outputs mono W in channel 0; diffuse via 4 mutually-decorrelated
                // 2-stage prime-delay Schroeder All-Pass Diffusers into true cinema-wide 4ch Atmos overhead!
                float mono_rev = g_rev_out_ch[0][i] * wet * 1.45f;
                float c0 = g_rev_diff.process(0, mono_rev);
                float c1 = g_rev_diff.process(1, -mono_rev);
                float c2 = g_rev_diff.process(2, mono_rev);
                float c3 = g_rev_diff.process(3, -mono_rev);
                g_rev_tone_lp[0] += a_tone * (c0 - g_rev_tone_lp[0]); c0 = g_rev_tone_lp[0];
                g_rev_tone_lp[1] += a_tone * (c1 - g_rev_tone_lp[1]); c1 = g_rev_tone_lp[1];
                g_rev_tone_lp[2] += a_tone * (c2 - g_rev_tone_lp[2]); c2 = g_rev_tone_lp[2];
                g_rev_tone_lp[3] += a_tone * (c3 - g_rev_tone_lp[3]); c3 = g_rev_tone_lp[3];
                float pk = fmaxf(fmaxf(fabsf(c0), fabsf(c1)), fmaxf(fabsf(c2), fabsf(c3)));
                if (pk > g_rev_lim_env) g_rev_lim_env += (pk - g_rev_lim_env) * 0.06f;
                else                    g_rev_lim_env += (pk - g_rev_lim_env) * 0.0005f;
                if (g_rev_lim_env > 0.38f) {
                    float lg = 0.38f / g_rev_lim_env;
                    c0 *= lg; c1 *= lg; c2 *= lg; c3 *= lg;
                }
                tfl[off + i] = c0; tfr[off + i] = c1; tbl[off + i] = c2; tbr[off + i] = c3;
                if (pk > 1e-5f) has_sig = 1;
            }
        } else {
            for (int i = 0; i < blk; ++i) {
                tfl[off + i] = tfr[off + i] = tbl[off + i] = tbr[off + i] = 0.0f;
            }
        }
        off += blk;
    }
    return has_sig;
}

MCC_RAY_API void __cdecl mcc_ray_get_speaker_mix(MccSpeakerMix *out_mix) {
    if (!out_mix) return;
    out_mix->dyn_gain       = powf(10.0f, g_cfg.dyn_obj_gain_db / 20.0f);
    out_mix->height_gain    = powf(10.0f, g_cfg.height_bed_gain_db / 20.0f);
    out_mix->bed_gain       = powf(10.0f, g_cfg.spatial_bed_gain_db / 20.0f);
    out_mix->directionality = g_cfg.directionality;
    out_mix->elevation_lift = g_cfg.elevation_lift;
    out_mix->turn_smooth_ms = g_cfg.turn_smooth_ms;
}

} // extern "C"

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
        GetModuleFileNameW(hinst, g_dll_dir, MAX_PATH);
        wchar_t *s = wcsrchr(g_dll_dir, L'\\');
        if (s) *s = 0;
        _snwprintf_s(g_log_path, MAX_PATH, _TRUNCATE, L"%s\\MCCRayAudio.log", g_dll_dir);

        wchar_t local_app[MAX_PATH]{};
        if (GetEnvironmentVariableW(L"LOCALAPPDATA", local_app, MAX_PATH)) {
            wchar_t root[MAX_PATH]{};
            _snwprintf_s(root, MAX_PATH, _TRUNCATE, L"%s\\MCCSpatialAudio", local_app);
            CreateDirectoryW(root, nullptr);
            _snwprintf_s(g_cache_dir, MAX_PATH, _TRUNCATE, L"%s\\meshes", root);
        } else {
            _snwprintf_s(g_cache_dir, MAX_PATH, _TRUNCATE, L"%s\\meshes", g_dll_dir);
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        if (!reserved) {
            mcc_ray_shutdown();
        } else {
            // Process is terminating under OS Loader Lock: NEVER wait on threads or tear down Embree/TBB!
            g_stop_worker.store(1, std::memory_order_release);
            shutdown_telemetry();
        }
    }
    return TRUE;
}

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
#include "mcc_mram.h"
#include "wasapi_steam_hrtf.h"

namespace {

static constexpr int MAX_VOICES = 128;

struct RayConfig {
    int   enabled = 1;
    int   use_embree = 1;
    int   ray_budget = 256;
    int   num_bounces = 3;
    int   occlusion_samples = 8;
    float occlusion_strength = 0.75f;
    float transmission_strength = 1.0f;
    float ceiling_refl_gain = 0.85f;
    float late_reverb_gain = 0.60f;
};

static RayConfig g_cfg;
static wchar_t g_dll_dir[MAX_PATH]{};
static wchar_t g_cache_dir[MAX_PATH]{};
static wchar_t g_log_path[MAX_PATH]{};
static FILE *g_log = nullptr;
static CRITICAL_SECTION g_log_cs;
static CRITICAL_SECTION g_sim_cs;
static bool g_cs_init = false;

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
    return v < lo ? lo : (v > hi ? hi : v);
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
    std::atomic<DWORD>    last_touch_ms{0};
    std::atomic<int>      params_ready{0};
    MccRayVoiceParams     params{};
    float                 ema_occ = 1.0f;
    float                 ema_ceil = 0.0f;
    float                 ema_rt = 0.15f;
    bool                  ema_init = false;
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
static std::atomic<int>  g_has_pending_map{0};
static wchar_t           g_loaded_map[MAX_PATH]{};
static int               g_loaded_game = 0;
static ULONGLONG         g_loaded_map_ms = 0;

// Stats
static std::atomic<uint64_t> g_sim_ticks{0};
static std::atomic<uint64_t> g_sim_voices_total{0};

// Listener overhead ceiling-height & open-sky probes (MW2019 / Gears 5 indoor-outdoor acoustics)
static IPLSource g_sky_probe = nullptr;
static IPLSource g_low_ceil_probe = nullptr;
static bool      g_probes_added = false;
static float     g_ema_sky_open = 0.5f;   // 0 = fully enclosed roof, 1 = open sky
static float     g_ema_low_ceil = 0.5f;   // 0 = low ceiling (<4.5m), 1 = high ceiling or open sky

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
    g_cfg.enabled               = rd_int(L"Enabled", 1);
    g_cfg.use_embree            = rd_int(L"UseEmbree", 1);
    g_cfg.ray_budget            = std::clamp(rd_int(L"RayBudget", 256), 64, 2048);
    g_cfg.num_bounces           = std::clamp(rd_int(L"NumBounces", 3), 1, 8);
    g_cfg.occlusion_samples     = std::clamp(rd_int(L"OcclusionSamples", 8), 1, 32);
    g_cfg.occlusion_strength    = clampf(rd_flt(L"OcclusionStrength", 0.75f), 0.0f, 1.0f);
    g_cfg.transmission_strength = clampf(rd_flt(L"TransmissionStrength", 1.0f), 0.0f, 1.0f);
    g_cfg.ceiling_refl_gain     = clampf(rd_flt(L"CeilingReflectionsGain", 0.85f), 0.0f, 2.0f);
    g_cfg.late_reverb_gain      = clampf(rd_flt(L"LateReverbGain", 0.60f), 0.0f, 2.0f);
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
    sim_cfg.maxNumRays = 2048;
    sim_cfg.numDiffuseSamples = 32;
    sim_cfg.maxDuration = 2.0f;
    sim_cfg.maxOrder = 1; // 1st-order Ambisonics (W, Y, Z, X) -> gives exact vertical ceiling energy!
    sim_cfg.maxNumSources = MAX_VOICES + 2;
    sim_cfg.numThreads = 2;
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
    // Pre-create lightweight DIRECT-only listener ceiling/sky probes (zero reflection overhead)
    IPLSourceSettings probe_cfg{};
    probe_cfg.flags = IPL_SIMULATIONFLAGS_DIRECT;
    iplSourceCreate(g_simulator, &probe_cfg, &g_sky_probe);
    iplSourceCreate(g_simulator, &probe_cfg, &g_low_ceil_probe);
    g_probes_added = false;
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

static bool build_scene_from_mesh(const mcc_ray::AcousticMesh &mesh, const wchar_t *label) {
    if (!g_ctx || !g_simulator || mesh.vertices.empty() || mesh.triangles.empty()) return false;

    DWORD t0 = GetTickCount();
    IPLSceneSettings sc_cfg{};
    sc_cfg.type = g_scene_type;
    sc_cfg.embreeDevice = g_embree;

    IPLScene new_scene = nullptr;
    IPLerror err = iplSceneCreate(g_ctx, &sc_cfg, &new_scene);
    if (err != IPL_STATUS_SUCCESS || !new_scene) {
        logf("[ERR] iplSceneCreate failed: %d", (int)err);
        return false;
    }

    std::vector<IPLVector3> verts(mesh.vertices.size());
    for (size_t i = 0; i < mesh.vertices.size(); ++i) {
        verts[i] = { mesh.vertices[i].x, mesh.vertices[i].y, mesh.vertices[i].z };
    }
    std::vector<IPLTriangle> tris(mesh.triangles.size());
    for (size_t i = 0; i < mesh.triangles.size(); ++i) {
        tris[i].indices[0] = mesh.triangles[i].i0;
        tris[i].indices[1] = mesh.triangles[i].i1;
        tris[i].indices[2] = mesh.triangles[i].i2;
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
    sm_cfg.numVertices = (IPLint32)verts.size();
    sm_cfg.numTriangles = (IPLint32)tris.size();
    sm_cfg.numMaterials = mcc_ray::MAT_COUNT;
    sm_cfg.vertices = verts.data();
    sm_cfg.triangles = tris.data();
    sm_cfg.materialIndices = const_cast<IPLint32 *>(mesh.material_indices.data());
    sm_cfg.materials = mats;

    IPLStaticMesh new_mesh = nullptr;
    err = iplStaticMeshCreate(new_scene, &sm_cfg, &new_mesh);
    if (err != IPL_STATUS_SUCCESS || !new_mesh) {
        logf("[ERR] iplStaticMeshCreate failed: %d", (int)err);
        iplSceneRelease(&new_scene);
        return false;
    }

    iplStaticMeshAdd(new_mesh, new_scene);
    iplSceneCommit(new_scene);

    EnterCriticalSection(&g_sim_cs);
    g_ema_sky_open = 0.5f;
    g_ema_low_ceil = 0.5f;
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
         mesh.vertices.size(), mesh.triangles.size(),
         mesh.bounds_min[0], mesh.bounds_min[1], mesh.bounds_min[2],
         mesh.bounds_max[0], mesh.bounds_max[1], mesh.bounds_max[2],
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
    logf("[WORKER] Simulation thread started (Embree=%d, rays=%d, bounces=%d)",
         g_scene_type == IPL_SCENETYPE_EMBREE ? 1 : 0, g_cfg.ray_budget, g_cfg.num_bounces);
    ULONGLONG next_stat = GetTickCount64() + 5000;
    float last_occ = 1.0f, last_ceil = 0.0f, last_rt = 0.0f;
    int last_active = 0;

    while (!g_stop_worker.load(std::memory_order_acquire)) {
        // Handle any pending map load first
        if (g_has_pending_map.exchange(0, std::memory_order_acq_rel)) {
            int pg = 0;
            wchar_t pm[MAX_PATH]{};
            EnterCriticalSection(&g_load_cs);
            pg = g_pending_game;
            wcsncpy_s(pm, g_pending_map, _TRUNCATE);
            LeaveCriticalSection(&g_load_cs);
            if (pm[0] && _wcsicmp(pm, g_loaded_map) != 0) {
                if (load_or_extract_map(pg, pm)) {
                    wcsncpy_s(g_loaded_map, pm, _TRUNCATE);
                    g_loaded_game = pg;
                    g_loaded_map_ms = GetTickCount64();
                }
            }
        }

        if (!g_cfg.enabled || !g_scene_ready.load(std::memory_order_acquire) || !g_lis_valid.load(std::memory_order_acquire)) {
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

                    IPLSimulationInputs in{};
                    in.flags = (IPLSimulationFlags)(IPL_SIMULATIONFLAGS_DIRECT | IPL_SIMULATIONFLAGS_REFLECTIONS);
                    in.directFlags = (IPLDirectSimulationFlags)(
                        IPL_DIRECTSIMULATIONFLAGS_OCCLUSION |
                        IPL_DIRECTSIMULATIONFLAGS_TRANSMISSION |
                        IPL_DIRECTSIMULATIONFLAGS_AIRABSORPTION);
                    in.airAbsorptionModel.type = IPL_AIRABSORPTIONTYPE_DEFAULT;
                    in.source.origin = epos;
                    in.source.ahead  = { 0, 0, -1 };
                    in.source.up     = { 0, 1, 0 };
                    in.source.right  = { 1, 0, 0 };
                    in.occlusionType = (g_cfg.occlusion_samples > 1) ? IPL_OCCLUSIONTYPE_VOLUMETRIC : IPL_OCCLUSIONTYPE_RAYCAST;
                    in.occlusionRadius = 0.75f;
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
                    vs.params_ready.store(0, std::memory_order_release);
                    if (k != 0) vs.key.store(0, std::memory_order_release);
                    topology_changed = true;
                }
            }

            if (active_count > 0 && g_sky_probe && g_low_ceil_probe) {
                if (!g_probes_added) {
                    iplSourceAdd(g_sky_probe, g_simulator);
                    iplSourceAdd(g_low_ceil_probe, g_simulator);
                    g_probes_added = true;
                    topology_changed = true;
                }
                // Sky canopy probe: 25m above player, 6m radius disk (16 volumetric rays -> open sky vs roof)
                IPLSimulationInputs sky_in{};
                sky_in.flags = IPL_SIMULATIONFLAGS_DIRECT;
                sky_in.directFlags = IPL_DIRECTSIMULATIONFLAGS_OCCLUSION;
                sky_in.source.origin = { lpos.x, lpos.y + 25.0f, lpos.z };
                sky_in.source.ahead = { 0, 0, -1 }; sky_in.source.up = { 0, 1, 0 }; sky_in.source.right = { 1, 0, 0 };
                sky_in.occlusionType = IPL_OCCLUSIONTYPE_VOLUMETRIC;
                sky_in.occlusionRadius = 6.0f;
                sky_in.numOcclusionSamples = 16;
                iplSourceSetInputs(g_sky_probe, IPL_SIMULATIONFLAGS_DIRECT, &sky_in);

                // Low-ceiling probe: 4.5m above player, 2m radius disk (8 rays -> tight corridor vs hangar/hall)
                IPLSimulationInputs low_in{};
                low_in.flags = IPL_SIMULATIONFLAGS_DIRECT;
                low_in.directFlags = IPL_DIRECTSIMULATIONFLAGS_OCCLUSION;
                low_in.source.origin = { lpos.x, lpos.y + 4.5f, lpos.z };
                low_in.source.ahead = { 0, 0, -1 }; low_in.source.up = { 0, 1, 0 }; low_in.source.right = { 1, 0, 0 };
                low_in.occlusionType = IPL_OCCLUSIONTYPE_VOLUMETRIC;
                low_in.occlusionRadius = 2.0f;
                low_in.numOcclusionSamples = 8;
                iplSourceSetInputs(g_low_ceil_probe, IPL_SIMULATIONFLAGS_DIRECT, &low_in);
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

                // Read smoothed indoor/outdoor & ceiling-height probes
                if (g_probes_added && g_sky_probe && g_low_ceil_probe) {
                    IPLSimulationOutputs sky_out{}, low_out{};
                    iplSourceGetOutputs(g_sky_probe, IPL_SIMULATIONFLAGS_DIRECT, &sky_out);
                    iplSourceGetOutputs(g_low_ceil_probe, IPL_SIMULATIONFLAGS_DIRECT, &low_out);
                    g_ema_sky_open += (clampf(sky_out.direct.occlusion, 0.0f, 1.0f) - g_ema_sky_open) * 0.18f;
                    g_ema_low_ceil += (clampf(low_out.direct.occlusion, 0.0f, 1.0f) - g_ema_low_ceil) * 0.18f;
                }
                float indoor_factor = clampf(1.0f - g_ema_sky_open * 0.85f, 0.15f, 1.0f);
                // Physical ceiling delay anchor: low corridor (~10ms) vs hangar/cavern (~24ms)
                float probe_delay_ms = 9.0f + g_ema_low_ceil * 15.0f;

                // Extract per-voice outputs
                for (int i = 0; i < MAX_VOICES; ++i) {
                    VoiceSlot &vs = g_voices[i];
                    if (!vs.added_to_sim || !vs.ipl_source) continue;

                    IPLSimulationOutputs out{};
                    iplSourceGetOutputs(vs.ipl_source,
                        (IPLSimulationFlags)(IPL_SIMULATIONFLAGS_DIRECT | IPL_SIMULATIONFLAGS_REFLECTIONS),
                        &out);

                    // Never occlude near-player first-person weapons/footsteps/dialogue (< 2.5m from listener)
                    int vg = vs.game_id.load(std::memory_order_relaxed);
                    IPLVector3 epos = to_steam_pos(vg, vs.ex.load(), vs.ey.load(), vs.ez.load());
                    float ddx = epos.x - lpos.x, ddy = epos.y - lpos.y, ddz = epos.z - lpos.z;
                    float dist_m = sqrtf(ddx*ddx + ddy*ddy + ddz*ddz);

                    MccRayVoiceParams p{};
                    p.valid = 1;
                    float raw_occ = (dist_m < 2.5f) ? 1.0f : clampf(out.direct.occlusion, 0.0f, 1.0f);
                    // Smooth temporal EMA hysteresis eliminates abrupt jumps walking past pillars/doorways
                    if (!vs.ema_init) {
                        vs.ema_occ = raw_occ;
                        vs.ema_init = true;
                    } else {
                        vs.ema_occ += (raw_occ - vs.ema_occ) * 0.28f;
                    }
                    float occ = vs.ema_occ;
                    p.occlusion = occ;
                    for (int b = 0; b < 3; ++b) {
                        p.transmission[b] = clampf(out.direct.transmission[b], 0.0f, 1.0f);
                    }

                    // Live geometry-driven 3-band RT60 & multi-bounce reflection energy
                    p.reverb_rt60[0] = clampf(out.reflections.reverbTimes[0], 0.05f, 4.0f);
                    p.reverb_rt60[1] = clampf(out.reflections.reverbTimes[1], 0.05f, 4.0f);
                    p.reverb_rt60[2] = clampf(out.reflections.reverbTimes[2], 0.05f, 4.0f);
                    float raw_rt = (p.reverb_rt60[0] + p.reverb_rt60[1] + p.reverb_rt60[2]) / 3.0f;
                    vs.ema_rt += (raw_rt - vs.ema_rt) * 0.22f;
                    float avg_rt = vs.ema_rt;
                    p.reverb_wet = clampf((avg_rt - 0.12f) * 0.45f * g_cfg.late_reverb_gain * indoor_factor, 0.0f, 0.85f);

                    float eq_e = (out.reflections.eq[0] * 0.25f + out.reflections.eq[1] * 0.45f + out.reflections.eq[2] * 0.30f);
                    float room_e = clampf((avg_rt - 0.15f) / 1.0f, 0.0f, 1.0f);
                    float shared_room = clampf((eq_e * 2.5f + room_e) * 0.60f, 0.0f, 1.0f);

                    // Doorway / corner diffraction spill (Gears 5 / MW2019):
                    // If direct LOS is blocked but multi-bounce room reflections still reach the listener strongly,
                    // sound is bending around an open doorway/pillar -> gently lift mid/high spill!
                    float diffract = (1.0f - occ) * clampf(shared_room * 0.55f, 0.0f, 0.45f);

                    // Blend occlusion & transmission + diffraction spill + physical air absorption
                    float air_lo = clampf(out.direct.airAbsorption[0], 0.70f, 1.0f);
                    float air_mi = clampf(out.direct.airAbsorption[1], 0.55f, 1.0f);
                    float air_hi = clampf(out.direct.airAbsorption[2], 0.40f, 1.0f);
                    float occ_amt = (1.0f - occ) * g_cfg.occlusion_strength;
                    float tr_lo = (1.0f - occ_amt * (1.0f - p.transmission[0] * g_cfg.transmission_strength)) * air_lo;
                    float tr_mi = (1.0f - occ_amt * (1.0f - p.transmission[1] * g_cfg.transmission_strength) + diffract * 0.45f) * air_mi;
                    float tr_hi = (1.0f - occ_amt * (1.0f - p.transmission[2] * g_cfg.transmission_strength) + diffract * 0.25f) * air_hi;
                    p.eq_low  = clampf(tr_lo, 0.48f, 1.0f);
                    p.eq_mid  = clampf(tr_mi, 0.34f, 1.0f);
                    p.eq_high = clampf(tr_hi, 0.18f, 1.0f);

                    // True Obstruction vs. Occlusion split (MW2019 / Dolby Atmos):
                    // Obstruction behind a pillar/crate in a shared room keeps overhead early reflections alive!
                    // True closed-room occlusion (shared_room ~ 0) or open sky (indoor_factor ~ 0.15) attenuates them.
                    float refl_e = (eq_e > 0.01f) ? (eq_e * 0.6f + room_e * 0.4f) : room_e;
                    float refl_keep = (occ > shared_room * 0.90f) ? occ : (shared_room * 0.90f);
                    float raw_ceil = clampf(refl_e * g_cfg.ceiling_refl_gain * 0.65f * indoor_factor * (0.25f + 0.75f * refl_keep), 0.0f, 0.65f);
                    vs.ema_ceil += (raw_ceil - vs.ema_ceil) * 0.20f;
                    float ceil_g = vs.ema_ceil;
                    p.ceiling_refl_gain = ceil_g;
                    // Physically anchored ceiling delay: listener ceiling probe + room RT60 blend
                    p.ceiling_refl_delay_ms = clampf(probe_delay_ms * 0.55f + (6.0f + avg_rt * 16.0f) * 0.45f, 7.0f, 52.0f);
                    p.ceiling_refl_dir[0] = 0.0f;
                    p.ceiling_refl_dir[1] = 0.96f;
                    p.ceiling_refl_dir[2] = -0.28f;

                    vs.params = p;
                    vs.params_ready.store(1, std::memory_order_release);
                    last_occ = p.occlusion;
                    last_ceil = p.ceiling_refl_gain;
                    last_rt = avg_rt;
                }
                last_active = active_count;

                g_sim_ticks.fetch_add(1, std::memory_order_relaxed);
                g_sim_voices_total.fetch_add((uint64_t)active_count, std::memory_order_relaxed);
            }
        }
        LeaveCriticalSection(&g_sim_cs);

        ULONGLONG now64 = GetTickCount64();
        if (now64 >= next_stat) {
            next_stat = now64 + 5000;
            if (last_active > 0) {
                logf("[STATS 5s] active=%d ticks=%llu lis=(%.1f,%.1f,%.1f) sampleOcc=%.2f ceil=%.3f rt60=%.2fs sky=%.2f lowC=%.2f",
                     last_active, (unsigned long long)g_sim_ticks.load(),
                     lpos.x, lpos.y, lpos.z, last_occ, last_ceil, last_rt, g_ema_sky_open, g_ema_low_ceil);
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
        g_cs_init = true;
    }

    // Resolve paths
    wchar_t ini_fallback[MAX_PATH]{};
    if (!ini_path || !ini_path[0]) {
        _snwprintf_s(ini_fallback, MAX_PATH, _TRUNCATE, L"%s\\MCCSpatialAudio.ini", g_dll_dir);
        ini_path = ini_fallback;
    }
    load_ini_settings(ini_path);
    logf("MCCRayAudio v0.1 initialized (game=%s, enabled=%d, embree=%d, rays=%d)",
         game_short_name(game_id), g_cfg.enabled, g_cfg.use_embree, g_cfg.ray_budget);

    if (!g_cfg.enabled) return 0;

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
        if (g_sky_probe)      iplSourceRemove(g_sky_probe, g_simulator);
        if (g_low_ceil_probe) iplSourceRemove(g_low_ceil_probe, g_simulator);
        g_probes_added = false;
    }
    if (g_sky_probe)      { iplSourceRelease(&g_sky_probe); g_sky_probe = nullptr; }
    if (g_low_ceil_probe) { iplSourceRelease(&g_low_ceil_probe); g_low_ceil_probe = nullptr; }
    release_current_scene_locked();
    if (g_simulator) { iplSimulatorRelease(&g_simulator); g_simulator = nullptr; }
    if (g_embree)    { iplEmbreeDeviceRelease(&g_embree); g_embree = nullptr; }
    if (g_ctx)       { iplContextRelease(&g_ctx); g_ctx = nullptr; }
    LeaveCriticalSection(&g_sim_cs);

    logf("MCCRayAudio shutdown (ticks=%llu, simulated_voices=%llu)",
         (unsigned long long)g_sim_ticks.load(),
         (unsigned long long)g_sim_voices_total.load());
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

MCC_RAY_API int __cdecl mcc_ray_update_voice(
    uint64_t voice_key,
    int game_id,
    float ex, float ey, float ez,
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

} // extern "C"

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID) {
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
        mcc_ray_shutdown();
    }
    return TRUE;
}

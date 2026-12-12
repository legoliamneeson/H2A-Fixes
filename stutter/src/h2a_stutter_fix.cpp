// H2A Stutter Fix 1.4.1 - Halo 2 Anniversary graphics frame-pacing + performance fix for
// Halo: The Master Chief Collection (PC). Delivered as a version.dll proxy in MCC\Binaries\Win64.
//
// What the Anniversary renderer does (halo2.dll build 2025.08.16.178512.1):
//   Early in the main 3D view it issues GPU occlusion queries (Begin/End on its device wrappers, vtable
//   halo2+0xBE9900) and marks their end with event query 4 (halo2+0x2DF7ED). After submitting the main
//   pass it calls Flush() and busy-waits until the GPU reaches that marker (call [rax+0x178] at
//   halo2+0x2E0233 -> ID3D11DeviceContext::GetData spin), so the occlusion results can be read back in
//   the same frame (vtable slot 52, halo2+0x10DE70) and used by the rest of the frame (occluded-object
//   flags at halo2+0x2142B0, lens flares, ...). That wait has two costs:
//     1. it runs on a render worker that holds Halo 2's engine lock (halo2+0x1AB18A8), which the game
//        thread needs to start its next frame -> judder whenever the wait crosses a refresh
//        (what 1.0 fixed by releasing the lock during the wait);
//     2. the CPU cannot queue the rest of the frame (post-processing, UI, present) until the GPU has
//        drained, so CPU and GPU take turns instead of overlapping -> lower FPS, especially when
//        GPU-bound. Releasing the lock (1.0) also let the game thread's update slip in between the
//        wait and the rest of the frame, which could delay the frame further.
//
// Mode 3 (default, new in 1.1) - deferred occlusion readback:
//   The per-frame GPU wait is dropped. Each frame's occlusion queries are moved aside (the query
//   objects are swapped with a second set so the engine can't reuse them) and read back one frame
//   later, when the GPU has almost always finished them already. The engine's own readback code
//   stores the results exactly as before; they are simply one frame older (the same latency most
//   PC engines use for occlusion queries). If the GPU is ever more than a frame behind, the readback
//   waits for it, releasing the engine lock if the wait gets long.
// Mode 1 - the 1.0 behaviour (keep the same-frame wait, release the engine lock while waiting), now
//   polling the GPU only while holding the lock (the lock is what serialises Halo 2's use of the
//   D3D11 immediate context) and with a gentler poll loop.
//
// 1.2 - frame pacing: the game's frame time is replaced by the display (present-to-present) interval,
//   so game time advances evenly even though Halo 2 samples it at an uneven point of the frame when
//   VSync / VRR / an external cap makes it wait inside Present (see the "Frame pacing" section).
//   F8 cycles Pacing 1 -> 2 -> 0, F7 records 10 s of pacing data to a CSV.
//
// 1.3 - shader cache warm-up: a low-priority background pass creates every shader from Halo 2's
//   .sdc files once on the game's own device so the GPU driver has compiled and cached them before
//   they are first needed (see the "Shader cache warm-up" section). Once per driver version.
//
// 1.4 - shader precache: the in-game hitches when new areas / enemies / effects appear are Halo 2 creating
//   shaders on demand, one at a time under one lock that all its worker threads queue on. The shaders the
//   game had to create while playing are remembered (H2AStutterFix_shaderlist.txt) and created ahead of time
//   while the next level loads; the game then gets them ready-made (see the "Shader precache" section).
//   HitchTrace=1 turns on the diagnostic hitch tracer that found this (see the "Hitch tracer 2" section).
// 1.4.1 - MCC can unload halo2.dll and load a fresh copy at the same address within a few milliseconds when
//   you leave a level and start another; 1.4 only polled for the module every 50 ms, missed the swap and
//   left the new copy unpatched (judder + uneven pacing back). halo2.dll loads / unloads now come straight
//   from the loader (LdrRegisterDllNotification), with a check that our patch is still in place as backup.
//
// Every 10 s the log gets a line with fps, GPU busy % (NVIDIA driver, via NVML) and how the frame
// waited, so modes can be compared in-game (F9 switches mode 3 <-> 1, F10 toggles the fix).
//
// Every patched location is byte-verified; on any other halo2.dll build nothing is patched.
// Requires launching MCC with Easy Anti-Cheat disabled (like any MCC mod).

#include <windows.h>
#include <intrin.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <tlhelp32.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <atomic>
#include <algorithm>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <zlib.h>

// ------------------------------------------------------------------------------------------
// version.dll forwarding (pointers live in version_proxy.S)
extern "C" {
#define VERSION_EXPORTS(X) X(GetFileVersionInfoA) X(GetFileVersionInfoByHandle) X(GetFileVersionInfoExA) X(GetFileVersionInfoExW) \
    X(GetFileVersionInfoSizeA) X(GetFileVersionInfoSizeExA) X(GetFileVersionInfoSizeExW) X(GetFileVersionInfoSizeW) \
    X(GetFileVersionInfoW) X(VerFindFileA) X(VerFindFileW) X(VerInstallFileA) X(VerInstallFileW) \
    X(VerLanguageNameA) X(VerLanguageNameW) X(VerQueryValueA) X(VerQueryValueW)
#define DECL(n) extern void* p_##n;
VERSION_EXPORTS(DECL)
}

static void load_real_version()
{
    wchar_t path[MAX_PATH];
    UINT n = GetSystemDirectoryW(path, MAX_PATH);
    wcscpy(path + n, L"\\version.dll");
    HMODULE h = LoadLibraryW(path);
    if (!h) return;
#define RESOLVE(n) p_##n = (void*)GetProcAddress(h, #n);
    VERSION_EXPORTS(RESOLVE)
}

// ------------------------------------------------------------------------------------------
// config + log
static wchar_t g_dir[MAX_PATH];
static CRITICAL_SECTION g_log_cs;
static FILE* g_log = nullptr;
static bool g_log_on = true;
static bool g_stats_on = true;
static std::atomic<bool> g_enabled{true};
static std::atomic<int> g_mode{3};
static int g_toggle_key = VK_F10;
static int g_mode_key = VK_F9;
static std::atomic<int> g_pacing{1};      // frame pacing (1.2): 0 off, 1 paced frame time, 2 + frame-start sync
static int g_pacing_key = VK_F8;
static int g_capture_key = VK_F7;
static int g_warm_cfg_ini = 1;            // shader cache warm-up (1.3)
static int g_hitch_cfg = 0;               // hitch tracer (diagnostic)
static int g_sc_cfg = 1;                  // shader precache (1.4)

static void logf(const char* fmt, ...)
{
    if (!g_log_on) return;
    EnterCriticalSection(&g_log_cs);
    if (!g_log) { wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls\\H2AStutterFix.log", g_dir); g_log = _wfopen(p, L"w"); }
    if (g_log) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(g_log, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        va_list a; va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a);
        fputc('\n', g_log); fflush(g_log);
    }
    LeaveCriticalSection(&g_log_cs);
}

struct IniVals { int enabled = 1, mode = 3, toggle = VK_F10, modekey = VK_F9, pacing = 1, pacingkey = VK_F8, capkey = VK_F7, warm = 1, precache = 1, log = 1, stats = 1; };
static void write_default_ini(const wchar_t* p, const IniVals& v)
{
    if (FILE* f = _wfopen(p, L"wb")) {
        fprintf(f, "[H2AStutterFix]\r\n"
                   "Version=5\r\n"
                   "; 1 = fix on, 0 = off\r\n"
                   "Enabled=%d\r\n"
                   "; 3 = read Halo 2's occlusion queries one frame late, no per-frame GPU wait (recommended: smooth + faster)\r\n"
                   "; 1 = 1.0 behaviour: keep the same-frame GPU wait, release the engine lock while waiting\r\n"
                   "Mode=%d\r\n"
                   "; key that toggles the fix on/off in-game (virtual-key code, 121 = F10, 0 = none)\r\n"
                   "ToggleKey=%d\r\n"
                   "; key that switches between Mode 3 and Mode 1 in-game (120 = F9, 0 = none)\r\n"
                   "ModeKey=%d\r\n"
                   "; frame pacing: 1 = hand the game the display (present-to-present) frame time instead of its uneven\r\n"
                   ";   frame-start time (removes the fine judder with VSync / VRR / external frame caps) (recommended)\r\n"
                   ";   2 = same + hold each frame's start a fixed time after the previous present (experimental)\r\n"
                   ";   0 = off\r\n"
                   "Pacing=%d\r\n"
                   "; key that cycles Pacing 1 -> 2 -> 0 in-game (119 = F8, 0 = none)\r\n"
                   "PacingKey=%d\r\n"
                   "; key that records 10 s of frame-pacing data to H2AStutterFix_pacing_*.csv (118 = F7, 0 = none)\r\n"
                   "CaptureKey=%d\r\n"
                   "; shader cache warm-up: 1 = once per GPU driver, a background pass creates every Halo 2 shader so the\r\n"
                   ";   driver has them compiled before you meet them (recommended), 2 = every launch, 0 = off\r\n"
                   "WarmShaders=%d\r\n"
                   "; shader precache: 1 = remember the shaders Halo 2 had to create while you played (H2AStutterFix_shaderlist.txt)\r\n"
                   ";   and create them while the next level loads, so meeting them again doesn't hitch (recommended), 0 = off\r\n"
                   "ShaderPrecache=%d\r\n"
                   "Log=%d\r\n"
                   "; write performance + pacing lines to the log every 10 seconds\r\n"
                   "Stats=%d\r\n", v.enabled, v.mode, v.toggle, v.modekey, v.pacing, v.pacingkey, v.capkey, v.warm, v.precache, v.log, v.stats);
        fclose(f);
    }
}

static void load_config()
{
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls\\H2AStutterFix.ini", g_dir);
    const wchar_t* s = L"H2AStutterFix";
    if (GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES) write_default_ini(p, IniVals());
    else if (int ver = GetPrivateProfileIntW(s, L"Version", 1, p); ver < 5) {   // older ini: upgrade, keep the user's choices
        IniVals v;
        v.enabled = GetPrivateProfileIntW(s, L"Enabled", 1, p) != 0;
        v.mode = ver >= 2 ? GetPrivateProfileIntW(s, L"Mode", 3, p) : 3;
        v.toggle = GetPrivateProfileIntW(s, L"ToggleKey", VK_F10, p);
        v.modekey = ver >= 2 ? GetPrivateProfileIntW(s, L"ModeKey", VK_F9, p) : VK_F9;
        v.pacing = ver >= 3 ? GetPrivateProfileIntW(s, L"Pacing", 1, p) : 1;
        v.pacingkey = ver >= 3 ? GetPrivateProfileIntW(s, L"PacingKey", VK_F8, p) : VK_F8;
        v.capkey = ver >= 3 ? GetPrivateProfileIntW(s, L"CaptureKey", VK_F7, p) : VK_F7;
        v.warm = ver >= 4 ? GetPrivateProfileIntW(s, L"WarmShaders", 1, p) : 1;
        v.log = GetPrivateProfileIntW(s, L"Log", 1, p) != 0;
        v.stats = GetPrivateProfileIntW(s, L"Stats", 1, p) != 0;
        int ht = GetPrivateProfileIntW(s, L"HitchTrace", -1, p);
        write_default_ini(p, v);
        if (ht >= 0) { wchar_t b[8]; swprintf(b, 8, L"%d", ht); WritePrivateProfileStringW(s, L"HitchTrace", b, p); }
    }
    g_enabled = GetPrivateProfileIntW(s, L"Enabled", 1, p) != 0;
    int m = GetPrivateProfileIntW(s, L"Mode", 3, p);
    g_mode = (m == 3) ? 3 : 1;
    g_toggle_key = GetPrivateProfileIntW(s, L"ToggleKey", VK_F10, p);
    g_mode_key = GetPrivateProfileIntW(s, L"ModeKey", VK_F9, p);
    g_log_on = GetPrivateProfileIntW(s, L"Log", 1, p) != 0;
    g_stats_on = GetPrivateProfileIntW(s, L"Stats", 1, p) != 0;
    int pc = GetPrivateProfileIntW(s, L"Pacing", 1, p);
    g_pacing = (pc >= 0 && pc <= 2) ? pc : 1;
    g_pacing_key = GetPrivateProfileIntW(s, L"PacingKey", VK_F8, p);
    g_capture_key = GetPrivateProfileIntW(s, L"CaptureKey", VK_F7, p);
    g_warm_cfg_ini = GetPrivateProfileIntW(s, L"WarmShaders", 1, p);
    g_sc_cfg = GetPrivateProfileIntW(s, L"ShaderPrecache", 1, p) != 0;
    g_hitch_cfg = GetPrivateProfileIntW(s, L"HitchTrace", 0, p);       // diagnostic: HitchTrace=1 writes H2AStutterFix_hitches.csv etc.
}

static LARGE_INTEGER s_qpf;
static inline uint64_t qpc() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return (uint64_t)t.QuadPart; }
static inline uint64_t ms2tk(double ms) { return (uint64_t)(ms * double(s_qpf.QuadPart) / 1000.0); }
static inline double tk2ms(uint64_t t) { return double(t) * 1000.0 / double(s_qpf.QuadPart); }

// ------------------------------------------------------------------------------------------
// halo2.dll build 2025.08.16.178512.1
namespace rva {
    constexpr uint32_t gpu_wait_site   = 0x2e0233;  // call qword ptr [rax+0x178]  (wrapper->WaitForQuery(4))
    constexpr uint32_t lock_owner_ins  = 0x2e473b;  // mov eax, [rip+x]      -> engine lock owner thread id
    constexpr uint32_t lock_count_ins  = 0x2e4746;  // sub dword [rip+x], 1  -> engine lock recursion count
    constexpr uint32_t lock_cs_ins     = 0x2e4750;  // lea rcx, [rip+x]      -> engine lock CRITICAL_SECTION
    constexpr uint32_t wrapper_vtable  = 0xbe9900;  // Saber D3D11 context wrapper vtable
    constexpr uint32_t fn_release      = 0x104120;  // vtable[2]:  releases the wrapper's D3D objects (incl. occlusion queries)
    constexpr uint32_t fn_reinit       = 0x1043b0;  // vtable[4]:  forgets the query slots and re-initialises
    constexpr uint32_t fn_readback     = 0x10de70;  // vtable[52]: read this frame's occlusion queries into the results table
    constexpr uint32_t fn_get_dt       = 0x6bf940;  // frame-time function (QPC delta + Halo 2's own frame limiter)
    constexpr uint32_t site_get_dt     = 0x67a43f;  // its only caller: the game thread's frame loop
    constexpr uint32_t ins_dt_scale    = 0x6bfbf2;  // mulss xmm6,[rip+x] -> game speed factor
}
// wrapper layout
constexpr uint32_t W_CTX = 0xd58, W_EVQ = 0xdb8, W_OQ = 0xe08, W_OCOUNT = 0x40e08, W_OTAG = 0x40e10;
constexpr int OQ_MAX = 0x8000;

static volatile int32_t* g_lock_count = nullptr;
static volatile int32_t* g_lock_owner = nullptr;
static CRITICAL_SECTION* g_lock_cs = nullptr;
static bool g_occ_ok = false;     // deferred readback hooks installed

// engine lock, same steps as halo2+0x2E473B (release) / +0x2E4792 (acquire)
static inline bool lock_held_once() { return g_lock_cs && *g_lock_owner == (int32_t)GetCurrentThreadId() && *g_lock_count == 1; }
static inline void lock_mark_taken() { if (*g_lock_count == 0) *g_lock_owner = (int32_t)GetCurrentThreadId(); *g_lock_count = *g_lock_count + 1; }
static inline void lock_release() { *g_lock_count = 0; *g_lock_owner = -1; LeaveCriticalSection(g_lock_cs); }

static inline void pause_us(double us)
{
    uint64_t t0 = qpc(), d = (uint64_t)(us * double(s_qpf.QuadPart) / 1e6);
    do { _mm_pause(); _mm_pause(); _mm_pause(); _mm_pause(); } while (qpc() - t0 < d);
}

// Wait until query q completes. GetData is only ever called while this thread holds the engine lock
// (Halo 2 uses that lock to serialise its use of the immediate context). If the wait gets long and the
// lock is held exactly once, the lock is released between polls so the game thread can run.
static double wait_query(ID3D11DeviceContext* ctx, ID3D11Asynchronous* q, bool* released, double limit_ms)
{
    uint64_t t0 = qpc();
    HRESULT hr = ctx->GetData(q, nullptr, 0, 0);                 // first poll flushes, like the engine's loop
    if (hr != S_FALSE) return 0;
    const uint64_t hold = ms2tk(0.25), limit = ms2tk(limit_ms);
    while (hr == S_FALSE && qpc() - t0 < hold) { pause_us(2); hr = ctx->GetData(q, nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH); }
    if (hr == S_FALSE) {
        if (lock_held_once()) {
            *released = true;
            lock_release();
            uint64_t blocked_since = 0;
            for (;;) {
                pause_us(20);
                if (TryEnterCriticalSection(g_lock_cs)) {
                    blocked_since = 0;
                    lock_mark_taken();
                    hr = ctx->GetData(q, nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH);
                    if (hr != S_FALSE || qpc() - t0 > limit) break;   // done: keep the lock
                    lock_release();
                } else {
                    if (!blocked_since) blocked_since = qpc();
                    else if (qpc() - blocked_since > ms2tk(2)) {           // lock busy for a while: just queue for it
                        EnterCriticalSection(g_lock_cs);
                        lock_mark_taken();
                        hr = ctx->GetData(q, nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH);
                        if (hr != S_FALSE || qpc() - t0 > limit) break;
                        lock_release();
                        blocked_since = 0;
                    }
                }
            }
        } else {
            while (hr == S_FALSE && qpc() - t0 < limit) { pause_us(2); hr = ctx->GetData(q, nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH); }
        }
    }
    return tk2ms(qpc() - t0);
}

// ------------------------------------------------------------------------------------------
// stats
static std::atomic<uint32_t> st_frames{0}, st_waits{0}, st_released{0}, st_deferred{0}, st_late{0}, st_queries{0};
static std::atomic<uint64_t> st_wait_us{0}, st_wait_max_us{0}, st_late_us{0}, st_late_max_us{0};
static uint32_t g_frame = 0;      // Anniversary main-view frames (render worker only)

// frame-time histogram (time between main-view frames), 0.25 ms bins up to 100 ms
constexpr int FT_BINS = 400;
static std::atomic<uint32_t> st_ft[FT_BINS + 1];
static std::atomic<uint32_t> st_ft_pauses{0};
static std::atomic<uint64_t> st_ft_max_us{0};
static void record_frame_time()
{
    static uint64_t last = 0;
    uint64_t now = qpc();
    if (last) {
        uint64_t us = (now - last) * 1000000ull / (uint64_t)s_qpf.QuadPart;
        if (us > 1000000) st_ft_pauses++;                       // rendering paused (loading, cutscene, alt-tab)
        else {
            st_ft[std::min<uint64_t>(us / 250, FT_BINS)]++;
            uint64_t c = st_ft_max_us.load();
            while (us > c && !st_ft_max_us.compare_exchange_weak(c, us)) {}
        }
    }
    last = now;
}

static void atomic_max(std::atomic<uint64_t>& a, uint64_t v) { uint64_t c = a.load(); while (v > c && !a.compare_exchange_weak(c, v)) {} }

static uint8_t* alloc_near(uint8_t* base);
static uint8_t* rip_abs(uint8_t* base, uint32_t ins, const uint8_t* prefix, int plen, int disp_at, int len);
static void grab_real_device(IDXGISwapChain* sc);
static std::atomic<bool> g_want_dev{false};   // present hook should pick up the game's real device
static std::atomic<uint64_t> g_last_game_frame{0};   // last Halo 2 game-loop frame (QPC)
static void hook_real_device_resources(void** vt);
static void ht_present(uint64_t t0, uint64_t t1);
static void ht_frame_start(uint64_t t);
static void ht_mark(uint32_t role);
static void ht_install(uint8_t* base);
static void ht_note_shader(uint64_t t0, uint64_t t1);
static volatile uint8_t* g_paused_flag = nullptr;    // Halo 2's 'game paused' byte (halo2+0x1E8CE89)
static bool in_gameplay()                            // playing (not menu / loading / paused)
{
    uint64_t t = g_last_game_frame.load();
    if (!t || qpc() - t > ms2tk(300)) return false;
    return !(g_paused_flag && *g_paused_flag);
}

// ------------------------------------------------------------------------------------------
// Frame pacing (new in 1.2)
//
// Halo 2's game thread measures the frame time at the start of each frame (frame-time function
// halo2+0x6BF940, the only caller is the frame loop at halo2+0x67A43F) and advances the 60 Hz
// simulation + the MCC interpolation fraction by that amount. With an external limiter / VSync / VRR
// cap the waiting happens inside Present, i.e. *after* a variable amount of work, so the frame starts
// - and with them the time samples - land unevenly even though frames are shown evenly. Measured on
// this machine at 120 Hz: presents every 8.35 ms (sd 0.36 ms) but frame times alternating
// ~9.9 / ~6.8 ms (sd 1.7 ms) depending on whether a simulation tick ran -> what is shown jumps
// +-1.5 ms back and forth = fine judder. (With Halo 2's own frame cap the wait happens right before
// the time sample, which is why that case looked smooth.)
//
// Pacing=1: the frame time handed to the game is the display (present-to-present) interval - smoothed,
//           with a slow correction that keeps game time locked to real time - instead of the uneven
//           frame-start interval. Falls back to the game's own value whenever presents and frames
//           don't line up 1:1 (loading, menus, pauses) or after a hitch.
// Pacing=2: additionally holds the start of each frame to a fixed offset after the previous present
//           (only when Present is blocking, i.e. there is slack), so everything sampled at frame start
//           (time, and input if the game reads it there) is evenly spaced too. Adds <= ~1-2 ms latency.
// Pacing=0: off (game's own frame time).


// present bookkeeping (written by whichever thread presents - Halo 2's game thread)
static std::atomic<uint32_t> g_pres_n{0};
static std::atomic<uint64_t> g_pres_t{0}, g_pres_iv{0}, g_pres_dur{0};
static std::atomic<bool> g_present_hooked{false};

// per-frame values from the frame-time hook, used by the present hook for the error statistics
static double g_last_raw = 0, g_last_fed = 0, g_last_wait = 0, g_last_gap = 0;
static uint64_t g_last_entry = 0;
static bool g_last_valid = false;

// stats (10 s window)
static std::atomic<uint64_t> st_err_raw_sq{0}, st_err_fed_sq{0};   // us^2
static std::atomic<uint32_t> st_err_n{0}, st_paced{0}, st_unpaced{0}, st_synced{0};
static std::atomic<uint64_t> st_sync_wait_us{0};

// capture (F7): 10 s of per-frame pacing data to a CSV
struct PaceRec { double t_entry, gap, wait, raw, fed, present_after, present_dur, present_iv; uint32_t np; };
constexpr int CAP_MAX = 8192;
static PaceRec* g_cap = nullptr;
static std::atomic<int> g_cap_n{0};
static std::atomic<bool> g_capturing{false}, g_cap_dump{false};
static uint64_t g_cap_t0 = 0, g_cap_end = 0;

typedef float (*get_dt_fn)(uint8_t, float);
static get_dt_fn o_get_dt = nullptr;     // trampoline to the original
static volatile float* g_dt_scale = nullptr;   // game speed factor the frame time is multiplied by (halo2+0xDFCBF4)

static inline double tk2s(uint64_t t) { return double(t) / double(s_qpf.QuadPart); }
static inline double cap_ms(uint64_t t) { return t ? double(int64_t(t - g_cap_t0)) * 1000.0 / double(s_qpf.QuadPart) : -1.0; }

static void on_present(uint64_t t0, uint64_t t1)
{
    ht_present(t0, t1);
    uint64_t prev = g_pres_t.exchange(t1);
    uint64_t iv = prev ? t1 - prev : 0;
    g_pres_iv = iv; g_pres_dur = t1 - t0;
    g_pres_n.fetch_add(1);
    if (g_last_valid && iv) {                                   // this present shows the frame just simulated
        g_last_valid = false;
        double D = tk2s(iv);
        if (D < 0.1) {
            double er = (g_last_raw - D) * 1e6, ef = (g_last_fed - D) * 1e6;
            st_err_raw_sq += (uint64_t)(er * er); st_err_fed_sq += (uint64_t)(ef * ef); st_err_n++;
        }
        if (g_capturing) {
            int i = g_cap_n.load();
            if (i < CAP_MAX) {
                PaceRec& r = g_cap[i];
                r.t_entry = cap_ms(g_last_entry); r.gap = g_last_gap; r.wait = g_last_wait; r.raw = g_last_raw * 1000.0; r.fed = g_last_fed * 1000.0;
                r.present_after = cap_ms(t1); r.present_dur = tk2ms(t1 - t0); r.present_iv = D * 1000.0; r.np = 1;
                g_cap_n = i + 1;
            }
        }
    }
}

typedef HRESULT (STDMETHODCALLTYPE* present_t)(IDXGISwapChain*, UINT, UINT);
typedef HRESULT (STDMETHODCALLTYPE* present1_t)(IDXGISwapChain1*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
static present_t o_present = nullptr;
static present1_t o_present1 = nullptr;
static HRESULT STDMETHODCALLTYPE hk_present(IDXGISwapChain* sc, UINT sync, UINT flags)
{
    uint64_t t0 = qpc();
    HRESULT r = o_present(sc, sync, flags);
    if (!(flags & DXGI_PRESENT_TEST)) { on_present(t0, qpc()); if (g_want_dev) grab_real_device(sc); }
    return r;
}
static HRESULT STDMETHODCALLTYPE hk_present1(IDXGISwapChain1* sc, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* pp)
{
    uint64_t t0 = qpc();
    HRESULT r = o_present1(sc, sync, flags, pp);
    if (!(flags & DXGI_PRESENT_TEST)) { on_present(t0, qpc()); if (g_want_dev) grab_real_device(sc); }
    return r;
}

static void patch_vtable_slot(void** vt, int slot, void* fn, void** orig)
{
    DWORD old;
    VirtualProtect(&vt[slot], sizeof(void*), PAGE_READWRITE, &old);
    *orig = vt[slot];
    InterlockedExchangePointer(&vt[slot], fn);
    VirtualProtect(&vt[slot], sizeof(void*), old, &old);
}

// Present lives in the swap-chain class of system32\dxgi.dll; a throw-away WARP device + swap chain
// gives us its vtable (shared by every swap chain, including the game's behind ReShade etc.).
static void hook_present()
{
    typedef HRESULT (WINAPI* create_t)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
    HMODULE d3d = LoadLibraryW(L"d3d11.dll");
    create_t create = d3d ? (create_t)GetProcAddress(d3d, "D3D11CreateDevice") : nullptr;
    if (!create) { logf("frame pacing: d3d11 not available"); return; }
    WNDCLASSW wc = {}; wc.lpfnWndProc = DefWindowProcW; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"H2AStutterFixDummy";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPED, 0, 0, 8, 8, nullptr, nullptr, wc.hInstance, nullptr);
    if (!hwnd) { logf("frame pacing: no window for the present hook"); return; }
    ID3D11Device* dev = nullptr; ID3D11DeviceContext* ctx = nullptr;
    HRESULT hr = create(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx);
    if (FAILED(hr) || !dev) { logf("frame pacing: D3D11CreateDevice failed 0x%08lx", hr); DestroyWindow(hwnd); return; }
    IDXGIDevice* dxdev = nullptr; IDXGIAdapter* ad = nullptr; IDXGIFactory* fac = nullptr; IDXGISwapChain* sc = nullptr;
    dev->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxdev);
    if (dxdev) dxdev->GetAdapter(&ad);
    if (ad) ad->GetParent(__uuidof(IDXGIFactory), (void**)&fac);
    if (fac) {
        DXGI_SWAP_CHAIN_DESC d = {};
        d.BufferCount = 1; d.BufferDesc.Width = 8; d.BufferDesc.Height = 8; d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.OutputWindow = hwnd; d.SampleDesc.Count = 1; d.Windowed = TRUE; d.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        fac->CreateSwapChain(dev, &d, &sc);
    }
    if (sc) {
        void** vt = *(void***)sc;
        patch_vtable_slot(vt, 8, (void*)&hk_present, (void**)&o_present);
        IDXGISwapChain1* sc1 = nullptr;
        if (SUCCEEDED(sc->QueryInterface(__uuidof(IDXGISwapChain1), (void**)&sc1)) && sc1) {
            if (*(void***)sc1 == vt) patch_vtable_slot(vt, 22, (void*)&hk_present1, (void**)&o_present1);
            sc1->Release();
        }
        g_present_hooked = true;
        sc->Release();
    } else logf("frame pacing: could not create a dummy swap chain - pacing unavailable");
    if (fac) fac->Release();
    if (ad) ad->Release();
    if (dxdev) dxdev->Release();
    if (ctx) ctx->Release();
    dev->Release();
    DestroyWindow(hwnd);
}

// Pacing=2: hold the frame start to (previous present + G), G = 90th percentile of recent gaps
static void frame_start_sync(uint64_t entry)
{
    static uint64_t gaps[64]; static int gn = 0, gi = 0;
    static double dur_ema = 0;
    g_last_wait = 0;
    uint64_t P = g_pres_t.load();
    if (!P || entry < P) return;
    uint64_t gap = entry - P;
    dur_ema = dur_ema ? dur_ema + 0.1 * (tk2ms(g_pres_dur) - dur_ema) : tk2ms(g_pres_dur);
    if (gap < ms2tk(20)) { gaps[gi] = gap; gi = (gi + 1) & 63; if (gn < 64) gn++; }
    if (gn < 16) return;
    uint64_t tmp[64]; memcpy(tmp, gaps, sizeof(uint64_t) * gn);
    std::nth_element(tmp, tmp + gn * 9 / 10, tmp + gn);
    double G = std::min(3.0, std::max(0.2, tk2ms(tmp[gn * 9 / 10]) + 0.1));
    if (dur_ema < G + 0.5) return;                                // Present isn't blocking: no slack to spend
    uint64_t target = P + ms2tk(G);
    if (entry >= target) return;
    uint64_t lim = entry + ms2tk(3.0);
    while (qpc() < target && qpc() < lim) _mm_pause();
    g_last_wait = tk2ms(qpc() - entry);
    st_synced++; st_sync_wait_us += (uint64_t)(g_last_wait * 1000.0);
}

static double pace(double raw, int np)
{
    static double ema = 0, debt = 0;
    double I = tk2s(g_pres_iv.load());
    bool ok = np == 1 && raw > 0 && raw < 0.1 && I > 0.0015 && I < 0.1 && I > raw * 0.3 && I < raw * 3.0;
    if (!ok) { ema = 0; debt = 0; st_unpaced++; return raw; }
    if (ema == 0 || fabs(I - ema) > 0.25 * ema) ema = I;            // big change (hitch, fps step): follow at once
    else ema += 0.2 * (I - ema);
    double corr = std::max(-0.00025, std::min(0.00025, 0.05 * debt)); // keep game time locked to real time
    double fed = ema + corr;
    debt += raw - fed;
    if (fabs(debt) > 0.03) { fed += debt; debt = 0; }                 // way off (hitch): catch up at once
    if (fed < 0.0005) fed = 0.0005;
    st_paced++;
    return fed;
}

static void poll_pacing_keys()
{
    static bool p_prev = false, c_prev = false;
    if (g_pacing_key) {
        bool down = (GetAsyncKeyState(g_pacing_key) & 0x8000) != 0;
        if (down && !p_prev) { int p = g_pacing; p = p == 1 ? 2 : p == 2 ? 0 : 1; g_pacing = p; logf("Pacing %d%s", p, p == 0 ? " (off)" : p == 2 ? " (paced frame time + frame-start sync)" : " (paced frame time)"); }
        p_prev = down;
    }
    if (g_capture_key) {
        bool down = (GetAsyncKeyState(g_capture_key) & 0x8000) != 0;
        if (down && !c_prev && !g_capturing && !g_cap_dump && g_cap) {
            g_cap_n = 0; g_cap_t0 = qpc(); g_cap_end = g_cap_t0 + ms2tk(10000); g_capturing = true;
            logf("pacing capture started (10 s)");
        }
        c_prev = down;
    }
    if (g_capturing && qpc() > g_cap_end) { g_capturing = false; g_cap_dump = true; }
}

// replaces halo2+0x6BF940 (via the entry patch below); called once per frame by the game thread
static float hk_get_dt(uint8_t flag, float arg)
{
    poll_pacing_keys();
    uint64_t entry = qpc();
    g_last_game_frame = entry;
    ht_mark(1 /*R_GAME*/); ht_frame_start(entry);
    static uint32_t s_pn = 0;
    uint32_t pn = g_pres_n.load();
    int np = (int)(pn - s_pn); s_pn = pn;
    uint64_t P = g_pres_t.load();
    g_last_gap = (P && entry > P) ? tk2ms(entry - P) : -1;
    int pacing = g_enabled ? g_pacing.load() : 0;
    g_last_wait = 0;
    if (pacing == 2 && np == 1 && !flag) frame_start_sync(entry);
    float out = o_get_dt(flag, arg);
    double scale = g_dt_scale ? *g_dt_scale : 1.0;
    if (!(scale > 0.01 && scale < 100.0)) { g_last_valid = false; return out; }   // paused / odd game speed: leave it alone
    double raw = out / scale, fed = raw;
    if (pacing && !flag && g_present_hooked) fed = pace(raw, np);
    g_last_entry = entry; g_last_raw = raw; g_last_fed = fed; g_last_valid = !flag;
    return pacing ? (float)(fed * scale) : out;
}

static void dump_capture()
{
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t p[MAX_PATH];
    swprintf(p, MAX_PATH, L"%ls\\H2AStutterFix_pacing_%02d%02d%02d.csv", g_dir, st.wHour, st.wMinute, st.wSecond);
    int n = std::min(g_cap_n.load(), CAP_MAX);
    if (FILE* f = _wfopen(p, L"w")) {
        fprintf(f, "frame,t_frame_start_ms,gap_after_present_ms,sync_wait_ms,game_dt_ms,fed_dt_ms,t_present_ms,present_call_ms,present_interval_ms\n");
        for (int i = 0; i < n; i++) {
            PaceRec& r = g_cap[i];
            fprintf(f, "%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n", i, r.t_entry, r.gap, r.wait, r.raw, r.fed, r.present_after, r.present_dur, r.present_iv);
        }
        fclose(f);
        logf("pacing capture written: %d frames (H2AStutterFix_pacing_%02d%02d%02d.csv)", n, st.wHour, st.wMinute, st.wSecond);
    }
}

// Patch the first 7 bytes of the frame-time function (push rbx; push rdi; sub rsp,0x58) with a jump to
// our hook, Detours-style: other threads are suspended and moved out of those bytes if they are inside,
// and the bytes are swapped with one atomic 16-byte write.
static bool install_pacing(uint8_t* base)
{
    static const uint8_t entry_bytes[] = {0x40, 0x53, 0x57, 0x48, 0x83, 0xec, 0x58, 0x48, 0x89, 0x6c, 0x24, 0x70};
    static const uint8_t call_site[] = {0x33, 0xc9, 0xe8};                         // xor ecx,ecx; call get_dt
    const uint32_t fn = rva::fn_get_dt, site = rva::site_get_dt;
    if (memcmp(base + fn, entry_bytes, sizeof(entry_bytes)) || memcmp(base + site - 2, call_site, 3) ||
        (uint32_t)(site + 5 + *(int32_t*)(base + site + 1)) != fn || ((uintptr_t)(base + fn) & 15)) {
        logf("frame-time function differs - frame pacing unavailable"); return false;
    }
    if (!g_present_hooked) { logf("no present hook - frame pacing unavailable"); return false; }
    static const uint8_t mul_scale[] = {0xf3, 0x0f, 0x59, 0x35};                   // mulss xmm6,[rip+x] (game speed)
    g_dt_scale = (volatile float*)rip_abs(base, rva::ins_dt_scale, mul_scale, 4, 4, 8);
    if (!g_dt_scale) { logf("frame-time scale not found - frame pacing unavailable"); return false; }
    uint8_t* mem = alloc_near(base);
    if (!mem) { logf("no memory near halo2.dll - frame pacing unavailable"); return false; }
    // trampoline = original 7 bytes + jmp back; stub = jmp to our hook (reachable with rel32)
    uint8_t* tramp = mem; uint8_t* stub = mem + 32;
    memcpy(tramp, base + fn, 7);
    tramp[7] = 0xFF; tramp[8] = 0x25; *(uint32_t*)(tramp + 9) = 0; *(void**)(tramp + 13) = base + fn + 7;
    stub[0] = 0xFF; stub[1] = 0x25; *(uint32_t*)(stub + 2) = 0; *(void**)(stub + 6) = (void*)&hk_get_dt;
    int64_t rel = (int64_t)(stub - (base + fn + 5));
    if (rel < INT32_MIN || rel > INT32_MAX) { logf("frame pacing: trampoline out of range"); return false; }
    FlushInstructionCache(GetCurrentProcess(), mem, 64);
    o_get_dt = (get_dt_fn)tramp;

    uint8_t* blk = base + fn;
    alignas(16) uint8_t cur[16], want[16];
    memcpy(cur, blk, 16); memcpy(want, cur, 16);
    want[0] = 0xE9; memcpy(want + 1, &rel, 4); want[5] = 0x90; want[6] = 0x90;
    DWORD old;
    if (!VirtualProtect(blk, 16, PAGE_EXECUTE_READWRITE, &old)) return false;

    // collect this process's other threads before suspending anything (no allocations while suspended)
    static DWORD tids[4096]; static HANDLE ths[4096]; int nt = 0;
    DWORD me = GetCurrentThreadId(), pid = GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        THREADENTRY32 te; te.dwSize = sizeof(te);
        for (BOOL ok = Thread32First(snap, &te); ok && nt < 4096; ok = Thread32Next(snap, &te))
            if (te.th32OwnerProcessID == pid && te.th32ThreadID != me) tids[nt++] = te.th32ThreadID;
        CloseHandle(snap);
    }
    int no = 0;
    for (int i = 0; i < nt; i++) if (HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT, FALSE, tids[i])) ths[no++] = h;
    int ns = 0;
    for (int i = 0; i < no; i++) { if (SuspendThread(ths[i]) != (DWORD)-1) ths[ns++] = ths[i]; else CloseHandle(ths[i]); }
    int moved = 0;
    for (int i = 0; i < ns; i++) {
        CONTEXT c; memset(&c, 0, sizeof(c)); c.ContextFlags = CONTEXT_CONTROL;
        if (GetThreadContext(ths[i], &c) && c.Rip > (DWORD64)(base + fn) && c.Rip < (DWORD64)(base + fn + 7)) {
            c.Rip = (DWORD64)tramp + (c.Rip - (DWORD64)(base + fn));
            if (SetThreadContext(ths[i], &c)) moved++;
        }
    }
    unsigned __int128 ev, wv; memcpy(&ev, cur, 16); memcpy(&wv, want, 16);
    bool ok = __sync_bool_compare_and_swap((volatile unsigned __int128*)blk, ev, wv);
    FlushInstructionCache(GetCurrentProcess(), blk, 16);
    for (int i = 0; i < ns; i++) { ResumeThread(ths[i]); CloseHandle(ths[i]); }
    VirtualProtect(blk, 16, old, &old);
    if (!ok) { logf("frame pacing: patch write failed"); return false; }
    if (moved) logf("frame pacing: moved %d thread(s) out of the patched bytes", moved);
    return true;
}


// ------------------------------------------------------------------------------------------
// Shader cache warm-up (new in 1.3)
//
// Halo 2 ships every shader precompiled (DXBC) in halo2\prebuild\shaders_2_cache\prebuild\*.sdc and
// creates them on demand; the first time one is created the GPU driver translates it into machine code
// and the frame waits ("shader compilation stutter"). The driver keeps the result in its disk cache.
// This warms that cache from inside the game: once the game's real D3D11 device exists, a few
// low-priority background threads unpack every shader from the .sdc files, create each one once on that
// device and throw it away again. After a complete pass (logged, and remembered per driver version in
// H2AStutterFix_shaders.txt) it is skipped until the driver or the game's shader files change.
//
// .sdc layout (all little-endian):
//   u32 chunk_count, u32 entry_count, u32 total_compressed_size, u32 unknown
//   chunk_count x { u32 compressed_size, u32 n, n x { u32 key_hash, u32 value_size, u32 key_len, key_len bytes } }
//   then each chunk's zlib stream in order; a chunk inflates to its values back to back.
//   Values are DXBC shaders or small metadata records.

static ID3D11Device* g_real_dev = nullptr;               // the game's real device (under ReShade etc.), AddRef'd
static std::atomic<int> g_warm_state{0};                 // 0 idle, 1 running, 2 done/skipped
static bool g_warm_create = true;                        // false: only index the .sdc shaders (already warm)
static wchar_t g_shader_dir[MAX_PATH];

struct WarmChunk { const uint8_t* comp; uint32_t csize; uint32_t usize; const uint8_t* table; uint32_t n; };
struct WarmFile { HANDLE file, map; const uint8_t* base; uint64_t size; };
static std::vector<WarmChunk>* g_wchunks = nullptr;
static std::atomic<size_t> g_wnext{0};
static std::atomic<uint32_t> w_done{0}, w_dupe{0}, w_fail{0}, w_slow{0};
static std::atomic<uint64_t> w_create_us{0};
static uint32_t w_total = 0;
static SRWLOCK g_wseen_lock = SRWLOCK_INIT;
static std::unordered_set<uint64_t>* g_wseen = nullptr;  // DXBC checksums seen in the .sdc files
struct ShLoc { uint32_t chunk, off, size; uint8_t type; };
static std::unordered_map<uint64_t, ShLoc>* g_wloc = nullptr;   // DXBC checksum -> where its bytecode is (1.4 precache), under g_wseen_lock
static thread_local bool t_warming = false;

// game-side shader creates (on the real device) - to see whether warm-up helped
static std::atomic<uint32_t> gs_n{0}, gs_slow{0}, gs_known{0};
static std::atomic<uint64_t> gs_us{0}, gs_max_us{0};
static void* g_dev_orig[20];
static void** g_dev_vt = nullptr;

static uint64_t dxbc_key(const uint8_t* b) { uint64_t k; memcpy(&k, b + 4, 8); return k; }

// shader type from the SHDR/SHEX chunk: 0 PS, 1 VS, 2 GS, 3 HS, 4 DS, 5 CS; -1 = not a usable DXBC
static int dxbc_type(const uint8_t* b, uint32_t n)
{
    if (n < 32 || memcmp(b, "DXBC", 4) || *(const uint32_t*)(b + 20) != 1 || *(const uint32_t*)(b + 24) != n) return -1;
    uint32_t nc = *(const uint32_t*)(b + 28);
    if (nc > 64 || 32 + 4 * nc > n) return -1;
    for (uint32_t i = 0; i < nc; i++) {
        uint32_t o = *(const uint32_t*)(b + 32 + 4 * i);
        if (o + 12 > n) return -1;
        if (!memcmp(b + o, "SHDR", 4) || !memcmp(b + o, "SHEX", 4)) return (int)(*(const uint32_t*)(b + o + 8) >> 16);
    }
    return -1;
}

typedef HRESULT (STDMETHODCALLTYPE* dev_sh_t)(ID3D11Device*, const void*, SIZE_T, ID3D11ClassLinkage*, void**);
template <int SLOT>
static HRESULT STDMETHODCALLTYPE hk_dev_sh(ID3D11Device* d, const void* bc, SIZE_T n, ID3D11ClassLinkage* l, void** out)
{
    dev_sh_t o = (dev_sh_t)g_dev_orig[SLOT];
    if (t_warming || (*(void***)d) != g_dev_vt) return o(d, bc, n, l, out);
    uint64_t t0 = qpc();
    HRESULT hr = o(d, bc, n, l, out);
    uint64_t t1 = qpc();
    ht_note_shader(t0, t1);
    uint64_t us = (t1 - t0) * 1000000ull / (uint64_t)s_qpf.QuadPart;
    gs_n++; gs_us += us; atomic_max(gs_max_us, us);
    if (us > 8000) gs_slow++;
    if (bc && n >= 32 && g_wseen) {
        uint64_t k = dxbc_key((const uint8_t*)bc);
        AcquireSRWLockShared(&g_wseen_lock); bool known = g_wseen->count(k) != 0; ReleaseSRWLockShared(&g_wseen_lock);
        if (known) gs_known++;
    }
    return hr;
}

static void hook_real_device(ID3D11Device* d)
{
    void** vt = *(void***)d;
    if (g_dev_vt) return;
    for (int s = 0; s < 20; s++) g_dev_orig[s] = vt[s];
    g_dev_vt = vt;
    void* fns[] = {(void*)&hk_dev_sh<12>, (void*)&hk_dev_sh<15>, (void*)&hk_dev_sh<16>, (void*)&hk_dev_sh<17>};
    int slots[] = {12, 15, 16, 17};
    for (int i = 0; i < 4; i++) { void* dummy; patch_vtable_slot(vt, slots[i], fns[i], &dummy); }
    hook_real_device_resources(vt);
}

// called from the present hook once halo2 is patched: remember the real device behind the swap chain
static void grab_real_device(IDXGISwapChain* sc)
{
    if (!g_want_dev.exchange(false)) return;
    ID3D11Device* d = nullptr;
    if (SUCCEEDED(sc->GetDevice(__uuidof(ID3D11Device), (void**)&d)) && d) {
        if (g_real_dev) { d->Release(); return; }
        if (d->GetCreationFlags() & D3D11_CREATE_DEVICE_SINGLETHREADED) { d->Release(); logf("shader warm-up: device is single-threaded - skipped"); g_warm_state = 2; return; }
        hook_real_device(d);
        g_real_dev = d;                                   // keep the reference
    }
}

static DWORD WINAPI warm_worker(void* param)
{
    t_warming = true;
    const int idx = (int)(intptr_t)param;
    int prio = -99;
    std::vector<uint8_t> buf;
    constexpr int RING = 64;
    IUnknown* ring[RING] = {}; int ri = 0;
    for (;;) {
        // full speed in menus / loading screens / the pause menu, two quiet threads while you play
        bool gp = in_gameplay();
        int want = gp ? THREAD_PRIORITY_LOWEST : THREAD_PRIORITY_BELOW_NORMAL;
        if (want != prio) { SetThreadPriority(GetCurrentThread(), want); prio = want; }
        if (gp && idx >= 2) { Sleep(50); continue; }
        size_t j = g_wnext.fetch_add(1);
        if (j >= g_wchunks->size()) break;
        const WarmChunk& c = (*g_wchunks)[j];
        buf.resize(c.usize ? c.usize : 1);
        uLongf out = c.usize;
        if (uncompress(buf.data(), &out, c.comp, c.csize) != Z_OK || out != c.usize) { w_fail++; continue; }
        const uint8_t* t = c.table; uint32_t pos = 0;
        for (uint32_t i = 0; i < c.n; i++) {
            uint32_t sz = *(const uint32_t*)(t + 4), kl = *(const uint32_t*)(t + 8);
            t += 12 + kl;
            const uint8_t* v = buf.data() + pos; pos += sz;
            int type = dxbc_type(v, sz);
            if (type < 0) continue;
            uint64_t k = dxbc_key(v);
            AcquireSRWLockExclusive(&g_wseen_lock);
            bool fresh = g_wseen->insert(k).second;
            if (fresh && g_wloc) g_wloc->emplace(k, ShLoc{(uint32_t)j, pos - sz, sz, (uint8_t)type});
            ReleaseSRWLockExclusive(&g_wseen_lock);
            if (!fresh) { w_dupe++; continue; }
            if (!g_warm_create) continue;
            uint64_t t0 = qpc();
            IUnknown* obj = nullptr; HRESULT hr = E_FAIL;
            switch (type) {
                case 0: hr = g_real_dev->CreatePixelShader(v, sz, nullptr, (ID3D11PixelShader**)&obj); break;
                case 1: hr = g_real_dev->CreateVertexShader(v, sz, nullptr, (ID3D11VertexShader**)&obj); break;
                case 2: hr = g_real_dev->CreateGeometryShader(v, sz, nullptr, (ID3D11GeometryShader**)&obj); break;
                case 3: hr = g_real_dev->CreateHullShader(v, sz, nullptr, (ID3D11HullShader**)&obj); break;
                case 4: hr = g_real_dev->CreateDomainShader(v, sz, nullptr, (ID3D11DomainShader**)&obj); break;
                case 5: hr = g_real_dev->CreateComputeShader(v, sz, nullptr, (ID3D11ComputeShader**)&obj); break;
            }
            uint64_t us = (qpc() - t0) * 1000000ull / (uint64_t)s_qpf.QuadPart;
            if (FAILED(hr) || !obj) { w_fail++; continue; }
            w_done++; w_create_us += us; if (us > 20000) w_slow++;
            // keep the last few alive for a moment so the driver can finish any background compile
            if (ring[ri]) ring[ri]->Release();
            ring[ri] = obj; ri = (ri + 1) % RING;
        }
    }
    for (auto* o : ring) if (o) o->Release();
    return 0;
}

static bool warm_signature(char* out, size_t n, uint32_t& files, uint64_t& bytes)
{
    // driver version + GPU + the shader files' sizes / timestamps
    IDXGIDevice* dx = nullptr; IDXGIAdapter* ad = nullptr; DXGI_ADAPTER_DESC ds = {}; LARGE_INTEGER umd = {};
    if (SUCCEEDED(g_real_dev->QueryInterface(__uuidof(IDXGIDevice), (void**)&dx)) && dx) {
        if (SUCCEEDED(dx->GetAdapter(&ad)) && ad) { ad->GetDesc(&ds); ad->CheckInterfaceSupport(__uuidof(IDXGIDevice), &umd); ad->Release(); }
        dx->Release();
    }
    wchar_t pat[MAX_PATH]; swprintf(pat, MAX_PATH, L"%ls\\*.sdc", g_shader_dir);
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd);
    files = 0; bytes = 0; uint64_t newest = 0;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            files++; bytes += ((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            uint64_t wt = ((uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
            if (wt > newest) newest = wt;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    snprintf(out, n, "gpu=%04x:%04x driver=%u.%u.%u.%u files=%u bytes=%llu newest=%llu", ds.VendorId, ds.DeviceId,
             HIWORD(umd.HighPart), LOWORD(umd.HighPart), HIWORD(umd.LowPart), LOWORD(umd.LowPart), files,
             (unsigned long long)bytes, (unsigned long long)newest);
    return files > 0;
}

static DWORD WINAPI warm_run()
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    char sig[256]; uint32_t nfiles = 0; uint64_t nbytes = 0;
    if (!warm_signature(sig, sizeof(sig), nfiles, nbytes)) { logf("shader warm-up: no .sdc files in %ls", g_shader_dir); g_warm_state = 2; return 0; }
    wchar_t marker[MAX_PATH]; swprintf(marker, MAX_PATH, L"%ls\\H2AStutterFix_shaders.txt", g_dir);
    if (g_warm_cfg_ini == 1) {
        char prev[256] = "";
        if (FILE* f = _wfopen(marker, L"r")) { if (!fgets(prev, sizeof(prev), f)) prev[0] = 0; fclose(f); }
        size_t L = strlen(prev); while (L && (prev[L - 1] == '\n' || prev[L - 1] == '\r')) prev[--L] = 0;
        if (!strcmp(prev, sig)) { logf("shader warm-up: already done for this driver (%s) - skipped", sig); g_warm_create = false; }
    }
    // map the files and index their chunks
    std::vector<WarmFile> files;
    g_wchunks = new std::vector<WarmChunk>();
    wchar_t pat[MAX_PATH]; swprintf(pat, MAX_PATH, L"%ls\\*.sdc", g_shader_dir);
    WIN32_FIND_DATAW fd; HANDLE fh = FindFirstFileW(pat, &fd);
    uint32_t bad = 0;
    if (fh != INVALID_HANDLE_VALUE) {
        do {
            wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls\\%ls", g_shader_dir, fd.cFileName);
            WarmFile wf = {};
            wf.file = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
            if (wf.file == INVALID_HANDLE_VALUE) { bad++; continue; }
            LARGE_INTEGER sz; GetFileSizeEx(wf.file, &sz); wf.size = (uint64_t)sz.QuadPart;
            wf.map = wf.size >= 16 ? CreateFileMappingW(wf.file, nullptr, PAGE_READONLY, 0, 0, nullptr) : nullptr;
            wf.base = wf.map ? (const uint8_t*)MapViewOfFile(wf.map, FILE_MAP_READ, 0, 0, 0) : nullptr;
            if (!wf.base) { if (wf.map) CloseHandle(wf.map); CloseHandle(wf.file); bad++; continue; }
            // parse the chunk tables, with bounds checks everywhere
            const uint8_t* b = wf.base; uint64_t S = wf.size, off = 16;
            uint32_t nch = *(const uint32_t*)b, total = *(const uint32_t*)(b + 8);
            std::vector<WarmChunk> cs; bool ok = nch < 1000000;
            for (uint32_t c = 0; ok && c < nch; c++) {
                if (off + 8 > S) { ok = false; break; }
                WarmChunk wc = {}; wc.csize = *(const uint32_t*)(b + off); wc.n = *(const uint32_t*)(b + off + 4); off += 8;
                wc.table = b + off; uint64_t us = 0;
                for (uint32_t i = 0; i < wc.n; i++) {
                    if (off + 12 > S) { ok = false; break; }
                    us += *(const uint32_t*)(b + off + 4); off += 12 + *(const uint32_t*)(b + off + 8);
                }
                if (us > (64u << 20)) ok = false;
                wc.usize = (uint32_t)us;
                cs.push_back(wc);
            }
            if (ok && off + total == S) {
                for (auto& wc : cs) { wc.comp = b + off; off += wc.csize; g_wchunks->push_back(wc); }
                files.push_back(wf);
            } else { bad++; UnmapViewOfFile(wf.base); CloseHandle(wf.map); CloseHandle(wf.file); }
        } while (FindNextFileW(fh, &fd));
        FindClose(fh);
    }
    if (g_wchunks->empty()) { logf("shader warm-up: could not read the shader files (%u unreadable)", bad); g_warm_state = 2; return 0; }
    SYSTEM_INFO si; GetSystemInfo(&si);
    int nthreads = std::max(2, std::min(16, (int)si.dwNumberOfProcessors - 2));
    if (!g_warm_create) nthreads = 1;                           // just indexing, so the log can tell which game shaders were known
    else logf("shader warm-up: started (%s) - %u files, %zu chunks; %d threads in menus / loading / pause, 2 low-priority threads while playing%s",
              in_gameplay() ? "in gameplay" : "menu / loading", (unsigned)files.size(), g_wchunks->size(), nthreads, bad ? " (some files unreadable)" : "");
    uint64_t t0 = qpc();
    HANDLE th[16]; int nt = 0;
    HANDLE th2[16]; (void)th2;
    for (int i = 0; i < nthreads; i++) if ((th[nt] = CreateThread(nullptr, 0, warm_worker, (void*)(intptr_t)i, 0, nullptr))) nt++;
    for (;;) {
        DWORD r = WaitForMultipleObjects(nt, th, TRUE, 15000);
        if (r != WAIT_TIMEOUT) break;
        if (!g_warm_create) continue;
        size_t at = std::min(g_wnext.load(), g_wchunks->size());
        logf("shader warm-up: %.0f%% (%u shaders so far)%s", 100.0 * at / g_wchunks->size(), w_done.load(), in_gameplay() ? " - slowed down while you play" : "");
    }
    for (int i = 0; i < nt; i++) CloseHandle(th[i]);
    double secs = tk2ms(qpc() - t0) / 1000.0;
    uint32_t done = w_done.load(), fail = w_fail.load();
    if (!g_warm_create) {
        AcquireSRWLockShared(&g_wseen_lock); size_t idx = g_wseen->size(); ReleaseSRWLockShared(&g_wseen_lock);
        logf("shader warm-up: indexed %zu shaders from the game files in %.1f s (nothing to compile)", idx, secs);
        if (!g_sc_cfg) for (auto& wf : files) { UnmapViewOfFile(wf.base); CloseHandle(wf.map); CloseHandle(wf.file); }   // the precache reads them later
        g_warm_state = 2; return 0;
    }
    logf("shader warm-up: done - %u unique shaders created in %.0f s (avg %.2f ms each, %u took over 20 ms, %u duplicates skipped, %u failed)",
         done, secs, done ? double(w_create_us.load()) / done / 1000.0 : 0.0, w_slow.load(), w_dupe.load(), fail);
    if (!g_sc_cfg) for (auto& wf : files) { UnmapViewOfFile(wf.base); CloseHandle(wf.map); CloseHandle(wf.file); }
    if (done && fail * 20 < done)                               // a complete pass: remember it for this driver
        if (FILE* f = _wfopen(marker, L"w")) { fprintf(f, "%s\n", sig); fclose(f); }
    w_total = done;
    g_warm_state = 2;
    return 0;
}

static DWORD WINAPI warm_thread(void*)
{
    warm_run();
    g_warm_state = 2;
    if (ID3D11Device* d = g_real_dev) { g_real_dev = nullptr; d->Release(); }   // don't keep MCC's device alive
    return 0;
}

#include "precache_block.inc"
#include "hitch2_block.inc"

// GPU utilisation from the NVIDIA driver (NVML) - nothing on other GPUs
typedef int (*nvml_init_t)();
typedef int (*nvml_handle_t)(unsigned, void**);
struct nvml_util { unsigned gpu, memory; };
typedef int (*nvml_util_t)(void*, nvml_util*);

// every 10 s (while Halo 2 Anniversary is rendering) one line: fps, GPU busy %, how the frame waited
static DWORD WINAPI stats_thread(void*)
{
    HMODULE nv = LoadLibraryW(L"nvml.dll");
    if (!nv) nv = LoadLibraryW(L"C:\\Program Files\\NVIDIA Corporation\\NVSMI\\nvml.dll");
    nvml_util_t util = nullptr; void* gpu = nullptr;
    if (nv) {
        auto init = (nvml_init_t)GetProcAddress(nv, "nvmlInit_v2");
        auto byidx = (nvml_handle_t)GetProcAddress(nv, "nvmlDeviceGetHandleByIndex_v2");
        util = (nvml_util_t)GetProcAddress(nv, "nvmlDeviceGetUtilizationRates");
        if (!init || !byidx || !util || init() != 0 || byidx(0, &gpu) != 0) util = nullptr;
    }
    uint64_t last = qpc(); double gsum = 0; int gn = 0;
    for (;;) {
        Sleep(500);
        if (g_cap_dump) { dump_capture(); g_cap_dump = false; }
        if (util) { nvml_util u; if (util(gpu, &u) == 0) { gsum += u.gpu; gn++; } }
        uint64_t now = qpc();
        if (now - last < ms2tk(10000)) continue;
        double secs = tk2ms(now - last) / 1000.0; last = now;
        uint32_t fr = st_frames.exchange(0), w = st_waits.exchange(0), r = st_released.exchange(0), d = st_deferred.exchange(0), l = st_late.exchange(0), q = st_queries.exchange(0);
        uint64_t wu = st_wait_us.exchange(0), wm = st_wait_max_us.exchange(0), lu = st_late_us.exchange(0), lm = st_late_max_us.exchange(0);
        double g = gn ? gsum / gn : -1; gsum = 0; gn = 0;
        // pacing summary (works with Classic graphics too)
        char pline[300] = "";
        {
            uint32_t en = st_err_n.exchange(0), pc = st_paced.exchange(0), uc = st_unpaced.exchange(0), sy = st_synced.exchange(0);
            uint64_t er = st_err_raw_sq.exchange(0), ef = st_err_fed_sq.exchange(0), sw = st_sync_wait_us.exchange(0);
            if (en) {
                char sb[96] = "";
                if (sy) snprintf(sb, sizeof(sb), ", frame start held on %.0f%% of frames (avg %.2f ms)", 100.0 * sy / std::max(1u, pc + uc), double(sw) / sy / 1000.0);
                snprintf(pline, sizeof(pline), "pacing %d: game time vs display error %.2f ms rms (game's own timing: %.2f ms), %.0f%% of frames paced%s",
                         g_enabled ? g_pacing.load() : 0, std::sqrt(double(ef) / en) / 1000.0, std::sqrt(double(er) / en) / 1000.0,
                         100.0 * pc / std::max(1u, pc + uc), sb);
            }
        }
        {
            uint32_t n = gs_n.exchange(0), sl = gs_slow.exchange(0), kn = gs_known.exchange(0); uint64_t us = gs_us.exchange(0), mx = gs_max_us.exchange(0);
            uint32_t hits = sc_hits.exchange(0), learned = sc_learned_new.exchange(0);
            char pc[120] = "";
            if (hits || learned) snprintf(pc, sizeof(pc), "; precache: %u handed out ready-made, %u new ones learned", hits, learned);
            if (n || hits) logf("shaders: game created %u (%u took over 8 ms, avg %.2f ms, max %.1f ms; %u were in the warmed set)%s%s", n, sl, n ? double(us) / n / 1000.0 : 0.0, mx / 1000.0, kn,
                                pc, g_warm_state == 1 ? " - warm-up still running" : "");
        }
        if (g_hitch_cfg) {
            uint32_t hn = st_hitches.exchange(0); uint64_t hm = st_hitch_max_us.exchange(0);
            if (hn) logf("hitches: %u in the last 10 s (worst %.1f ms) - details in H2AStutterFix_hitches.csv", hn, hm / 1000.0);
        }
        if (!fr) { if (pline[0]) logf("%s", pline); continue; }      // not in an Anniversary-graphics level
        char gb[24]; if (g >= 0) snprintf(gb, sizeof(gb), "%.0f%%", g); else snprintf(gb, sizeof(gb), "n/a");
        char how[200];
        if (!g_enabled) snprintf(how, sizeof(how), "fix OFF (stock)");
        else if (d) snprintf(how, sizeof(how), "mode 3: no mid-frame GPU wait, %.0f occlusion queries/frame read a frame late; GPU still behind on %u frames (avg %.2f ms, max %.2f ms)",
                             double(q) / d, l, l ? double(lu) / l / 1000.0 : 0.0, double(lm) / 1000.0);
        else snprintf(how, sizeof(how), "mode 1: waited for the GPU on %.0f%% of frames, avg %.2f ms (max %.1f ms), engine lock released on %u",
                      100.0 * w / fr, w ? double(wu) / w / 1000.0 : 0.0, double(wm) / 1000.0, r);
        // frame-time summary: 1% low (99th percentile frame time), worst frame, frames over 33 ms
        uint32_t h[FT_BINS + 1]; uint64_t tot = 0;
        for (int i = 0; i <= FT_BINS; i++) { h[i] = st_ft[i].exchange(0); tot += h[i]; }
        uint64_t ftmax = st_ft_max_us.exchange(0); uint32_t pauses = st_ft_pauses.exchange(0);
        uint64_t acc = 0; int p99 = FT_BINS; uint32_t over33 = 0;
        for (int i = 0; i <= FT_BINS; i++) { acc += h[i]; if (acc * 100 >= tot * 99) { p99 = i; break; } }
        for (int i = 33 * 4; i <= FT_BINS; i++) over33 += h[i];
        double p99ms = (p99 + 1) * 0.25;
        char ft[160];
        snprintf(ft, sizeof(ft), "1%% low %.0f fps, worst frame %.1f ms, %u frames over 33 ms%s", tot ? 1000.0 / p99ms : 0.0, ftmax / 1000.0, over33,
                 pauses ? " (+ rendering paused - load/cutscene)" : "");
        logf("perf: %.1f fps (%s) | GPU busy %s | %s", fr / secs, ft, gb, how);
        if (pline[0]) logf("%s", pline);
    }
    return 0;
}

static void poll_keys()
{
    static bool t_prev = false, m_prev = false;
    if (g_toggle_key) {
        bool down = (GetAsyncKeyState(g_toggle_key) & 0x8000) != 0;
        if (down && !t_prev) { g_enabled = !g_enabled; logf("fix %s", g_enabled ? "ON" : "OFF"); }
        t_prev = down;
    }
    if (g_mode_key) {
        bool down = (GetAsyncKeyState(g_mode_key) & 0x8000) != 0;
        if (down && !m_prev) {
            int m = g_mode == 3 ? 1 : 3;
            if (m == 3 && !g_occ_ok) logf("mode 3 is not available on this build - staying in mode 1");
            else { g_mode = m; logf("mode %d", m); }
        }
        m_prev = down;
    }
}

// ------------------------------------------------------------------------------------------
// the GPU wait after the main pass (halo2+0x2E0233)
typedef void (*gpu_wait_fn)(void*, int);

static void hk_gpu_wait(void* self, int idx)
{
    poll_keys();
    g_last_game_frame = qpc();
    ht_mark(2 /*R_RENDER*/);
    st_frames.fetch_add(1, std::memory_order_relaxed);
    record_frame_time();
    g_frame++;
    gpu_wait_fn orig = (gpu_wait_fn)((*(void***)self)[0x178 / 8]);
    if (!g_enabled || !g_lock_cs) { orig(self, idx); return; }
    if (g_mode == 3 && g_occ_ok) return;                    // results are read a frame later instead - nothing to wait for
    ID3D11DeviceContext* ctx = *(ID3D11DeviceContext**)((uint8_t*)self + W_CTX);
    ID3D11Asynchronous* q = (idx >= 0 && idx < 10) ? *(ID3D11Asynchronous**)((uint8_t*)self + W_EVQ + idx * 8) : nullptr;
    if (!ctx || !q) { orig(self, idx); return; }
    bool rel = false;
    double ms = wait_query(ctx, q, &rel, 250.0);
    st_waits.fetch_add(1, std::memory_order_relaxed);
    if (rel) st_released.fetch_add(1, std::memory_order_relaxed);
    st_wait_us.fetch_add((uint64_t)(ms * 1000.0), std::memory_order_relaxed);
    atomic_max(st_wait_max_us, (uint64_t)(ms * 1000.0));
}

// ------------------------------------------------------------------------------------------
// deferred occlusion readback (mode 3)
struct OccState { void* w; void** q; uint64_t* tags; int n; int hi; uint32_t frame; };
constexpr int MAXW = 64;
static OccState g_occ[MAXW];
static SRWLOCK g_occ_lock = SRWLOCK_INIT;

static OccState* occ_find(void* w, bool create)
{
    AcquireSRWLockShared(&g_occ_lock);
    for (auto& s : g_occ) if (s.w == w) { ReleaseSRWLockShared(&g_occ_lock); return &s; }
    ReleaseSRWLockShared(&g_occ_lock);
    if (!create) return nullptr;
    AcquireSRWLockExclusive(&g_occ_lock);
    OccState* r = nullptr;
    for (auto& s : g_occ) if (s.w == w) { r = &s; break; }
    if (!r) for (auto& s : g_occ) if (!s.w) {
        if (!s.q) {
            uint8_t* mem = (uint8_t*)VirtualAlloc(nullptr, (size_t)OQ_MAX * 16, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            if (!mem) break;
            s.q = (void**)mem; s.tags = (uint64_t*)(mem + (size_t)OQ_MAX * 8);
        }
        s.n = 0; s.hi = 0; s.frame = 0; s.w = w; r = &s;
        break;
    }
    ReleaseSRWLockExclusive(&g_occ_lock);
    return r;
}

// release the queries we are holding for wrapper w (called before the engine releases/forgets its own)
static void occ_drop(void* w)
{
    AcquireSRWLockExclusive(&g_occ_lock);
    for (auto& s : g_occ) if (s.w == w) {
        for (int i = 0; i < s.hi; i++) if (s.q[i]) { ((IUnknown*)s.q[i])->Release(); s.q[i] = nullptr; }
        s.n = 0; s.hi = 0; s.w = nullptr;
    }
    ReleaseSRWLockExclusive(&g_occ_lock);
}

static void occ_forget_all()   // halo2.dll was unloaded/reloaded: its wrappers are gone (objects are leaked, not touched)
{
    AcquireSRWLockExclusive(&g_occ_lock);
    for (auto& s : g_occ) { if (s.q) memset(s.q, 0, (size_t)OQ_MAX * 16); s.n = 0; s.hi = 0; s.w = nullptr; }
    ReleaseSRWLockExclusive(&g_occ_lock);
}

typedef void (*readback_fn)(void* w, void* imm, void* table);
typedef uint64_t (*fn4_t)(void*, uint64_t, uint64_t, uint64_t);
static readback_fn o_readback = nullptr;
static fn4_t o_release = nullptr, o_reinit = nullptr;

static void hk_readback(void* w, void* imm, void* table)
{
    bool defer = g_enabled && g_mode == 3 && g_occ_ok;
    OccState* s = occ_find(w, defer);
    if (!defer || !s) {                       // same-frame readback (stock behaviour / mode 1)
        if (s) s->n = 0;                      // anything still parked from mode 3 is stale now
        o_readback(w, imm, table);
        return;
    }
    uint8_t* W = (uint8_t*)w;
    void** wq = (void**)(W + W_OQ);
    uint64_t* wt = (uint64_t*)(W + W_OTAG);
    volatile int32_t* wc = (volatile int32_t*)(W + W_OCOUNT);
    int cur = *wc; if (cur < 0) cur = 0; if (cur > OQ_MAX) cur = OQ_MAX;
    int prev = (g_frame - s->frame <= 2) ? s->n : 0;   // parked results older than a couple of frames are useless: drop them
    // park this frame's queries (objects + tags) and put last frame's back in the engine's slots
    int m = std::max(cur, prev);
    for (int i = 0; i < m; i++) {
        void* tq = wq[i]; wq[i] = s->q[i]; s->q[i] = tq;
        uint64_t tg = wt[i]; wt[i] = s->tags[i]; s->tags[i] = tg;
    }
    if (m > s->hi) s->hi = m;
    s->n = cur; s->frame = g_frame;
    *wc = prev;
    if (prev > 0) {
        // the last query of the set ends last on the GPU: once it's done, the whole set is
        ID3D11DeviceContext* ctx = *(ID3D11DeviceContext**)((uint8_t*)imm + W_CTX);
        ID3D11Asynchronous* last = nullptr;
        for (int i = prev - 1; i >= 0 && !last; i--) last = (ID3D11Asynchronous*)wq[i];
        if (ctx && last && ctx->GetData(last, nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_FALSE) {
            // immediate-context queries: wait as long as needed (bounded); queries recorded on deferred
            // contexts only get a short wait - their command lists have long since executed by now anyway
            bool rel = false;
            double ms = wait_query(ctx, last, &rel, w == imm ? 100.0 : 10.0);
            uint64_t us = (uint64_t)(ms * 1000.0);
            st_late.fetch_add(1, std::memory_order_relaxed);
            st_late_us.fetch_add(us, std::memory_order_relaxed);
            atomic_max(st_late_max_us, us);
        }
        st_queries.fetch_add((uint32_t)prev, std::memory_order_relaxed);
    }
    if (w == imm) st_deferred.fetch_add(1, std::memory_order_relaxed);
    o_readback(w, imm, table);                // engine code reads last frame's queries and stores the results
}

static uint64_t hk_release(void* w, uint64_t a, uint64_t b, uint64_t c) { occ_drop(w); return o_release(w, a, b, c); }
static uint64_t hk_reinit(void* w, uint64_t a, uint64_t b, uint64_t c)  { occ_drop(w); return o_reinit(w, a, b, c); }

// ------------------------------------------------------------------------------------------
// patching
static uint8_t* rip_abs(uint8_t* base, uint32_t ins, const uint8_t* prefix, int plen, int disp_at, int len)
{
    if (memcmp(base + ins, prefix, plen)) return nullptr;
    return base + ins + len + *(int32_t*)(base + ins + disp_at);
}

static uint8_t* alloc_near(uint8_t* base)
{
    SYSTEM_INFO si; GetSystemInfo(&si);
    uintptr_t gran = si.dwAllocationGranularity;
    for (uintptr_t d = 0x1000000; d < 0x70000000; d += gran)
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            uintptr_t a = ((uintptr_t)base + sgn * (intptr_t)d) & ~(gran - 1);
            if (void* p = VirtualAlloc((void*)a, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) return (uint8_t*)p;
        }
    return nullptr;
}

struct ByteCheck { uint32_t rva; uint8_t n; uint8_t b[8]; };
static bool check_bytes(uint8_t* base, const ByteCheck* c, size_t n)
{
    for (size_t i = 0; i < n; i++) if (memcmp(base + c[i].rva, c[i].b, c[i].n)) return false;
    return true;
}

static bool patch_ptr(void** slot, void* expect, void* val)
{
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    bool ok = InterlockedCompareExchangePointer(slot, val, expect) == expect;
    VirtualProtect(slot, sizeof(void*), old, &old);
    return ok;
}

// a patched halo2.dll instance can be swapped for a fresh copy at the same address (MCC unloads and reloads
// it when you leave a level and start another) - remember one of our patches to recognise that
static uint8_t* g_mark_addr = nullptr;
static uint8_t g_mark_bytes[16];
static bool patch_still_there()
{
    if (!g_mark_addr) return true;
    uint8_t cur[16]; SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), g_mark_addr, cur, 16, &got) || got != 16) return false;   // unmapped: not there
    return !memcmp(cur, g_mark_bytes, 16);
}

static bool install_wait_patch(uint8_t* base)
{
    static const uint8_t site_bytes[] = {0xff, 0x90, 0x78, 0x01, 0x00, 0x00};                 // call [rax+0x178]
    static const uint8_t pre_bytes[]  = {0x48, 0x8b, 0x01, 0xba, 0x04, 0x00, 0x00, 0x00};     // mov rax,[rcx]; mov edx,4
    static const uint8_t mov_eax[] = {0x8b, 0x05}, sub_m[] = {0x83, 0x2d}, lea_rcx[] = {0x48, 0x8d, 0x0d};
    static const ByteCheck wait_fn[] = {
        {0x105b30, 7, {0x48, 0x8b, 0x8b, 0x58, 0x0d, 0x00, 0x00}},   // mov rcx,[rbx+0xd58]   (context)
        {0x105b3a, 7, {0x48, 0x8b, 0x97, 0xb8, 0x0d, 0x00, 0x00}},   // mov rdx,[rdi+0xdb8]   (event queries)
        {0x105b4b, 6, {0xff, 0x90, 0xe8, 0x00, 0x00, 0x00}},         // call [rax+0xe8]       (GetData)
    };
    uint8_t* site = base + rva::gpu_wait_site;
    volatile int32_t* owner = (volatile int32_t*)rip_abs(base, rva::lock_owner_ins, mov_eax, 2, 2, 6);
    volatile int32_t* count = (volatile int32_t*)rip_abs(base, rva::lock_count_ins, sub_m, 2, 2, 7);
    CRITICAL_SECTION* cs = (CRITICAL_SECTION*)rip_abs(base, rva::lock_cs_ins, lea_rcx, 3, 3, 7);
    if (memcmp(site, site_bytes, 6) || memcmp(site - 8, pre_bytes, 8) || !owner || !count || !cs ||
        base[rva::lock_count_ins + 6] != 0x01 || (uint8_t*)count != (uint8_t*)owner - 4 || (uint8_t*)cs + 0x2c != (uint8_t*)count ||
        !check_bytes(base, wait_fn, sizeof(wait_fn) / sizeof(wait_fn[0]))) {
        logf("halo2.dll at %p is not the supported build (2025.08.16.178512.1) - not patching.", base);
        return false;
    }
    uint8_t* tramp = alloc_near(base);
    if (!tramp) { logf("could not allocate memory near halo2.dll - not patching."); return false; }
    tramp[0] = 0xFF; tramp[1] = 0x25; *(uint32_t*)(tramp + 2) = 0; *(void**)(tramp + 6) = (void*)&hk_gpu_wait;
    int64_t rel = (int64_t)(tramp - (site + 5));
    if (rel < INT32_MIN || rel > INT32_MAX) { logf("trampoline out of range - not patching."); return false; }

    g_lock_owner = owner; g_lock_count = count; g_lock_cs = cs;

    // replace the 6-byte indirect call with "call rel32; nop" in one atomic 16-byte write
    uint8_t* blk = (uint8_t*)((uintptr_t)site & ~(uintptr_t)15);
    if (site + 6 > blk + 16) { logf("patch site straddles 16 bytes - not patching."); return false; }
    DWORD old;
    VirtualProtect(blk, 16, PAGE_EXECUTE_READWRITE, &old);
    alignas(16) uint8_t cur[16], want[16];
    memcpy(cur, blk, 16); memcpy(want, cur, 16);
    size_t o = site - blk;
    want[o] = 0xE8; memcpy(want + o + 1, &rel, 4); want[o + 5] = 0x90;
    unsigned __int128 ev, wv; memcpy(&ev, cur, 16); memcpy(&wv, want, 16);
    bool ok = __sync_bool_compare_and_swap((volatile unsigned __int128*)blk, ev, wv);
    VirtualProtect(blk, 16, old, &old);
    FlushInstructionCache(GetCurrentProcess(), blk, 16);
    if (!ok) { g_lock_cs = nullptr; logf("patch write failed - not patching."); return false; }
    g_mark_addr = blk; memcpy(g_mark_bytes, want, 16);
    return true;
}

static bool install_occ_hooks(uint8_t* base)
{
    static const ByteCheck rb[] = {
        {0x10de70, 8, {0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57}},   // readback prologue
        {0x10de7c, 6, {0x8b, 0x81, 0x08, 0x0e, 0x04, 0x00}},               // mov eax,[rcx+0x40e08]   (query count)
        {0x10deac, 7, {0x49, 0x8d, 0x9f, 0x08, 0x0e, 0x00, 0x00}},         // lea rbx,[r15+0xe08]     (query slots)
        {0x10ded0, 7, {0x48, 0x8b, 0xab, 0x08, 0x00, 0x04, 0x00}},         // mov rbp,[rbx+0x40008]   (tags)
        {0x10deec, 7, {0x49, 0x8b, 0x8d, 0x58, 0x0d, 0x00, 0x00}},         // mov rcx,[r13+0xd58]     (immediate context)
        {0x10df18, 6, {0xff, 0x90, 0xe8, 0x00, 0x00, 0x00}},               // call [rax+0xe8]         (GetData)
        {0x10dd70, 8, {0x48, 0x83, 0xbf, 0x08, 0x0e, 0x00, 0x00, 0x00}},   // Begin: cmp [rdi+0xe08],0
        {0x10de10, 7, {0x4c, 0x63, 0x87, 0x08, 0x0e, 0x04, 0x00}},         // End:   movsxd r8,[rdi+0x40e08]
        {0x10de17, 7, {0x48, 0x8d, 0x97, 0x10, 0x0e, 0x04, 0x00}},         // End:   lea rdx,[rdi+0x40e10]
        {0xf5985, 6, {0xff, 0x90, 0xa0, 0x01, 0x00, 0x00}},                // readback calls (followed by reset)
        {0xf59c5, 6, {0xff, 0x90, 0xa0, 0x01, 0x00, 0x00}},
        {0x104120, 5, {0x48, 0x89, 0x5c, 0x24, 0x08}},
        {0x1043b0, 6, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20}},
    };
    if (!check_bytes(base, rb, sizeof(rb) / sizeof(rb[0]))) { logf("occlusion readback code differs - mode 3 unavailable, using mode 1."); return false; }
    void** vt = (void**)(base + rva::wrapper_vtable);
    if (vt[2] != base + rva::fn_release || vt[4] != base + rva::fn_reinit || vt[52] != base + rva::fn_readback) {
        logf("wrapper vtable differs - mode 3 unavailable, using mode 1."); return false;
    }
    o_release = (fn4_t)(base + rva::fn_release);
    o_reinit = (fn4_t)(base + rva::fn_reinit);
    o_readback = (readback_fn)(base + rva::fn_readback);
    occ_forget_all();
    if (!patch_ptr(&vt[2], base + rva::fn_release, (void*)&hk_release) ||
        !patch_ptr(&vt[4], base + rva::fn_reinit, (void*)&hk_reinit) ||
        !patch_ptr(&vt[52], base + rva::fn_readback, (void*)&hk_readback)) {
        logf("vtable patch failed - mode 3 unavailable, using mode 1.");
        return false;
    }
    return true;
}

static void install(uint8_t* base)
{
    g_occ_ok = false;
    if (!install_wait_patch(base)) return;
    g_occ_ok = install_occ_hooks(base);
    if (!g_occ_ok && g_mode == 3) g_mode = 1;
    bool paced = install_pacing(base);
    sc_on_install(base);
    ht_install(base);
    static const uint8_t movzx_eax[] = {0x0f, 0xb6, 0x05};                             // halo2+0x38500: movzx eax, byte [paused]; ret
    if (base[0x38507] == 0xc3) g_paused_flag = (volatile uint8_t*)rip_abs(base, 0x38500, movzx_eax, 3, 3, 7);
    logf("patched halo2.dll at %p (fix %s, mode %d%s, pacing %d%s, keys: toggle %d, mode %d, pacing %d, capture %d)", base, g_enabled ? "ON" : "OFF", g_mode.load(),
         g_occ_ok ? "" : " - mode 3 unavailable", g_pacing.load(), paced ? "" : " - unavailable", g_toggle_key, g_mode_key, g_pacing_key, g_capture_key);
}

// halo2.dll load / unload, straight from the loader (runs under the loader lock: only flags here).
// On unload every pointer into halo2.dll's memory is dropped at once, before the module goes away.
struct LdrUStr { USHORT Length, MaximumLength; PWSTR Buffer; };
struct LdrNotifData { ULONG Flags; const LdrUStr* FullDllName; const LdrUStr* BaseDllName; PVOID DllBase; ULONG SizeOfImage; };
typedef VOID (CALLBACK* LdrNotifFn)(ULONG reason, const LdrNotifData* data, PVOID ctx);
typedef LONG (NTAPI* LdrRegisterDllNotification_t)(ULONG flags, LdrNotifFn fn, PVOID ctx, PVOID* cookie);
static std::atomic<uint32_t> g_h2_gen{0};
static VOID CALLBACK on_dll_notification(ULONG reason, const LdrNotifData* d, PVOID)
{
    if (!d || !d->BaseDllName || !d->BaseDllName->Buffer || d->BaseDllName->Length != 9 * sizeof(wchar_t)) return;
    static const wchar_t want[] = L"halo2.dll";
    for (int i = 0; i < 9; i++) { wchar_t c = d->BaseDllName->Buffer[i]; if (c >= L'A' && c <= L'Z') c += 32; if (c != want[i]) return; }
    if (reason == 2) {                                  // LDR_DLL_NOTIFICATION_REASON_UNLOADED
        g_occ_ok = false; g_lock_cs = nullptr; g_paused_flag = nullptr; g_h2base = nullptr; g_h2_dev = nullptr; g_mark_addr = nullptr;
    }
    g_h2_gen.fetch_add(1);
}

static DWORD WINAPI watcher(void*)
{
    HMODULE patched = nullptr, seen = nullptr; int stable = 0;
    uint32_t gen_seen = g_h2_gen.load();
    bool notif = false;
    if (auto reg = (LdrRegisterDllNotification_t)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "LdrRegisterDllNotification")) {
        PVOID cookie = nullptr;
        notif = reg(0, on_dll_notification, nullptr, &cookie) >= 0;
    }
    if (!notif) logf("loader notifications unavailable - watching halo2.dll by polling only");
    int polls = 0;
    // the shader files live next to MCC\Binaries\Win64: <install>\halo2\prebuild\shaders_2_cache\prebuild
    {
        wchar_t root[MAX_PATH]; wcscpy(root, g_dir);
        for (int i = 0; i < 3; i++) if (wchar_t* sl = wcsrchr(root, L'\\')) *sl = 0;
        wchar_t d[MAX_PATH]; swprintf(d, MAX_PATH, L"%ls\\halo2\\prebuild\\shaders_2_cache\\prebuild", root);
        if (GetFileAttributesW(d) != INVALID_FILE_ATTRIBUTES) wcscpy(g_shader_dir, d);
    }
    uint64_t t_start = qpc();
    bool early_tried = false;
    for (;;) {
        Sleep(50);
        // pick up MCC's device in the main menu already (20 s after startup, once its graphics are up), so the
        // shader warm-up can run before you load a level
        if (!early_tried && !g_present_hooked && g_warm_cfg_ini && g_warm_state == 0 && qpc() - t_start > ms2tk(20000) &&
            GetModuleHandleW(L"d3d11.dll") && GetModuleHandleW(L"dxgi.dll")) {
            early_tried = true;
            hook_present();
            if (g_present_hooked && !g_real_dev) g_want_dev = true;
        }
        // a new halo2.dll instance (also one loaded at the same address as the last one): start over
        uint32_t gen = g_h2_gen.load();
        bool by_loader = gen != gen_seen;
        bool swapped = by_loader || (patched && ++polls % 20 == 0 && !patch_still_there());
        if (swapped) {
            gen_seen = gen;
            if (patched) {
                logf("halo2.dll was unloaded%s - waiting to patch the next one", by_loader ? "" : " (noticed by its patch being gone)");
                patched = nullptr; g_occ_ok = false; g_lock_cs = nullptr; g_paused_flag = nullptr; g_mark_addr = nullptr; sc_on_unload();
            }
            seen = nullptr; stable = 0;
        }
        HMODULE h = GetModuleHandleW(L"halo2.dll");
        if (h != seen) { seen = h; stable = 0; if (!h && patched) { patched = nullptr; g_occ_ok = false; g_lock_cs = nullptr; g_paused_flag = nullptr; g_mark_addr = nullptr; sc_on_unload(); } continue; }
        if (h && h != patched && ++stable >= 6) {
            if (!g_present_hooked) hook_present();           // same point the earlier trace builds hooked it (MCC's device exists by now)
            install((uint8_t*)h); patched = h;
            wchar_t mp[MAX_PATH];
            if (GetModuleFileNameW(h, mp, MAX_PATH)) {
                if (wchar_t* sl = wcsrchr(mp, L'\\')) *sl = 0;
                swprintf(g_shader_dir, MAX_PATH, L"%ls\\prebuild\\shaders_2_cache\\prebuild", mp);
            }
            if (g_present_hooked && !g_real_dev) g_want_dev = true;
        }
        if (patched) sc_tick();
        if (g_real_dev && g_warm_state == 0 && g_shader_dir[0]) {   // device picked up by the present hook
            g_warm_state = 1;
            if (g_warm_cfg_ini == 0) { g_warm_create = false; logf("shader warm-up: off (WarmShaders=0) - indexing only"); }
            if (HANDLE wt = CreateThread(nullptr, 0, warm_thread, nullptr, 0, nullptr)) CloseHandle(wt); else g_warm_state = 2;
        }
    }
    return 0;
}

extern "C" BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        load_real_version();
        GetModuleFileNameW(inst, g_dir, MAX_PATH);
        if (wchar_t* s = wcsrchr(g_dir, L'\\')) *s = 0;
        InitializeCriticalSection(&g_log_cs);
        QueryPerformanceFrequency(&s_qpf);
        load_config();
        logf("H2A Stutter Fix 1.4.1 loaded");
        g_wseen = new std::unordered_set<uint64_t>(); g_wseen->reserve(65536);
        g_wloc = new std::unordered_map<uint64_t, ShLoc>(); g_wloc->reserve(65536);
        if (g_sc_cfg) sc_load_list();
        g_cap = (PaceRec*)VirtualAlloc(nullptr, sizeof(PaceRec) * CAP_MAX, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (HANDLE th = CreateThread(nullptr, 0, watcher, nullptr, 0, nullptr)) CloseHandle(th);
        if (g_log_on && g_stats_on) if (HANDLE th = CreateThread(nullptr, 0, stats_thread, nullptr, 0, nullptr)) CloseHandle(th);
    }
    return TRUE;
}
#include "precache_test.inc"

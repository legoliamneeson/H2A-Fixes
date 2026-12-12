/*
 * mss64 spatial tweak proxy for Miles Sound System 9.3f (Halo 2 MCC)
 *
 * Install: rename the game's mss64.dll -> mss64_orig.dll, drop this mss64.dll
 * and mss64_tweaks.ini next to it. Every export not hooked here is forwarded
 * straight to mss64_orig.dll by the export table (see mss64.def).
 *
 * Hooked calls are logged (first N per function) to mss64_tweaks.log, and a
 * call-count summary is written when the driver closes / the game exits, so
 * you can see exactly which Miles features Halo 2 drives.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

typedef int            S32;
typedef unsigned int   U32;
typedef float          F32;
typedef long long      SINTa;
typedef void          *HDIGDRIVER;
typedef void          *HSAMPLE;

/* Miles constants (mss.h 9.3) */
#define DIG_MIXER_CHANNELS          3
#define DIG_ENABLE_RESAMPLE_FILTER  4
#define DIG_RESAMPLING_TOLERANCE    5
#define DIG_LEVEL_RAMP_SAMPLES      9

#define MSS_MC_MONO                 1
#define MSS_MC_STEREO               2
#define MSS_MC_USE_SYSTEM_CONFIG    0x10
#define MSS_MC_HEADPHONES           0x20
#define MSS_MC_40_DISCRETE          0x50
#define MSS_MC_51_DISCRETE          0x60
#define MSS_MC_71_DISCRETE          0x80

/* ------------------------------------------------------------------ */
/* config                                                              */
/* ------------------------------------------------------------------ */
static struct {
    int   enabled;
    int   speaker_layout;        /* 0 = game's choice, else MSS_MC_* */
    int   output_rate;           /* 0 = game's choice */
    float speaker_falloff_power; /* 0 = Miles/game default */
    float rolloff_scale;
    float min_distance_scale;
    float max_distance_scale;
    float min_spread;
    float pan_width;
    float master_reverb_wet_scale;
    float sample_reverb_wet_scale;
    float reverb_decay_scale;
    int   room_type;             /* -1 = game */
    int   limiter;               /* -1 = game, 0 = force off, 1 = force on */
    int   mixer_channels;        /* 0 = game */
    int   level_ramp_samples;    /* 0 = game */
    int   resampling_tolerance;  /* -1 = game */
    int   log_enabled;
    int   log_limit;
} cfg;

static char g_dir[MAX_PATH];
static char g_ini[MAX_PATH];
static char g_log[MAX_PATH];
static HMODULE g_orig;
static CRITICAL_SECTION g_lock;
static HANDLE g_logfile = INVALID_HANDLE_VALUE;

static float ini_float(const char *sec, const char *key, float def)
{
    char buf[64];
    GetPrivateProfileStringA(sec, key, "", buf, sizeof(buf), g_ini);
    if (!buf[0]) return def;
    char *end; double v = strtod(buf, &end);
    return (end == buf) ? def : (float)v;
}

static int ini_int(const char *sec, const char *key, int def)
{
    char buf[64];
    GetPrivateProfileStringA(sec, key, "", buf, sizeof(buf), g_ini);
    if (!buf[0]) return def;
    char *end; long v = strtol(buf, &end, 0);
    return (end == buf) ? def : (int)v;
}

static int parse_layout(const char *s)
{
    if (!s[0] || !_stricmp(s, "game"))       return 0;
    if (!_stricmp(s, "system"))              return MSS_MC_USE_SYSTEM_CONFIG;
    if (!_stricmp(s, "mono"))                return MSS_MC_MONO;
    if (!_stricmp(s, "stereo"))              return MSS_MC_STEREO;
    if (!_stricmp(s, "headphones"))          return MSS_MC_HEADPHONES;
    if (!_stricmp(s, "quad") || !_stricmp(s, "4.0")) return MSS_MC_40_DISCRETE;
    if (!_stricmp(s, "5.1"))                 return MSS_MC_51_DISCRETE;
    if (!_stricmp(s, "7.1"))                 return MSS_MC_71_DISCRETE;
    return (int)strtol(s, NULL, 0);
}

static int parse_tristate(const char *s)
{
    if (!_stricmp(s, "off") || !strcmp(s, "0")) return 0;
    if (!_stricmp(s, "on")  || !strcmp(s, "1")) return 1;
    return -1;
}

static void load_config(void)
{
    char buf[64];
    cfg.enabled                 = ini_int  ("General", "Enabled", 1);
    cfg.log_enabled             = ini_int  ("General", "Log", 1);
    cfg.log_limit               = ini_int  ("General", "LogLimitPerFunction", 24);

    GetPrivateProfileStringA("Output", "SpeakerLayout", "game", buf, sizeof(buf), g_ini);
    cfg.speaker_layout          = parse_layout(buf);
    cfg.output_rate             = ini_int  ("Output", "OutputRate", 0);
    cfg.speaker_falloff_power   = ini_float("Output", "SpeakerFalloffPower", 0.0f);

    cfg.rolloff_scale           = ini_float("Spatial", "RolloffScale", 1.0f);
    cfg.min_distance_scale      = ini_float("Spatial", "MinDistanceScale", 1.0f);
    cfg.max_distance_scale      = ini_float("Spatial", "MaxDistanceScale", 1.0f);
    cfg.min_spread              = ini_float("Spatial", "MinSpread", 0.0f);
    cfg.pan_width               = ini_float("Spatial", "PanWidth", 1.0f);

    cfg.master_reverb_wet_scale = ini_float("Reverb", "MasterWetScale", 1.0f);
    cfg.sample_reverb_wet_scale = ini_float("Reverb", "SampleWetScale", 1.0f);
    cfg.reverb_decay_scale      = ini_float("Reverb", "DecayScale", 1.0f);
    cfg.room_type               = ini_int  ("Reverb", "RoomType", -1);

    GetPrivateProfileStringA("Mixer", "Limiter", "game", buf, sizeof(buf), g_ini);
    cfg.limiter                 = parse_tristate(buf);
    cfg.mixer_channels          = ini_int  ("Mixer", "MixerChannels", 0);
    cfg.level_ramp_samples      = ini_int  ("Mixer", "LevelRampSamples", 0);
    cfg.resampling_tolerance    = ini_int  ("Mixer", "ResamplingTolerance", -1);

    if (!cfg.enabled) {
        /* pass-through: keep logging, neutralise every tweak */
        cfg.speaker_layout = 0; cfg.output_rate = 0; cfg.speaker_falloff_power = 0;
        cfg.rolloff_scale = cfg.min_distance_scale = cfg.max_distance_scale = 1.0f;
        cfg.min_spread = 0; cfg.pan_width = 1.0f;
        cfg.master_reverb_wet_scale = cfg.sample_reverb_wet_scale = cfg.reverb_decay_scale = 1.0f;
        cfg.room_type = -1; cfg.limiter = -1;
        cfg.mixer_channels = 0; cfg.level_ramp_samples = 0; cfg.resampling_tolerance = -1;
    }
}

/* ------------------------------------------------------------------ */
/* logging                                                             */
/* ------------------------------------------------------------------ */
static void logf_raw(const char *fmt, ...)
{
    if (!cfg.log_enabled) return;
    char buf[1024];
    SYSTEMTIME t; GetLocalTime(&t);
    int n = _snprintf(buf, sizeof(buf), "[%02d:%02d:%02d.%03d] ",
                      t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list ap; va_start(ap, fmt);
    int m = _vsnprintf(buf + n, sizeof(buf) - n - 3, fmt, ap);
    va_end(ap);
    if (m < 0) m = (int)strlen(buf + n);
    n += m;
    buf[n++] = '\r'; buf[n++] = '\n';
    EnterCriticalSection(&g_lock);
    if (g_logfile == INVALID_HANDLE_VALUE)
        g_logfile = CreateFileA(g_log, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                                CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_logfile != INVALID_HANDLE_VALUE) {
        DWORD w; WriteFile(g_logfile, buf, (DWORD)n, &w, NULL);
        FlushFileBuffers(g_logfile);
    }
    LeaveCriticalSection(&g_lock);
}

enum {
    C_set_preference, C_open, C_close, C_rolloff, C_distances, C_spread, C_is3d, C_pos3d,
    C_vol_pan, C_51_pan, C_vol_levels, C_51_levels, C_chan_levels, C_spk_scale,
    C_mreverb, C_mreverb_levels, C_sreverb, C_room, C_limiter, C_bus_limiter,
    C_alloc, C_alloc_fail, C_spk_cfg, C_compressor, C_alloc_bus, C_master_vol,
    C_startup, C_shutdown, C_redist,
    C_COUNT
};
static const char *c_names[C_COUNT] = {
    "AIL_set_preference", "AIL_open_digital_driver", "AIL_close_digital_driver",
    "AIL_set_3D_rolloff_factor", "AIL_set_sample_3D_distances", "AIL_set_sample_3D_spread",
    "AIL_set_sample_is_3D", "AIL_set_sample_3D_position", "AIL_set_sample_volume_pan",
    "AIL_set_sample_51_volume_pan", "AIL_set_sample_volume_levels",
    "AIL_set_sample_51_volume_levels", "AIL_set_sample_channel_levels",
    "AIL_set_sample_speaker_scale_factors", "AIL_set_digital_master_reverb",
    "AIL_set_digital_master_reverb_levels", "AIL_set_sample_reverb_levels",
    "AIL_set_room_type", "AIL_enable_limiter", "AIL_bus_enable_limiter",
    "AIL_allocate_sample_handle", "AIL_allocate_sample_handle (FAILED)",
    "AIL_set_speaker_configuration", "AIL_install_bus_compressor", "AIL_allocate_bus",
    "AIL_set_digital_master_volume_level",
    "AIL_startup", "AIL_shutdown", "AIL_set_redist_directory"
};
static volatile LONG c_count[C_COUNT];
static volatile LONG g_last_call = -1;

/* returns 1 if this call should be logged in detail */
static int tick(int id)
{
    g_last_call = id;
    LONG n = InterlockedIncrement(&c_count[id]);
    return cfg.log_enabled && n <= cfg.log_limit;
}

/* ------------------------------------------------------------------ */
/* crash logger: records fatal exceptions with module+offset           */
/* ------------------------------------------------------------------ */
static volatile LONG g_crash_logs;

static void crash_write(const char *fmt, ...)
{
    /* no locking: may run while another thread holds g_lock */
    char buf[768];
    va_list ap; va_start(ap, fmt);
    int n = _vsnprintf(buf, sizeof(buf) - 3, fmt, ap);
    va_end(ap);
    if (n < 0) n = (int)strlen(buf);
    buf[n++] = '\r'; buf[n++] = '\n';
    HANDLE h = g_logfile;
    if (h == INVALID_HANDLE_VALUE)
        h = CreateFileA(g_log, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD w; WriteFile(h, buf, (DWORD)n, &w, NULL); FlushFileBuffers(h);
        if (h != g_logfile) CloseHandle(h);
    }
}

static void describe_addr(void *addr, char *out, size_t len)
{
    HMODULE mod = NULL; char path[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)addr, &mod) && mod) {
        GetModuleFileNameA(mod, path, MAX_PATH);
        const char *base = strrchr(path, '\\');
        _snprintf(out, len, "%s+0x%I64X", base ? base + 1 : path,
                  (unsigned long long)((char *)addr - (char *)mod));
    } else {
        _snprintf(out, len, "%p (no module)", addr);
    }
}

static LONG CALLBACK crash_handler(PEXCEPTION_POINTERS ep)
{
    DWORD code = ep->ExceptionRecord->ExceptionCode;
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: case EXCEPTION_ILLEGAL_INSTRUCTION:
    case EXCEPTION_INT_DIVIDE_BY_ZERO: case EXCEPTION_STACK_OVERFLOW:
    case EXCEPTION_PRIV_INSTRUCTION: case 0xC0000409 /* fast fail / GS */:
    case 0xC0000374 /* heap corruption */: case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
        break;
    default:
        return EXCEPTION_CONTINUE_SEARCH;
    }
    if (InterlockedIncrement(&g_crash_logs) > 6) return EXCEPTION_CONTINUE_SEARCH;
    char where[MAX_PATH + 32];
    describe_addr(ep->ExceptionRecord->ExceptionAddress, where, sizeof(where));
    crash_write("!!!! EXCEPTION 0x%08lX at %s (thread %lu)", code, where, GetCurrentThreadId());
    if (code == EXCEPTION_ACCESS_VIOLATION && ep->ExceptionRecord->NumberParameters >= 2)
        crash_write("     %s address %p",
                    ep->ExceptionRecord->ExceptionInformation[0] == 0 ? "read" :
                    ep->ExceptionRecord->ExceptionInformation[0] == 1 ? "write" : "execute",
                    (void *)ep->ExceptionRecord->ExceptionInformation[1]);
    LONG last = g_last_call;
    crash_write("     last hooked Miles call: %s", last >= 0 ? c_names[last] : "(none yet)");
    /* return addresses on the stack: helps pin down the caller */
    ULONG_PTR *sp = (ULONG_PTR *)ep->ContextRecord->Rsp;
    int shown = 0;
    for (int i = 0; i < 256 && shown < 8; i++) {
        MEMORY_BASIC_INFORMATION mbi;
        ULONG_PTR v;
        if (IsBadReadPtr(sp + i, sizeof(v))) break;
        v = sp[i];
        if (v < 0x10000 || !VirtualQuery((void *)v, &mbi, sizeof(mbi))) continue;
        if (!(mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE))) continue;
        describe_addr((void *)v, where, sizeof(where));
        crash_write("     stack[%d] %s", i, where);
        shown++;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static volatile LONG g_summary_written;
static void write_summary(const char *why)
{
    logf_raw("---- call summary (%s) ----", why);
    for (int i = 0; i < C_COUNT; i++)
        if (c_count[i]) logf_raw("  %-40s %ld", c_names[i], c_count[i]);
    logf_raw("---- end summary ----");
}

/* ------------------------------------------------------------------ */
/* original function resolution                                        */
/* ------------------------------------------------------------------ */
static FARPROC orig(const char *name)
{
    if (!g_orig) {
        char path[MAX_PATH];
        _snprintf(path, sizeof(path), "%smss64_orig.dll", g_dir);
        g_orig = GetModuleHandleA("mss64_orig.dll");
        if (!g_orig) g_orig = LoadLibraryA(path);
        if (!g_orig) {
            logf_raw("FATAL: could not load %s (error %lu)", path, GetLastError());
            MessageBoxA(NULL, "mss64 proxy: mss64_orig.dll not found next to mss64.dll.\n"
                              "Rename the game's original mss64.dll to mss64_orig.dll.",
                        "mss64 proxy", MB_ICONERROR);
            ExitProcess(1);
        }
    }
    FARPROC p = GetProcAddress(g_orig, name);
    if (!p) logf_raw("FATAL: export %s missing from mss64_orig.dll", name);
    return p;
}

#define ORIG(ret, name, args) \
    typedef ret (*pfn_##name) args; \
    static pfn_##name o_##name; \
    if (!o_##name) o_##name = (pfn_##name)orig(#name);

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static const char *layout_name(int spec)
{
    switch (spec) {
    case 1: return "mono"; case 2: return "stereo";
    case 0x10: return "use-system-config"; case 0x20: return "headphones";
    case 0x30: return "dolby-surround-matrix"; case 0x40: return "srs-circle-surround";
    case 0x48: return "4.0-dts"; case 0x50: return "4.0"; case 0x58: return "5.1-dts";
    case 0x60: return "5.1"; case 0x70: return "6.1"; case 0x80: return "7.1";
    case 0x90: return "8.1"; case 0xA0: return "ds3d"; case 0xC0: return "eax2";
    case 0xD0: return "eax3"; case 0xE0: return "eax4";
    default: return "?";
    }
}

/* ------------------------------------------------------------------ */
/* driver-level hooks                                                  */
/* ------------------------------------------------------------------ */
static SINTa pref_override(U32 number, SINTa value)
{
    if (number == DIG_MIXER_CHANNELS && cfg.mixer_channels > 0 && value < cfg.mixer_channels)
        return cfg.mixer_channels;
    if (number == DIG_LEVEL_RAMP_SAMPLES && cfg.level_ramp_samples > 0)
        return cfg.level_ramp_samples;
    if (number == DIG_RESAMPLING_TOLERANCE && cfg.resampling_tolerance >= 0)
        return cfg.resampling_tolerance;
    return value;
}

SINTa Hook_AIL_set_preference(U32 number, SINTa value)
{
    ORIG(SINTa, AIL_set_preference, (U32, SINTa));
    SINTa v = pref_override(number, value);
    SINTa r = o_AIL_set_preference(number, v);
    if (tick(C_set_preference)) {
        if (v != value)
            logf_raw("AIL_set_preference(%u, %I64d) OVERRIDE -> %I64d (prev %I64d)", number, value, v, r);
        else
            logf_raw("AIL_set_preference(%u, %I64d) (prev %I64d)", number, value, r);
    }
    return r;
}

S32 Hook_AIL_startup(void)
{
    ORIG(S32, AIL_startup, (void));
    tick(C_startup);
    logf_raw("AIL_startup()");
    S32 r = o_AIL_startup();
    logf_raw("  -> %d", r);
    return r;
}

void Hook_AIL_shutdown(void)
{
    ORIG(void, AIL_shutdown, (void));
    tick(C_shutdown);
    logf_raw("AIL_shutdown()");
    o_AIL_shutdown();
}

char *Hook_AIL_set_redist_directory(const char *dir)
{
    ORIG(char *, AIL_set_redist_directory, (const char *));
    tick(C_redist);
    logf_raw("AIL_set_redist_directory(\"%s\")", dir ? dir : "(null)");
    char *r = o_AIL_set_redist_directory(dir);
    logf_raw("  -> \"%s\"", r ? r : "(null)");
    return r;
}

static void apply_driver_tweaks(HDIGDRIVER dig)
{
    ORIG(void *, AIL_speaker_configuration, (HDIGDRIVER, S32 *, S32 *, F32 *, S32 *));
    ORIG(void, AIL_set_speaker_configuration, (HDIGDRIVER, void *, S32, F32));
    ORIG(F32, AIL_3D_rolloff_factor, (HDIGDRIVER));
    ORIG(void, AIL_set_3D_rolloff_factor, (HDIGDRIVER, F32));
    ORIG(void, AIL_enable_limiter, (HDIGDRIVER, S32));

    S32 phys = 0, logical = 0, spec = 0; F32 falloff = 0;
    o_AIL_speaker_configuration(dig, &phys, &logical, &falloff, &spec);
    logf_raw("  driver ready: physical=%d logical=%d layout=0x%X (%s) falloff_power=%.3f",
             phys, logical, spec, layout_name(spec), falloff);

    if (cfg.speaker_falloff_power > 0.0f) {
        /* n_channels = 0 keeps Miles' speaker positions and only replaces the falloff power */
        o_AIL_set_speaker_configuration(dig, NULL, 0, cfg.speaker_falloff_power);
        o_AIL_speaker_configuration(dig, &phys, &logical, &falloff, &spec);
        logf_raw("  speaker falloff power -> %.3f", falloff);
    }
    if (cfg.rolloff_scale != 1.0f) {
        F32 base = o_AIL_3D_rolloff_factor(dig);
        o_AIL_set_3D_rolloff_factor(dig, base * cfg.rolloff_scale);
        logf_raw("  3D rolloff factor %.3f -> %.3f", base, base * cfg.rolloff_scale);
    }
    if (cfg.limiter >= 0) {
        o_AIL_enable_limiter(dig, cfg.limiter);
        logf_raw("  master limiter forced %s", cfg.limiter ? "ON" : "OFF");
    }
}

HDIGDRIVER Hook_AIL_open_digital_driver(U32 frequency, S32 bits, S32 channel, U32 flags)
{
    ORIG(HDIGDRIVER, AIL_open_digital_driver, (U32, S32, S32, U32));
    ORIG(SINTa, AIL_set_preference, (U32, SINTa));
    tick(C_open);

    /* push preference overrides even if the game never set them */
    if (cfg.mixer_channels > 0) {
        SINTa cur = o_AIL_set_preference(DIG_MIXER_CHANNELS, cfg.mixer_channels);
        if (cur > cfg.mixer_channels) o_AIL_set_preference(DIG_MIXER_CHANNELS, cur);
    }
    if (cfg.level_ramp_samples > 0)     o_AIL_set_preference(DIG_LEVEL_RAMP_SAMPLES, cfg.level_ramp_samples);
    if (cfg.resampling_tolerance >= 0)  o_AIL_set_preference(DIG_RESAMPLING_TOLERANCE, cfg.resampling_tolerance);

    U32 f = cfg.output_rate > 0 ? (U32)cfg.output_rate : frequency;
    S32 c = cfg.speaker_layout ? cfg.speaker_layout : channel;
    logf_raw("AIL_open_digital_driver(rate=%u, bits=%d, channels=0x%X [%s], flags=0x%X) game request",
             frequency, bits, channel, layout_name(channel), flags);
    if (f != frequency || c != channel)
        logf_raw("  OVERRIDE -> rate=%u channels=0x%X [%s]", f, c, layout_name(c));

    HDIGDRIVER dig = o_AIL_open_digital_driver(f, bits, c, flags);
    if (!dig && (f != frequency || c != channel)) {
        logf_raw("  override open FAILED, retrying with the game's own settings");
        dig = o_AIL_open_digital_driver(frequency, bits, channel, flags);
    }
    logf_raw("  -> driver %p", dig);
    if (dig) apply_driver_tweaks(dig);
    return dig;
}

void Hook_AIL_close_digital_driver(HDIGDRIVER dig)
{
    ORIG(void, AIL_close_digital_driver, (HDIGDRIVER));
    tick(C_close);
    write_summary("driver closed");
    o_AIL_close_digital_driver(dig);
}

void Hook_AIL_set_speaker_configuration(HDIGDRIVER dig, void *array, S32 n, F32 power)
{
    ORIG(void, AIL_set_speaker_configuration, (HDIGDRIVER, void *, S32, F32));
    F32 p = cfg.speaker_falloff_power > 0.0f ? cfg.speaker_falloff_power : power;
    if (tick(C_spk_cfg))
        logf_raw("AIL_set_speaker_configuration(%p, %p, %d, %.3f)%s", dig, array, n, power,
                 p != power ? " power OVERRIDDEN" : "");
    o_AIL_set_speaker_configuration(dig, array, n, p);
}

void Hook_AIL_set_3D_rolloff_factor(HDIGDRIVER dig, F32 factor)
{
    ORIG(void, AIL_set_3D_rolloff_factor, (HDIGDRIVER, F32));
    if (tick(C_rolloff))
        logf_raw("AIL_set_3D_rolloff_factor(%p, %.3f) -> %.3f", dig, factor, factor * cfg.rolloff_scale);
    o_AIL_set_3D_rolloff_factor(dig, factor * cfg.rolloff_scale);
}

void Hook_AIL_enable_limiter(HDIGDRIVER dig, S32 on)
{
    ORIG(void, AIL_enable_limiter, (HDIGDRIVER, S32));
    S32 v = cfg.limiter >= 0 ? cfg.limiter : on;
    if (tick(C_limiter)) logf_raw("AIL_enable_limiter(%p, %d) -> %d", dig, on, v);
    o_AIL_enable_limiter(dig, v);
}

void Hook_AIL_bus_enable_limiter(HDIGDRIVER dig, S32 bus, S32 on)
{
    ORIG(void, AIL_bus_enable_limiter, (HDIGDRIVER, S32, S32));
    S32 v = cfg.limiter >= 0 ? cfg.limiter : on;
    if (tick(C_bus_limiter)) logf_raw("AIL_bus_enable_limiter(%p, bus %d, %d) -> %d", dig, bus, on, v);
    o_AIL_bus_enable_limiter(dig, bus, v);
}

S32 Hook_AIL_install_bus_compressor(HDIGDRIVER dig, S32 bus, S32 stage, S32 input_bus)
{
    ORIG(S32, AIL_install_bus_compressor, (HDIGDRIVER, S32, S32, S32));
    S32 r = o_AIL_install_bus_compressor(dig, bus, stage, input_bus);
    if (tick(C_compressor))
        logf_raw("AIL_install_bus_compressor(%p, bus %d, stage %d, sidechain bus %d) -> %d",
                 dig, bus, stage, input_bus, r);
    return r;
}

HSAMPLE Hook_AIL_allocate_bus(HDIGDRIVER dig)
{
    ORIG(HSAMPLE, AIL_allocate_bus, (HDIGDRIVER));
    HSAMPLE r = o_AIL_allocate_bus(dig);
    if (tick(C_alloc_bus)) logf_raw("AIL_allocate_bus(%p) -> %p", dig, r);
    return r;
}

void Hook_AIL_set_digital_master_volume_level(HDIGDRIVER dig, F32 v)
{
    ORIG(void, AIL_set_digital_master_volume_level, (HDIGDRIVER, F32));
    if (tick(C_master_vol)) logf_raw("AIL_set_digital_master_volume_level(%p, %.3f)", dig, v);
    o_AIL_set_digital_master_volume_level(dig, v);
}

/* ------------------------------------------------------------------ */
/* reverb hooks                                                        */
/* ------------------------------------------------------------------ */
void Hook_AIL_set_digital_master_reverb(HDIGDRIVER dig, S32 bus, F32 decay, F32 predelay, F32 damping)
{
    ORIG(void, AIL_set_digital_master_reverb, (HDIGDRIVER, S32, F32, F32, F32));
    F32 d = decay * cfg.reverb_decay_scale;
    if (tick(C_mreverb))
        logf_raw("AIL_set_digital_master_reverb(%p, bus %d, decay %.3f, predelay %.3f, damping %.3f) decay->%.3f",
                 dig, bus, decay, predelay, damping, d);
    o_AIL_set_digital_master_reverb(dig, bus, d, predelay, damping);
}

void Hook_AIL_set_digital_master_reverb_levels(HDIGDRIVER dig, S32 bus, F32 dry, F32 wet)
{
    ORIG(void, AIL_set_digital_master_reverb_levels, (HDIGDRIVER, S32, F32, F32));
    F32 w = wet * cfg.master_reverb_wet_scale;
    if (tick(C_mreverb_levels))
        logf_raw("AIL_set_digital_master_reverb_levels(%p, bus %d, dry %.3f, wet %.3f) wet->%.3f",
                 dig, bus, dry, wet, w);
    o_AIL_set_digital_master_reverb_levels(dig, bus, dry, w);
}

void Hook_AIL_set_sample_reverb_levels(HSAMPLE s, F32 dry, F32 wet)
{
    ORIG(void, AIL_set_sample_reverb_levels, (HSAMPLE, F32, F32));
    F32 w = wet * cfg.sample_reverb_wet_scale;
    if (tick(C_sreverb))
        logf_raw("AIL_set_sample_reverb_levels(%p, dry %.3f, wet %.3f) wet->%.3f", s, dry, wet, w);
    o_AIL_set_sample_reverb_levels(s, dry, w);
}

void Hook_AIL_set_room_type(HDIGDRIVER dig, S32 bus, S32 room)
{
    ORIG(void, AIL_set_room_type, (HDIGDRIVER, S32, S32));
    S32 r = cfg.room_type >= 0 ? cfg.room_type : room;
    if (tick(C_room)) logf_raw("AIL_set_room_type(%p, bus %d, room %d) -> %d", dig, bus, room, r);
    o_AIL_set_room_type(dig, bus, r);
}

/* ------------------------------------------------------------------ */
/* per-sample spatial hooks (hot paths: keep cheap)                    */
/* ------------------------------------------------------------------ */
HSAMPLE Hook_AIL_allocate_sample_handle(HDIGDRIVER dig)
{
    ORIG(HSAMPLE, AIL_allocate_sample_handle, (HDIGDRIVER));
    HSAMPLE s = o_AIL_allocate_sample_handle(dig);
    int log = tick(C_alloc);
    if (!s) {
        if (tick(C_alloc_fail)) logf_raw("AIL_allocate_sample_handle(%p) FAILED - out of voices", dig);
    } else if (log) {
        logf_raw("AIL_allocate_sample_handle(%p) -> %p", dig, s);
    }
    return s;
}

S32 Hook_AIL_set_sample_is_3D(HSAMPLE s, S32 on)
{
    ORIG(S32, AIL_set_sample_is_3D, (HSAMPLE, S32));
    ORIG(void, AIL_set_sample_3D_spread, (HSAMPLE, F32));
    S32 r = o_AIL_set_sample_is_3D(s, on);
    if (on && cfg.min_spread > 0.0f) o_AIL_set_sample_3D_spread(s, cfg.min_spread);
    if (tick(C_is3d)) logf_raw("AIL_set_sample_is_3D(%p, %d) -> %d", s, on, r);
    return r;
}

void Hook_AIL_set_sample_3D_spread(HSAMPLE s, F32 spread)
{
    ORIG(void, AIL_set_sample_3D_spread, (HSAMPLE, F32));
    F32 v = spread < cfg.min_spread ? cfg.min_spread : spread;
    if (tick(C_spread)) logf_raw("AIL_set_sample_3D_spread(%p, %.3f) -> %.3f", s, spread, v);
    o_AIL_set_sample_3D_spread(s, v);
}

void Hook_AIL_set_sample_3D_distances(HSAMPLE s, F32 max_dist, F32 min_dist, S32 auto_wet)
{
    ORIG(void, AIL_set_sample_3D_distances, (HSAMPLE, F32, F32, S32));
    F32 mx = max_dist * cfg.max_distance_scale;
    F32 mn = min_dist * cfg.min_distance_scale;
    if (mn > mx) mn = mx;
    if (tick(C_distances))
        logf_raw("AIL_set_sample_3D_distances(%p, max %.3f, min %.3f, autowet %d) -> max %.3f min %.3f",
                 s, max_dist, min_dist, auto_wet, mx, mn);
    o_AIL_set_sample_3D_distances(s, mx, mn, auto_wet);
}

void Hook_AIL_set_sample_3D_position(HSAMPLE s, F32 x, F32 y, F32 z)
{
    ORIG(void, AIL_set_sample_3D_position, (HSAMPLE, F32, F32, F32));
    if (tick(C_pos3d)) logf_raw("AIL_set_sample_3D_position(%p, %.2f, %.2f, %.2f)", s, x, y, z);
    o_AIL_set_sample_3D_position(s, x, y, z);
}

void Hook_AIL_set_sample_volume_pan(HSAMPLE s, F32 vol, F32 pan)
{
    ORIG(void, AIL_set_sample_volume_pan, (HSAMPLE, F32, F32));
    F32 p = cfg.pan_width != 1.0f ? clampf(0.5f + (pan - 0.5f) * cfg.pan_width, 0.0f, 1.0f) : pan;
    if (tick(C_vol_pan)) logf_raw("AIL_set_sample_volume_pan(%p, vol %.3f, pan %.3f) pan->%.3f", s, vol, pan, p);
    o_AIL_set_sample_volume_pan(s, vol, p);
}

void Hook_AIL_set_sample_51_volume_pan(HSAMPLE s, F32 vol, F32 pan, F32 fb, F32 center, F32 sub)
{
    ORIG(void, AIL_set_sample_51_volume_pan, (HSAMPLE, F32, F32, F32, F32, F32));
    F32 p = cfg.pan_width != 1.0f ? clampf(0.5f + (pan - 0.5f) * cfg.pan_width, 0.0f, 1.0f) : pan;
    if (tick(C_51_pan))
        logf_raw("AIL_set_sample_51_volume_pan(%p, vol %.3f, pan %.3f, fb %.3f, c %.3f, lfe %.3f) pan->%.3f",
                 s, vol, pan, fb, center, sub, p);
    o_AIL_set_sample_51_volume_pan(s, vol, p, fb, center, sub);
}

void Hook_AIL_set_sample_volume_levels(HSAMPLE s, F32 l, F32 r)
{
    ORIG(void, AIL_set_sample_volume_levels, (HSAMPLE, F32, F32));
    F32 nl = l, nr = r;
    if (cfg.pan_width != 1.0f) {
        /* mid/side widen of game-computed stereo gains */
        F32 m = 0.5f * (l + r), sd = 0.5f * (l - r) * cfg.pan_width;
        nl = m + sd; nr = m - sd;
        if (nl < 0) nl = 0;
        if (nr < 0) nr = 0;
    }
    if (tick(C_vol_levels))
        logf_raw("AIL_set_sample_volume_levels(%p, L %.3f, R %.3f) -> L %.3f R %.3f", s, l, r, nl, nr);
    o_AIL_set_sample_volume_levels(s, nl, nr);
}

void Hook_AIL_set_sample_51_volume_levels(HSAMPLE s, F32 fl, F32 fr, F32 bl, F32 br, F32 c, F32 lfe)
{
    ORIG(void, AIL_set_sample_51_volume_levels, (HSAMPLE, F32, F32, F32, F32, F32, F32));
    if (tick(C_51_levels))
        logf_raw("AIL_set_sample_51_volume_levels(%p, FL %.3f FR %.3f BL %.3f BR %.3f C %.3f LFE %.3f)",
                 s, fl, fr, bl, br, c, lfe);
    o_AIL_set_sample_51_volume_levels(s, fl, fr, bl, br, c, lfe);
}

void Hook_AIL_set_sample_channel_levels(HSAMPLE s, const S32 *src, const S32 *dst, const F32 *lv, S32 n)
{
    ORIG(void, AIL_set_sample_channel_levels, (HSAMPLE, const S32 *, const S32 *, const F32 *, S32));
    if (tick(C_chan_levels)) logf_raw("AIL_set_sample_channel_levels(%p, n=%d)", s, n);
    o_AIL_set_sample_channel_levels(s, src, dst, lv, n);
}

void Hook_AIL_set_sample_speaker_scale_factors(HSAMPLE s, const S32 *dst, const F32 *lv, S32 n)
{
    ORIG(void, AIL_set_sample_speaker_scale_factors, (HSAMPLE, const S32 *, const F32 *, S32));
    if (tick(C_spk_scale)) logf_raw("AIL_set_sample_speaker_scale_factors(%p, n=%d)", s, n);
    o_AIL_set_sample_speaker_scale_factors(s, dst, lv, n);
}

/* ------------------------------------------------------------------ */
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        InitializeCriticalSection(&g_lock);
        GetModuleFileNameA(inst, g_dir, MAX_PATH);
        char *slash = strrchr(g_dir, '\\');
        if (slash) slash[1] = 0; else g_dir[0] = 0;
        _snprintf(g_ini, MAX_PATH, "%smss64_tweaks.ini", g_dir);
        _snprintf(g_log, MAX_PATH, "%smss64_tweaks.log", g_dir);
        load_config();
        AddVectoredExceptionHandler(1, crash_handler);
        logf_raw("mss64 spatial proxy v2 loaded from %s (tweaks %s)", g_dir, cfg.enabled ? "ENABLED" : "disabled");
        {
            char exe[MAX_PATH] = "?";
            GetModuleFileNameA(NULL, exe, MAX_PATH);
            HMODULE o = GetModuleHandleA("mss64_orig.dll");
            char op[MAX_PATH] = "(not loaded yet)";
            if (o) GetModuleFileNameA(o, op, MAX_PATH);
            logf_raw("  host exe: %s", exe);
            logf_raw("  mss64_orig.dll: %s", op);
            char want[MAX_PATH];
            _snprintf(want, MAX_PATH, "%smss64_orig.dll", g_dir);
            if (!o && GetFileAttributesA(want) == INVALID_FILE_ATTRIBUTES)
                logf_raw("  ERROR: %s is missing. Rename the game's ORIGINAL mss64.dll to "
                         "mss64_orig.dll in this folder, or the game will crash.", want);
        }
        logf_raw("  layout=0x%X rate=%d falloff=%.2f rolloff=x%.2f mindist=x%.2f maxdist=x%.2f spread>=%.2f panwidth=%.2f",
                 cfg.speaker_layout, cfg.output_rate, cfg.speaker_falloff_power, cfg.rolloff_scale,
                 cfg.min_distance_scale, cfg.max_distance_scale, cfg.min_spread, cfg.pan_width);
        logf_raw("  reverb masterwet=x%.2f samplewet=x%.2f decay=x%.2f room=%d limiter=%d mixerch=%d ramp=%d resamptol=%d",
                 cfg.master_reverb_wet_scale, cfg.sample_reverb_wet_scale, cfg.reverb_decay_scale,
                 cfg.room_type, cfg.limiter, cfg.mixer_channels, cfg.level_ramp_samples, cfg.resampling_tolerance);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (!InterlockedExchange(&g_summary_written, 1)) write_summary("process exit");
        if (g_logfile != INVALID_HANDLE_VALUE) CloseHandle(g_logfile);
    }
    return TRUE;
}

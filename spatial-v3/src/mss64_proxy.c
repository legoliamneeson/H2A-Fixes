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
#include <mmreg.h>
#include "spatial_atmos.h"
#include "mss64_fwd_tbl.h"
#include "../../ray-audio/mcc_ray_audio.h"
#include "../../ray-audio/mcc_ray_dsp.h"

static MccRayApi g_ray;
static volatile LONG g_h2_cam_logs = 0;
static void logf_raw(const char *fmt, ...);

/* Read Halo 2 world-space Blam! camera from verified halo2.dll + 0x15F297C (s_observer_result[0]) */
static int h2_read_world_camera(float wpos[3], float wfwd[3], float wup[3], float wright[3])
{
    HMODULE hm = GetModuleHandleA("halo2.dll");
    if (!hm) return 0;
    const float *base = (const float *)((const unsigned char *)hm + 0x15F297C);
    if (IsBadReadPtr(base, 128)) return 0;
    wpos[0] = base[0]; wpos[1] = base[1]; wpos[2] = base[2];
    if (!isfinite(wpos[0]) || !isfinite(wpos[1]) || !isfinite(wpos[2]) ||
        (fabsf(wpos[0]) < 0.001f && fabsf(wpos[1]) < 0.001f && fabsf(wpos[2]) < 0.001f) ||
        fabsf(wpos[0]) > 50000.0f || fabsf(wpos[1]) > 50000.0f || fabsf(wpos[2]) > 50000.0f) {
        return 0;
    }
    /* Auto-detect exact orthonormal (forward, up) pair anywhere in s_observer_result (+0x0C..+0x60) */
    int got_ori = 0, ori_off = -1;
    for (int o = 3; o <= 24; o++) {
        float fx = base[o], fy = base[o+1], fz = base[o+2];
        float ux = base[o+3], uy = base[o+4], uz = base[o+5];
        float fl = sqrtf(fx*fx + fy*fy + fz*fz);
        float ul = sqrtf(ux*ux + uy*uy + uz*uz);
        if (fl > 0.95f && fl < 1.05f && ul > 0.95f && ul < 1.05f) {
            float dot = (fx*ux + fy*uy + fz*uz) / (fl * ul);
            if (fabsf(dot) < 0.05f) {
                wfwd[0] = fx/fl; wfwd[1] = fy/fl; wfwd[2] = fz/fl;
                wup[0]  = ux/ul; wup[1]  = uy/ul; wup[2]  = uz/ul;
                ori_off = o * 4;
                got_ori = 1;
                break;
            }
        }
    }
    if (!got_ori) return 0;
    /* Blam! right-handed: right = forward x up */
    wright[0] = wfwd[1]*wup[2] - wfwd[2]*wup[1];
    wright[1] = wfwd[2]*wup[0] - wfwd[0]*wup[2];
    wright[2] = wfwd[0]*wup[1] - wfwd[1]*wup[0];
    if (InterlockedIncrement(&g_h2_cam_logs) <= 6) {
        logf_raw("[WORLD_CAM] h2 ori=+0x%x wpos=(%.2f,%.2f,%.2f) wfwd=(%.2f,%.2f,%.2f) wup=(%.2f,%.2f,%.2f)",
                 ori_off, wpos[0], wpos[1], wpos[2], wfwd[0], wfwd[1], wfwd[2], wup[0], wup[1], wup[2]);
    }
    return 1;
}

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
    int   spatial_atmos;         /* 1 = Windows Spatial Audio / Dolby Atmos 7.1.4 (Home Theater & Headphones) */
    float height_gain;           /* overhead height speaker gain (0.0..2.0, default 0.85) */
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
    /* Build path to shared MCC\Binaries\Win64\MCCSpatialAudio.ini next to halo2\ */
    {
        char mcc_ini[MAX_PATH] = {0};
        char sofa[MAX_PATH] = {0};
        strncpy(mcc_ini, g_ini, sizeof(mcc_ini) - 1);
        { char *sl = strrchr(mcc_ini, '\\'); if (sl) *sl = 0; }
        strncat(mcc_ini, "\\..\\MCC\\Binaries\\Win64\\MCCSpatialAudio.ini", sizeof(mcc_ini) - strlen(mcc_ini) - 1);

        GetPrivateProfileStringA("Output", "OutputMode", "Auto", buf, sizeof(buf), g_ini);
        if (!buf[0] || !_stricmp(buf, "Auto") || !strcmp(buf, "0")) {
            char shared_mode[64] = {0};
            GetPrivateProfileStringA("Audio", "OutputMode", "Auto", shared_mode, sizeof(shared_mode), mcc_ini);
            if (shared_mode[0]) strncpy(buf, shared_mode, sizeof(buf) - 1);
        }
        if (!_stricmp(buf, "SteamHRTF") || !_stricmp(buf, "SteamAudio") || !_stricmp(buf, "Steam") || !_stricmp(buf, "HRTF") || !strcmp(buf, "3"))
            atmos_set_output_mode(ATMOS_MODE_STEAM_HRTF);
        else if (!_stricmp(buf, "Headphones") || !_stricmp(buf, "Headphone") || !strcmp(buf, "2"))
            atmos_set_output_mode(ATMOS_MODE_HEADPHONES);
        else if (!_stricmp(buf, "HomeTheater") || !_stricmp(buf, "Speakers") || !strcmp(buf, "1"))
            atmos_set_output_mode(ATMOS_MODE_HOME_THEATER);
        else
            atmos_set_output_mode(ATMOS_MODE_AUTO);

        GetPrivateProfileStringA("Output", "SteamHRTFSofa", "", sofa, sizeof(sofa), g_ini);
        if (!sofa[0])
            GetPrivateProfileStringA("Audio", "SteamHRTFSofa", "", sofa, sizeof(sofa), mcc_ini);
        atmos_set_sofa_path(sofa);
    }
    cfg.spatial_atmos           = ini_int  ("Output", "SpatialAtmos", 1);
    cfg.height_gain             = ini_float("Output", "HeightGain", 0.85f);
    if (cfg.spatial_atmos && cfg.output_rate == 0) cfg.output_rate = 48000; /* Dolby Atmos requires 48 kHz */
    atmos_set_height_gain(cfg.height_gain);
    atmos_set_center_fill(ini_float("Output", "CenterFill", 0.0f));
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
/* ------------------------------------------------------------------ */
/* 64-bit DirectSound -> Windows Spatial Audio (7.1.4 Dolby Atmos)     */
/* Works for BOTH Dolby Atmos for Home Theater AND Atmos for Headphones*/
/* ------------------------------------------------------------------ */
typedef HRESULT (WINAPI *DSCreate_t)(const GUID *, void **, void *);
typedef HRESULT (WINAPI *DSCreateBuf_t)(void *, const void *, void **, void *);
typedef HRESULT (WINAPI *DSBUnlock_t)(void *, void *, DWORD, void *, DWORD);
typedef HRESULT (WINAPI *DSBSetVol_t)(void *, LONG);
typedef FARPROC (WINAPI *GetProcAddr_t)(HMODULE, LPCSTR);

static DSCreate_t    o_DSCreate;
static DSCreateBuf_t o_DSCreateBuf;
static DSBUnlock_t   o_DSBUnlock;
static DSBSetVol_t   o_DSBSetVol;
static void         *g_stream_dsbs[ATMOS_MAX_BEDS];
static volatile float g_dsb_vols[ATMOS_MAX_BEDS] = { 1.0f, 1.0f, 1.0f, 1.0f };
static LONG          g_dsb_vol_logs;
typedef struct {
    unsigned channels, frame_bytes;
    int is_float;
    unsigned dest[8];
} BedFormat;
static volatile LONG g_center_seen[ATMOS_MAX_BEDS];
static HDIGDRIVER g_bed_driver[ATMOS_MAX_BEDS];
static BedFormat g_formats[ATMOS_MAX_BEDS];

static int find_dsb_idx(void *self)
{
    int i;
    for (i = 0; i < ATMOS_MAX_BEDS; i++) {
        if (g_stream_dsbs[i] == self) return i;
    }
    return -1;
}

static void atmos_push_pcm(int bi, void *ptr, DWORD bytes)
{
    const BedFormat *fmt = &g_formats[bi];
    if (!ptr || !bytes || !fmt->frame_bytes || bytes % fmt->frame_bytes) return;
    unsigned frames = bytes / fmt->frame_bytes;
    float gain = g_dsb_vols[bi];
    for (unsigned off = 0; off < frames; off += 512) {
        float tmp[512 * 8];
        unsigned count = frames - off > 512 ? 512 : frames - off;
        memset(tmp, 0, count * 8 * sizeof(float));
        for (unsigned f = 0; f < count; f++) {
            for (unsigned c = 0; c < fmt->channels; c++) {
                unsigned i = (off + f) * fmt->channels + c;
                float v = fmt->is_float ? ((const float *)ptr)[i] : ((const short *)ptr)[i] / 32768.0f;
                tmp[f * 8 + fmt->dest[c]] = v * gain;
            }
        }
        for (unsigned f = 0; f < count; f++) {
            if (fabsf(tmp[f*8+2]) > 0.0001f) {
                InterlockedExchange(&g_center_seen[bi], (LONG)GetTickCount());
                break;
            }
        }
        atmos_push_bed_idx(bi, tmp, count, 8);
    }
    memset(ptr, 0, bytes);
}

static HRESULT WINAPI Hook_DSB_SetVolume(void *self, LONG lVol)
{
    float g = (lVol <= -9999) ? 0.0f : (lVol >= 0 ? 1.0f : powf(10.0f, (float)lVol / 2000.0f));
    int bi = find_dsb_idx(self);
    if (bi >= 0) {
        g_dsb_vols[bi] = g;
        if (InterlockedIncrement(&g_dsb_vol_logs) <= 12)
            logf_raw("[SpatialAtmos] DSB::SetVolume(idx=%d buf=%p, lVol=%ld) -> gain=%.3f", bi, self, (long)lVol, g);
    }
    return o_DSBSetVol(self, lVol);
}

static HRESULT WINAPI Hook_DSB_Unlock(void *self, void *ptr1, DWORD bytes1, void *ptr2, DWORD bytes2)
{
    if (atmos_is_active()) {
        int bi = find_dsb_idx(self);
        if (bi >= 0) {
            atmos_push_pcm(bi, ptr1, bytes1);
            atmos_push_pcm(bi, ptr2, bytes2);
        }
    }
    return o_DSBUnlock(self, ptr1, bytes1, ptr2, bytes2);
}

static HRESULT WINAPI Hook_CreateSoundBuffer(void *self, const void *desc, void **ppBuf, void *outer)
{
    HRESULT hr = o_DSCreateBuf(self, desc, ppBuf, outer);
    if (SUCCEEDED(hr) && ppBuf && *ppBuf && desc && cfg.spatial_atmos) {
        DWORD flags = *(const DWORD *)((const char *)desc + 4);
        const WAVEFORMATEX *wfx = *(const WAVEFORMATEX *const *)((const char *)desc + 16);
        if (!(flags & 1) && wfx && wfx->nChannels >= 2 && wfx->nSamplesPerSec >= 22050) {
            DWORD tag = wfx->wFormatTag, mask = 0;
            if (tag == WAVE_FORMAT_EXTENSIBLE && wfx->cbSize >= 22) {
                const WAVEFORMATEXTENSIBLE *ext = (const WAVEFORMATEXTENSIBLE *)wfx;
                tag = ext->SubFormat.Data1;
                mask = ext->dwChannelMask;
            }
            /* Leave unsupported layouts on native DirectSound. */
            BedFormat fmt = {wfx->nChannels, wfx->nBlockAlign, tag == WAVE_FORMAT_IEEE_FLOAT};
            if (fmt.channels > 8 || wfx->nSamplesPerSec != 48000 ||
                !(fmt.is_float ? wfx->wBitsPerSample == 32 : tag == WAVE_FORMAT_PCM && wfx->wBitsPerSample == 16) ||
                fmt.frame_bytes != fmt.channels * (wfx->wBitsPerSample / 8)) return hr;
            unsigned mapped = 0;
            if (!mask) {
                for (; mapped < fmt.channels; mapped++) fmt.dest[mapped] = mapped;
            } else {
                static const DWORD speakers[8] = {1,2,4,8,16,32,512,1024};
                for (unsigned c = 0; c < 8; c++)
                    if (mask & speakers[c]) fmt.dest[mapped++] = c;
                if (mapped != fmt.channels || (mask & ~0x63fu)) {
                    logf_raw("[SpatialAtmos] Native fallback mask=0x%lx", mask);
                    return hr;
                }
            }
            logf_raw("[SpatialAtmos] Miles DS buffer: ch=%u rate=%lu bits=%u float=%d",
                     (unsigned)wfx->nChannels, (unsigned long)wfx->nSamplesPerSec,
                     (unsigned)wfx->wBitsPerSample, fmt.is_float);
            if (atmos_start((int)wfx->nSamplesPerSec, logf_raw)) {
                void **vtbl = *(void ***)ppBuf[0];
                DWORD old;
                int slot_i;
                for (slot_i = 0; slot_i < ATMOS_MAX_BEDS; slot_i++) {
                    if (!g_stream_dsbs[slot_i]) {
                        g_center_seen[slot_i] = 0;
                        g_formats[slot_i] = fmt;
                        logf_raw("[SpatialAtmos] bed[%d] mask=0x%lx bytes=%lu", slot_i, mask, *(const DWORD *)((const char *)desc + 8));
                        g_stream_dsbs[slot_i] = *ppBuf;
                        g_dsb_vols[slot_i] = 1.0f;
                        logf_raw("[SpatialAtmos] Registered DS buffer[%d] = %p", slot_i, *ppBuf);
                        break;
                    }
                }
                if (!o_DSBUnlock && VirtualProtect(&vtbl[19], sizeof(void *), PAGE_EXECUTE_READWRITE, &old)) {
                    o_DSBUnlock = (DSBUnlock_t)vtbl[19];
                    vtbl[19] = (void *)Hook_DSB_Unlock;
                    VirtualProtect(&vtbl[19], sizeof(void *), old, &old);
                    logf_raw("[ok] [SpatialAtmos] Hooked IDirectSoundBuffer::Unlock -> 7.1.4 Dolby Atmos");
                }
                if (!o_DSBSetVol && VirtualProtect(&vtbl[15], sizeof(void *), PAGE_EXECUTE_READWRITE, &old)) {
                    o_DSBSetVol = (DSBSetVol_t)vtbl[15];
                    vtbl[15] = (void *)Hook_DSB_SetVolume;
                    VirtualProtect(&vtbl[15], sizeof(void *), old, &old);
                    logf_raw("[ok] [SpatialAtmos] Hooked IDirectSoundBuffer::SetVolume");
                }
            }
        }
    }
    return hr;
}

static HRESULT WINAPI Hook_DirectSoundCreate(const GUID *guid, void **ppDS, void *outer)
{
    HRESULT hr = o_DSCreate(guid, ppDS, outer);
    if (SUCCEEDED(hr) && ppDS && *ppDS && cfg.spatial_atmos) {
        void **vtbl = *(void ***)ppDS[0];
        DWORD old;
        if (!o_DSCreateBuf && VirtualProtect(&vtbl[3], sizeof(void *), PAGE_EXECUTE_READWRITE, &old)) {
            o_DSCreateBuf = (DSCreateBuf_t)vtbl[3];
            vtbl[3] = (void *)Hook_CreateSoundBuffer;
            VirtualProtect(&vtbl[3], sizeof(void *), old, &old);
            logf_raw("[ok] [SpatialAtmos] Hooked IDirectSound::CreateSoundBuffer");
        }
    }
    return hr;
}

static FARPROC WINAPI Hook_GetProcAddress(HMODULE mod, LPCSTR name)
{
    FARPROC p = GetProcAddress(mod, name);
    if (cfg.spatial_atmos && p && ((ULONG_PTR)name > 0xFFFF) && strcmp(name, "DirectSoundCreate") == 0) {
        o_DSCreate = (DSCreate_t)p;
        logf_raw("[ok] [SpatialAtmos] Intercepted DirectSoundCreate in mss64_orig.dll");
        return (FARPROC)Hook_DirectSoundCreate;
    }
    return p;
}

static void patch_iat_getprocaddress(HMODULE mod)
{
    unsigned char *base = (unsigned char *)mod;
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    DWORD imp_rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    IMAGE_IMPORT_DESCRIPTOR *imp;
    if (!imp_rva) return;
    for (imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + imp_rva); imp->Name; imp++) {
        IMAGE_THUNK_DATA *orig_t = (IMAGE_THUNK_DATA *)(base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
        IMAGE_THUNK_DATA *iat_t  = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk);
        for (; orig_t->u1.AddressOfData; orig_t++, iat_t++) {
            if (!(orig_t->u1.Ordinal & IMAGE_ORDINAL_FLAG)) {
                IMAGE_IMPORT_BY_NAME *ibn = (IMAGE_IMPORT_BY_NAME *)(base + orig_t->u1.AddressOfData);
                if (strcmp((const char *)ibn->Name, "GetProcAddress") == 0) {
                    DWORD old;
                    if (VirtualProtect(&iat_t->u1.Function, sizeof(void *), PAGE_EXECUTE_READWRITE, &old)) {
                        iat_t->u1.Function = (ULONG_PTR)Hook_GetProcAddress;
                        VirtualProtect(&iat_t->u1.Function, sizeof(void *), old, &old);
                        logf_raw("[ok] [SpatialAtmos] Patched mss64_orig.dll GetProcAddress IAT");
                    }
                    return;
                }
            }
        }
    }
}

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
        if (cfg.spatial_atmos) patch_iat_getprocaddress(g_orig);
    }
    FARPROC p = GetProcAddress(g_orig, name);
    if (!p) logf_raw("FATAL: export %s missing from mss64_orig.dll", name);
    return p;
}

void *mss_resolve_fwd(int idx)
{
    if (idx < 0 || idx >= MSS_FWD_COUNT) return NULL;
    if (!g_fwd_ptrs[idx]) {
        g_fwd_ptrs[idx] = (void *)orig(g_fwd_names[idx]);
    }
    return g_fwd_ptrs[idx];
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

static void atmos_tap_register(void);
static void atmos_tap_reset(void);

S32 Hook_AIL_startup(void)
{
    ORIG(S32, AIL_startup, (void));
    tick(C_startup);
    logf_raw("AIL_startup()");
    S32 r = o_AIL_startup();
    logf_raw("  -> %d", r);
    if (r && cfg.spatial_atmos) atmos_tap_register();
    if (r && !g_ray.module) {
        wchar_t wdir[MAX_PATH] = {0};
        wchar_t wray[MAX_PATH] = {0};
        MultiByteToWideChar(CP_ACP, 0, g_dir, -1, wdir, MAX_PATH);
        _snwprintf(wray, MAX_PATH - 1, L"%s..\\MCC\\Binaries\\Win64", wdir);
        if (mcc_ray_load_api(&g_ray, wray) || mcc_ray_load_api(&g_ray, wdir)) {
            g_ray.init(MCC_GAME_HALO2, NULL);
            if (g_ray.reverb_pull_quad) atmos_set_reverb_pull(g_ray.reverb_pull_quad);
            if (g_ray.get_speaker_mix)  atmos_set_mix_get((void (__cdecl *)(void *))g_ray.get_speaker_mix);
            logf_raw("  [ok] MCCRayAudio.dll connected for Halo 2 raytraced audio");
        }
    }
    return r;
}

void Hook_AIL_shutdown(void)
{
    ORIG(void, AIL_shutdown, (void));
    tick(C_shutdown);
    logf_raw("AIL_shutdown()");
    o_AIL_shutdown();
    atmos_tap_reset();
    atmos_stop();
    logf_raw("[SpatialAtmos] Released Spatial Audio stream on AIL_shutdown()");
    {
        int i;
        for (i = 0; i < ATMOS_MAX_BEDS; i++) {
            g_bed_driver[i] = NULL;
            g_stream_dsbs[i] = NULL;
            g_dsb_vols[i] = 1.0f;
            g_center_seen[i] = 0;
        }
    }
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

    void *before[ATMOS_MAX_BEDS];
    memcpy(before, g_stream_dsbs, sizeof before);
    HDIGDRIVER dig = o_AIL_open_digital_driver(f, bits, c, flags);
    if (!dig && (f != frequency || c != channel)) {
        logf_raw("  override open FAILED, retrying with the game's own settings");
        dig = o_AIL_open_digital_driver(frequency, bits, channel, flags);
    }
    logf_raw("  -> driver %p", dig);
    if (dig) {
        for (int i = 0; i < ATMOS_MAX_BEDS; i++) {
            if (g_stream_dsbs[i] && before[i] != g_stream_dsbs[i]) {
                g_bed_driver[i] = dig;
                logf_raw("[SpatialAtmos] driver=%p bed=%d", dig, i);
            }
        }
        apply_driver_tweaks(dig);
    }
    return dig;
}

void Hook_AIL_close_digital_driver(HDIGDRIVER dig)
{
    ORIG(void, AIL_close_digital_driver, (HDIGDRIVER));
    tick(C_close);
    write_summary("driver closed");
    o_AIL_close_digital_driver(dig);
    for (int i = 0; i < ATMOS_MAX_BEDS; i++) {
        if (dig && g_bed_driver[i] == dig) {
            g_bed_driver[i] = NULL;
            g_stream_dsbs[i] = NULL;
        }
    }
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
static void h2_register_sample_driver(HSAMPLE s, HDIGDRIVER dig);
static SINTa g_tap_prov;

HSAMPLE Hook_AIL_allocate_sample_handle(HDIGDRIVER dig)
{
    ORIG(HSAMPLE, AIL_allocate_sample_handle, (HDIGDRIVER));
    HSAMPLE s = o_AIL_allocate_sample_handle(dig);
    if (s) {
        h2_register_sample_driver(s, dig);
    }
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

static void h2_set_sample_vol(HSAMPLE s, float vol);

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
    h2_set_sample_vol(s, 0.5f * (l + r));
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

typedef struct { F32 x, y, z; } MssVec3;
static LONG g_calc3d_total;
static LONG g_calc3d_logs;
static LONG g_chanlv_total;
static LONG g_proc_logs;
static LONG g_lispos_logs;
static LONG g_lisori_logs;
static LONG g_center_blocks, g_center_early, g_center_refresh, g_center_native;
static LONG g_obj_bind_logs, g_flat_logs, g_kept_starts, g_slot_misses;
static LONG g_tap_proc_logs;

/* Per-HSAMPLE actual distance-attenuated volume & driver table */
#define H2_VOL_MAP_N 512
typedef struct {
    HSAMPLE        s;
    HDIGDRIVER     dig;
    volatile float vol;
} H2VolEntry;
static H2VolEntry  g_vol_map[H2_VOL_MAP_N];


static void h2_update_slot_vol(HSAMPLE s, float vol);

static void h2_register_sample_driver(HSAMPLE s, HDIGDRIVER dig)
{
    if (!s) return;
    unsigned h = (unsigned)(((ULONG_PTR)s >> 4) * 2654435761u) & (H2_VOL_MAP_N - 1);
    int i;
    for (i = 0; i < 16; i++) {
        unsigned idx = (h + (unsigned)i) & (H2_VOL_MAP_N - 1);
        if (g_vol_map[idx].s == s || g_vol_map[idx].s == NULL) {
            g_vol_map[idx].s = s;
            g_vol_map[idx].dig = dig;
            return;
        }
    }
}

static void h2_set_sample_vol(HSAMPLE s, float vol)
{
    if (!s) return;
    unsigned h = (unsigned)(((ULONG_PTR)s >> 4) * 2654435761u) & (H2_VOL_MAP_N - 1);
    int i;
    for (i = 0; i < 16; i++) {
        unsigned idx = (h + (unsigned)i) & (H2_VOL_MAP_N - 1);
        if (g_vol_map[idx].s == s || g_vol_map[idx].s == NULL) {
            g_vol_map[idx].s = s;
            g_vol_map[idx].vol = vol;
            break;
        }
    }
    h2_update_slot_vol(s, vol);
}

static const H2VolEntry *h2_find_sample(HSAMPLE s)
{
    if (!s) return NULL;
    unsigned h = (unsigned)(((ULONG_PTR)s >> 4) * 2654435761u) & (H2_VOL_MAP_N - 1);
    int i;
    for (i = 0; i < 16; i++) {
        unsigned idx = (h + (unsigned)i) & (H2_VOL_MAP_N - 1);
        if (g_vol_map[idx].s == s) return &g_vol_map[idx];
        if (g_vol_map[idx].s == NULL) break;
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* True 3D Vertical Dolby Atmos Dynamic Object Engine (16 objects)     */
/* Uses a custom Miles 9.3f RIB SP_FILTER_7 (stage=8) PCM tap!         */
/* ------------------------------------------------------------------ */
typedef struct {
    S32         type;
    S32         _pad0;
    const char *name;
    SINTa       token;
    S32         subtype;
    S32         _pad1;
} RibEntry;

typedef struct {
    HSAMPLE sample;
    void   *drv_state;
    float   cur_gain;
    float   bed_cut;
    LONG    last_dsp_gen;
    int     reserved[9];
} AtmosTapState;

typedef struct {
    HDIGDRIVER driver;
    float sig[8];
    float sx, sy, sz;
    float dist;
    DWORD tick;
    int   valid;
    MccRayVoiceParams ray_params;
} Calc3dHist;

typedef struct {
    HSAMPLE        sample;
    volatile int   active;
    volatile float sx, sy, sz;
    volatile float vol;
    volatile DWORD last_ms;
    volatile DWORD start_ms, binding_ms;
    volatile DWORD last_ray_ms;
    volatile int   protect_center;
    volatile LONG  dsp_gen;
    int            tap_attached;
    MccRayVoiceParams ray_params;
} H2AtmosSlot;

#define H2_HIST_N ATMOS_POSITIONAL_VOICES
static Calc3dHist  g_3d_hist[H2_HIST_N];
static volatile LONG g_3d_hist_wr;
static H2AtmosSlot g_h2_slots[ATMOS_MAX_VOICES];
static MccRayVoiceDsp g_h2_ray_dsp[ATMOS_MAX_VOICES];
static SINTa       g_tap_prov;

static void h2_update_slot_vol(HSAMPLE s, float vol)
{
    int i;
    for (i = 0; i < ATMOS_MAX_VOICES; i++) {
        if (g_h2_slots[i].sample == s && g_h2_slots[i].active) {
            g_h2_slots[i].vol = vol;
            break;
        }
    }
}

static void atmos_tap_reset(void)
{
    int i;
    for (i = 0; i < ATMOS_MAX_VOICES; i++) {
        g_h2_slots[i].active = 0;
        g_h2_slots[i].sample = NULL;
        g_h2_slots[i].tap_attached = 0;
        memset(&g_h2_slots[i].ray_params, 0, sizeof g_h2_slots[i].ray_params);
        mcc_ray_dsp_reset(&g_h2_ray_dsp[i]);
        atmos_reset_obj(i);
    }
    memset(g_3d_hist, 0, sizeof g_3d_hist);
    memset(g_vol_map, 0, sizeof g_vol_map);
    logf_raw("[SpatialAtmos] Miles session ended: calculations=%ld channel_updates=%ld elevated_updates=%ld horizontal_updates=%ld audible_tap_blocks=%ld",
             g_calc3d_total, g_chanlv_total, g_obj_bind_logs, g_flat_logs, g_tap_proc_logs);
    logf_raw("[SpatialAtmos] prepositioned_starts=%ld unallocated_updates=%ld", g_kept_starts, g_slot_misses);
    logf_raw("[SpatialAtmos] center_backup_blocks=%ld", g_center_blocks);
    logf_raw("[SpatialAtmos] center_early_updates=%ld refreshed_starts=%ld native_blocks=%ld",
             g_center_early, g_center_refresh, g_center_native);
    g_center_early = g_center_refresh = g_center_native = 0;
    g_center_blocks = 0;
    g_kept_starts = g_slot_misses = 0;
    g_3d_hist_wr = 0;
    g_calc3d_total = g_chanlv_total = 0;
    g_calc3d_logs = g_flat_logs = g_obj_bind_logs = g_tap_proc_logs = 0;
    g_lispos_logs = g_lisori_logs = g_proc_logs = g_dsb_vol_logs = 0;
    g_tap_prov = 0;
}

static void h2_release_sample(HSAMPLE s)
{
    int i;
    if (!s) return;
    for (i = 0; i < ATMOS_MAX_VOICES; i++) {
        if (g_h2_slots[i].sample == s && g_h2_slots[i].active) {
            g_h2_slots[i].active = 0;
            g_h2_slots[i].vol = 0.0f;
            break;
        }
    }
}

static S32 AtmosTap_provider_prop(SINTa token, void *before, void *after)
{
    (void)after;
    if (!before) return 0;
    switch ((int)(token & 0xFFFFFFFF)) {
    case (int)0xFFFFFF9C: *(const char **)before = "AtmosTap Filter"; return 1;
    case (int)0xFFFFFF9B: *(U32 *)before = 0x130; return 1;
    case 0:               *(U32 *)before = 0x20001; return 1;
    case 1:               *(U32 *)before = 32; return 1;
    case 2:               *(U32 *)before = (U32)sizeof(AtmosTapState); return 1;
    default:              return 0;
    }
}
static S32 AtmosTap_startup(void) { return 0; }
static const char *AtmosTap_error(void) { return NULL; }
static S32 AtmosTap_shutdown(void) { return 0; }
static void *AtmosTap_open_driver(void *a1, void *a2, void *a3, void *a4, void *mem)
{
    if (!mem) return NULL;
    ((void **)mem)[0] = a4;
    ((void **)mem)[1] = a1;
    ((void **)mem)[2] = a2;
    ((void **)mem)[3] = a3;
    return mem;
}
static S32 AtmosTap_close_driver(void *drv) { (void)drv; return 0; }
static void AtmosTap_premix(void *drv) { (void)drv; }
static void AtmosTap_postmix(void *drv, void *buf) { (void)drv; (void)buf; }
static void *AtmosTap_open_sample(void *drv, HSAMPLE s, void *mem)
{
    AtmosTapState *st = (AtmosTapState *)mem;
    if (!st) return NULL;
    memset(st, 0, sizeof(*st));
    st->sample = s;
    st->drv_state = drv;
    return st;
}
static S32 AtmosTap_close_sample(void *st) { (void)st; return 0; }
static S32 AtmosTap_sample_prop(void *st, SINTa tok, void *b, void *a) { (void)st; (void)tok; (void)b; (void)a; return 0; }

static void AtmosTap_sample_process(void *state_ptr, const short *src, short *dst, S32 n_samples)
{
    AtmosTapState *st = (AtmosTapState *)state_ptr;
    int i, slot = -1;
    if (!src || !dst || n_samples <= 0) return;
    if (src != dst) memcpy(dst, src, (size_t)n_samples * sizeof(short));
    if (!st || !st->sample || !atmos_is_active()) return;

    int maxd = ATMOS_MAX_VOICES;
    for (i = 0; i < maxd; i++) {
        if (g_h2_slots[i].sample == st->sample && g_h2_slots[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        st->cur_gain *= 0.85f;
        if (st->bed_cut > 0.0005f) {
            S32 k;
            for (k = 0; k < n_samples; k++) {
                st->bed_cut *= 0.996f;
                if (st->bed_cut <= 0.0005f) { st->bed_cut = 0.0f; break; }
                float ds = (float)src[k] * (1.0f - st->bed_cut);
                if (ds > 32767.0f) ds = 32767.0f;
                else if (ds < -32768.0f) ds = -32768.0f;
                dst[k] = (short)ds;
            }
        } else {
            st->bed_cut = 0.0f;
        }
        return;
    }

    const H2VolEntry *entry = h2_find_sample(st->sample);
    float live_vol = entry ? entry->vol : 0.0f;
    g_h2_slots[slot].vol = live_vol;
    g_h2_slots[slot].last_ms = GetTickCount();
    float sx = g_h2_slots[slot].sx;
    float sy = g_h2_slots[slot].sy;
    float sz = g_h2_slots[slot].sz;
    /* Use the original mono PCM for the object before reducing the local Miles copy. */
    float lift = clampf((sy - 0.12f) / 0.55f, 0.0f, 1.0f);
    lift = lift * lift * (3.0f - 2.0f * lift);
    float dsb_v = 1.0f;
    for (int i = 0; entry && entry->dig && i < ATMOS_MAX_BEDS; i++) {
        if (g_bed_driver[i] == entry->dig) {
            dsb_v = g_dsb_vols[i];
            break;
        }
    }
    float tgt = live_vol * (0.55f + 0.60f * lift) * dsb_v;
    if (tgt > 1.15f) tgt = 1.15f;
    if (slot >= ATMOS_POSITIONAL_VOICES) {
        /* A driver can replace its DirectSound buffer after opening. Treat
           unassigned streams as possible replacements to avoid doubled speech. */
        int mapped = 0, native = 0;
        DWORD now = GetTickCount();
        for (i = 0; i < ATMOS_MAX_BEDS; i++) {
            if (!g_stream_dsbs[i] || !entry) continue;
            if (g_bed_driver[i] == entry->dig) mapped = 1;
            else if (g_bed_driver[i]) continue;
            DWORD seen = (DWORD)g_center_seen[i];
            /* Allow one 2048-frame write plus scheduling margin. A stale
               center peak must not suppress the backup for another 120 ms. */
            if (seen && now - seen < 55) native = 1;
        }
        st->bed_cut = 0;
        if (native) InterlockedIncrement(&g_center_native);
        if (!mapped || native || tgt <= 0) {
            st->cur_gain = 0;
            return;
        }
        InterlockedIncrement(&g_center_blocks);
    }
    float cut = !g_h2_slots[slot].protect_center && lift > 0 && tgt > 0 && atmos_overhead_live(slot) ? 0.35f + 0.35f * lift : 0.0f;
    float cg = st->cur_gain;
    float raw_f[512];
    float rbuf[512];
    float tmp[512];
    S32 off = 0;
    DWORD now_tap = GetTickCount();
    int do_ray = (slot < ATMOS_POSITIONAL_VOICES && !g_h2_slots[slot].protect_center);
    int ray_live = (do_ray && g_h2_slots[slot].ray_params.valid && (now_tap - g_h2_slots[slot].last_ray_ms < 250));
    int want_refl = (ray_live && live_vol >= 0.05f && g_h2_slots[slot].ray_params.ceiling_refl_gain > 0.02f);

    /* Reset per-slot DSP state ONLY here on the Miles mixer thread (zero cross-thread race!) */
    if (do_ray) {
        LONG dgen = g_h2_slots[slot].dsp_gen;
        if (st->last_dsp_gen != dgen) {
            mcc_ray_dsp_reset(&g_h2_ray_dsp[slot]);
            st->last_dsp_gen = dgen;
        }
    }

    if (live_vol > 0.01f && InterlockedIncrement(&g_tap_proc_logs) <= 8) {
        logf_raw("[ATMOS_TAP] slot=%d s=%p n=%d live_vol=%.3f pos=(%.2f,%.2f,%.2f)",
                 slot, st->sample, n_samples, live_vol, sx, sy, sz);
    }

    while (off < n_samples) {
        S32 blk = n_samples - off;
        S32 k;
        if (blk > 512) blk = 512;
        for (k = 0; k < blk; k++) {
            raw_f[k] = (float)src[off + k] * (1.0f / 32768.0f);
        }
        if (do_ray) {
            if (ray_live) {
                int got_r = mcc_ray_dsp_process(&g_h2_ray_dsp[slot], raw_f, (int)blk, 1, 48000,
                                                &g_h2_slots[slot].ray_params, want_refl ? rbuf : NULL);
                if (want_refl && got_r) {
                    float rscale = live_vol * dsb_v * 0.20f;
                    for (k = 0; k < blk; k++) {
                        rbuf[k] = mcc_soft_clip(rbuf[k] * rscale, 0.20f, 0.28f);
                    }
                    atmos_push_ray_refl(rbuf, (unsigned)blk,
                                        g_h2_slots[slot].ray_params.ceiling_refl_dir[0],
                                        g_h2_slots[slot].ray_params.ceiling_refl_dir[2]);
                }
                if (g_ray.reverb_push && live_vol >= 0.05f) {
                    g_ray.reverb_push(raw_f, (int)blk, live_vol * dsb_v * 0.45f);
                }
            } else {
                MccRayVoiceParams neutral;
                memset(&neutral, 0, sizeof neutral);
                neutral.eq_low = neutral.eq_mid = neutral.eq_high = 1.0f;
                mcc_ray_dsp_process(&g_h2_ray_dsp[slot], raw_f, (int)blk, 1, 48000, &neutral, NULL);
            }
        }
        for (k = 0; k < blk; k++) {
            cg += (tgt - cg) * (tgt > cg ? 0.04f : 0.004f);
            tmp[k] = mcc_soft_clip(raw_f[k] * cg, 0.86f, 0.97f);
            if (cut > 0.0f || st->bed_cut > 0.0005f) {
                st->bed_cut += (cut - st->bed_cut) * 0.0025f;
                if (cut == 0.0f && st->bed_cut <= 0.0005f) st->bed_cut = 0.0f;
            }
            if (do_ray || cut > 0.0f || st->bed_cut > 0.0f) {
                float ds = raw_f[k] * (1.0f - st->bed_cut) * 32767.0f;
                if (ds > 32767.0f) ds = 32767.0f;
                else if (ds < -32768.0f) ds = -32768.0f;
                dst[off + k] = (short)ds;
            }
        }
        atmos_push_obj(slot, tmp, (unsigned)blk, 1, sx, sy, sz, 1);
        off += blk;
    }
    st->cur_gain = cg;
}

static void atmos_tap_register(void)
{
    typedef SINTa (*pfn_alloc)(U32);
    typedef S32   (*pfn_reg)(SINTa, const char *, S32, const RibEntry *);
    static pfn_alloc o_rib_alloc;
    static pfn_reg   o_rib_reg;
    if (g_tap_prov) return;
    if (!o_rib_alloc) o_rib_alloc = (pfn_alloc)orig("RIB_alloc_provider_handle");
    if (!o_rib_reg)   o_rib_reg   = (pfn_reg)orig("RIB_register_interface");
    if (!o_rib_alloc || !o_rib_reg) return;

    SINTa prov = o_rib_alloc(0);
    if (!prov) return;

    RibEntry flt_if[13] = {
        { 0, 0, "PROVIDER_property",   (SINTa)AtmosTap_provider_prop, 0, 0 },
        { 1, 0, "Name",                (SINTa)(int)0xFFFFFF9C,        (S32)0x80000007, 0 },
        { 1, 0, "Version",             (SINTa)(int)0xFFFFFF9B,        (S32)0x80000001, 0 },
        { 1, 0, "Flags",               0,                             (S32)0x80000001, 0 },
        { 0, 0, "FLT_startup",         (SINTa)AtmosTap_startup,       0, 0 },
        { 0, 0, "FLT_error",           (SINTa)AtmosTap_error,         0, 0 },
        { 0, 0, "FLT_shutdown",        (SINTa)AtmosTap_shutdown,      0, 0 },
        { 0, 0, "FLT_open_driver",     (SINTa)AtmosTap_open_driver,   0, 0 },
        { 0, 0, "FLT_close_driver",    (SINTa)AtmosTap_close_driver,  0, 0 },
        { 0, 0, "FLT_premix_process",  (SINTa)AtmosTap_premix,        0, 0 },
        { 0, 0, "FLT_postmix_process", (SINTa)AtmosTap_postmix,       0, 0 },
        { 1, 0, "Sample_state_size",   2,                             (S32)0x80000001, 0 },
        { 1, 0, "Driver_state_size",   1,                             (S32)0x80000001, 0 },
    };
    RibEntry smp_if[4] = {
        { 0, 0, "FLTSMP_open_sample",     (SINTa)AtmosTap_open_sample,    0, 0 },
        { 0, 0, "FLTSMP_close_sample",    (SINTa)AtmosTap_close_sample,   0, 0 },
        { 0, 0, "FLTSMP_sample_process",  (SINTa)AtmosTap_sample_process, 0, 0 },
        { 0, 0, "FLTSMP_sample_property", (SINTa)AtmosTap_sample_prop,    0, 0 },
    };

    S32 r1 = o_rib_reg(prov, "MSS pipeline filter", 13, flt_if);
    S32 r2 = o_rib_reg(prov, "Pipeline filter sample services", 4, smp_if);
    if (r1 == 0 && r2 == 0) {
        g_tap_prov = prov;
        logf_raw("[ok] [SpatialAtmos] Registered custom Miles RIB filter AtmosTap (prov=0x%I64X)", prov);
    } else {
        logf_raw("[SpatialAtmos] RIB_register_interface failed: r1=%d r2=%d", r1, r2);
    }
}

void Hook_AIL_set_listener_3D_position(HDIGDRIVER dig, F32 x, F32 y, F32 z)
{
    ORIG(void, AIL_set_listener_3D_position, (HDIGDRIVER, F32, F32, F32));
    if ((fabsf(x) > 0.01f || fabsf(y) > 0.01f || fabsf(z) > 0.01f) && InterlockedIncrement(&g_lispos_logs) <= 10)
        logf_raw("[LIS_POS] dig=%p (%.2f, %.2f, %.2f)", dig, x, y, z);
    o_AIL_set_listener_3D_position(dig, x, y, z);
}

void Hook_AIL_set_listener_3D_orientation(HDIGDRIVER dig, F32 fx, F32 fy, F32 fz, F32 ux, F32 uy, F32 uz)
{
    ORIG(void, AIL_set_listener_3D_orientation, (HDIGDRIVER, F32, F32, F32, F32, F32, F32));
    if (InterlockedIncrement(&g_lisori_logs) <= 10)
        logf_raw("[LIS_ORI] dig=%p face=(%.2f,%.2f,%.2f) up=(%.2f,%.2f,%.2f)", dig, fx, fy, fz, ux, uy, uz);
    o_AIL_set_listener_3D_orientation(dig, fx, fy, fz, ux, uy, uz);
}

S32 Hook_AIL_calculate_3D_channel_levels(
    HDIGDRIVER drv, F32 *levels, void *a3,
    MssVec3 *src_pos, MssVec3 *src_face, MssVec3 *src_up,
    F32 in_ang, F32 out_ang, F32 out_vol, F32 max_d, F32 min_d,
    MssVec3 *lis_pos, MssVec3 *lis_face, MssVec3 *lis_up,
    F32 rolloff, MssVec3 *vel, void *a17)
{
    typedef S32 (*pfn_c3d)(HDIGDRIVER, F32 *, void *, MssVec3 *, MssVec3 *, MssVec3 *,
                           F32, F32, F32, F32, F32, MssVec3 *, MssVec3 *, MssVec3 *,
                           F32, MssVec3 *, void *);
    static pfn_c3d o_c3d;
    if (!o_c3d) o_c3d = (pfn_c3d)orig("AIL_calculate_3D_channel_levels");
    S32 ret = o_c3d(drv, levels, a3, src_pos, src_face, src_up, in_ang, out_ang, out_vol, max_d, min_d,
                    lis_pos, lis_face, lis_up, rolloff, vel, a17);
    LONG tot = InterlockedIncrement(&g_calc3d_total);


    if (levels && src_pos && lis_pos) {
        float dx = src_pos->x - lis_pos->x;
        float dy = src_pos->y - lis_pos->y; /* +Y = vertical UP (Halo 2 already swapped Y and Z!) */
        float dz = src_pos->z - lis_pos->z;
        float dist = sqrtf(dx*dx + dy*dy + dz*dz);

        if (dist > 0.01f) {
            /* Miles left-handed listener basis: fwd=lis_face, up=lis_up, right=cross(up, fwd) */
            float fx = lis_face ? lis_face->x : 1.0f, fy = lis_face ? lis_face->y : 0.0f, fz = lis_face ? lis_face->z : 0.0f;
            float fl = sqrtf(fx*fx + fy*fy + fz*fz);
            if (fl > 1e-5f) { fx /= fl; fy /= fl; fz /= fl; } else { fx = 1.0f; fy = 0.0f; fz = 0.0f; }

            float ux = lis_up ? lis_up->x : 0.0f, uy = lis_up ? lis_up->y : 1.0f, uz = lis_up ? lis_up->z : 0.0f;
            float ul = sqrtf(ux*ux + uy*uy + uz*uz);
            if (ul > 1e-5f) { ux /= ul; uy /= ul; uz /= ul; } else { ux = 0.0f; uy = 1.0f; uz = 0.0f; }

            float rix = uy*fz - uz*fy, riy = uz*fx - ux*fz, riz = ux*fy - uy*fx;
            float rl = sqrtf(rix*rix + riy*riy + riz*riz);
            if (rl > 1e-5f) { rix /= rl; riy /= rl; riz /= rl; } else { rix = 0.0f; riy = 0.0f; riz = -1.0f; }

            /* Project onto Windows Spatial Audio basis (+X right, +Y up, -Z front) */
            MccRayVoiceParams rp;
            memset(&rp, 0, sizeof rp);
            if (g_ray.set_listener && g_ray.update_voice) {
                float wpos[3], wfwd[3], wup[3], wright[3];
                if (h2_read_world_camera(wpos, wfwd, wup, wright)) {
                    /* Miles listener-local is in METERS while wpos is in BLAM UNITS (1 unit = 3.048 m)! */
                    const float METERS_TO_BLAM = 1.0f / 3.048f;
                    float lf = dx * METERS_TO_BLAM;
                    float lu = dy * METERS_TO_BLAM;
                    float lr = -dz * METERS_TO_BLAM;
                    float ex = wpos[0] + lf*wfwd[0] + lr*wright[0] + lu*wup[0];
                    float ey = wpos[1] + lf*wfwd[1] + lr*wright[1] + lu*wup[1];
                    float ez = wpos[2] + lf*wfwd[2] + lr*wright[2] + lu*wup[2];
                    /* Stable spatial voice key (avoids stack src_pos pointer collision!) */
                    uint64_t vkey = ((uint64_t)(uint32_t)(int)(ex * 2.0f) << 32) ^
                                    ((uint64_t)(uint32_t)(int)(ey * 2.0f) << 16) ^
                                    (uint64_t)(uint32_t)(int)(ez * 2.0f) ^ 0x48320001ULL;
                    g_ray.set_listener(MCC_GAME_HALO2, wpos[0], wpos[1], wpos[2],
                                       wfwd[0], wfwd[1], wfwd[2], wup[0], wup[1], wup[2]);
                    /* Raytrace world-space 3D voices (>= 1.5m away) and skip pure center 2D dialogue/UI
                       so 1st-person weapons, grenades, and center speech stay 100% untouched! */
                    int pure_center_2d = (levels[2] > 0.45f && (levels[0] + levels[1] + levels[4] + levels[5]) < 0.15f);
                    if (dist >= 1.5f && !pure_center_2d) {
                        g_ray.update_voice(vkey, MCC_GAME_HALO2, ex, ey, ez, &rp);
                    }
                }
            }
            float px = dx*rix + dy*riy + dz*riz;
            float py = dx*ux  + dy*uy  + dz*uz;
            float pf = dx*fx  + dy*fy  + dz*fz;
            float pz = -pf;

            /* Gears 5 / COD MW2019 Atmos Ceiling-Dome Projection:
               - Eye-level & below (py_raw <= 0.08): stays cleanly on ear-level plane (sy = 0.0)
               - Above player (py_raw > 0.08): steep dome curve pow(t, 0.55) lifts balconies/ships/
                 grenades cleanly into 60-88 deg overhead height speakers so ear-level speakers
                 never pull the overhead image back down! */
            float len = sqrtf(px*px + py*py + pz*pz);
            if (len > 1e-5f) { px /= len; py /= len; pz /= len; }
            if (!atmos_is_headphones()) {
                /* Home Theater Atmos Ceiling-Dome Projection:
                   lifts elevated sounds cleanly into up-firing/overhead speakers and
                   keeps eye-level & below-ear sounds on the horizontal plane. */
                float hlen = sqrtf(px*px + pz*pz);
                if (py > 0.05f) {
                    float t = clampf((py - 0.05f) / 0.60f, 0.0f, 1.0f);
                    float dome_y = powf(t, 0.72f) * 0.985f; /* smooth ceiling glide */
                    float dome_h = sqrtf(1.0f - dome_y * dome_y);
                    if (hlen > 1e-5f) {
                        px = (px / hlen) * dome_h;
                        pz = (pz / hlen) * dome_h;
                    } else {
                        px = 0.0f; pz = 0.0f;
                    }
                    py = dome_y;
                } else {
                    if (hlen > 1e-5f) { px /= hlen; pz /= hlen; }
                    py = 0.0f;
                }
            }

            /* Smoothstep near-player front-snap (inside 1.5m: Chief's own gunshots & grenade throws stay dry!) */
            if (dist < 1.5f) {
                float t = clampf((dist - 0.5f) / 1.0f, 0.0f, 1.0f);
                t = t * t * (3.0f - 2.0f * t);
                px = px * t;
                py = py * t;
                pz = -1.0f * (1.0f - t) + pz * t;
                len = sqrtf(px*px + py*py + pz*pz);
                if (len > 1e-5f) { px /= len; py /= len; pz /= len; }
            }

            /* Atmos dome sphere: tighter natural radius on headphones (0.45..1.45m), 1.0..1.8m on home theater */
            float rad = atmos_is_headphones()
                ? (0.45f + 1.0f * clampf(dist / 25.0f, 0.0f, 1.0f))
                : (1.0f + 0.8f * clampf(dist / 25.0f, 0.0f, 1.0f));
            float sx = px * rad, sy = py * rad, sz = pz * rad;

            float norm2 = 0.0f;
            int k;
            for (k = 0; k < 8; k++) norm2 += levels[k] * levels[k];
            if (norm2 > 1e-6f) {
                float inv = 1.0f / sqrtf(norm2);
                LONG idx = (InterlockedIncrement(&g_3d_hist_wr) - 1) & (H2_HIST_N - 1);
                Calc3dHist *h = &g_3d_hist[idx];
                h->valid = 0;
                h->driver = drv;
                for (k = 0; k < 8; k++) h->sig[k] = levels[k] * inv;
                h->sx = sx; h->sy = sy; h->sz = sz;
                h->dist = dist;
                h->ray_params = rp;
                h->tick = GetTickCount();
                h->valid = 1;
            }

            if (tot > 128 && InterlockedIncrement(&g_calc3d_logs) <= 15) {
                logf_raw("[3D_CALC #%ld] driver=%p src=(%.2f,%.2f,%.2f) dist=%.2f -> atmos=(%.2f,%.2f,%.2f) lv=(%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f)",
                         tot, drv, src_pos->x, src_pos->y, src_pos->z, dist, sx, sy, sz,
                         levels[0], levels[1], levels[2], levels[3], levels[4], levels[5], levels[6], levels[7]);
            }
        }
    }
    return ret;
}

void Hook_AIL_set_sample_channel_levels(HSAMPLE s, const S32 *src, const S32 *dst, const F32 *lv, S32 n)
{
    ORIG(void, AIL_set_sample_channel_levels, (HSAMPLE, const S32 *, const S32 *, const F32 *, S32));
    ORIG(S32, AIL_sample_channel_count, (HSAMPLE, S32 *));
    ORIG(SINTa, AIL_sample_processor, (HSAMPLE, S32));
    ORIG(SINTa, AIL_set_sample_processor, (HSAMPLE, S32, SINTa));
    LONG tot = InterlockedIncrement(&g_chanlv_total);
    if (s && (!lv || n != 8)) h2_release_sample(s);

    if (cfg.spatial_atmos && atmos_is_active() && g_tap_prov && s && lv && n == 8) {
        const H2VolEntry *entry = h2_find_sample(s);
        float norm2 = 0.0f;
        int k;
        for (k = 0; k < 8; k++) norm2 += lv[k] * lv[k];
        int center = lv[2]*lv[2] > 0.5f*norm2;
        int protect = lv[2]*lv[2] > 0.10f*norm2;
        float lv_norm = sqrtf(norm2);
        float sv = entry && entry->dig ? entry->vol : 0.0f;
        /* Allow quieter Classic 3D sounds down to 0.008 (overhead) / 0.015 (ear-level) */
        /* The first dialogue can be positioned during Miles warmup.
           Keep the old warmup guard for positional matches only. */
        if (!center && tot <= 260) {
            o_AIL_set_sample_channel_levels(s, src, dst, lv, n);
            return;
        }
        if (lv_norm > 0.006f && sv >= 0.008f) {
            float inv = 1.0f / lv_norm;
            float nlv[8];
            for (k = 0; k < 8; k++) nlv[k] = lv[k] * inv;

            /* Tight same-frame match (<= 20ms, dot > 0.985) so 2D/center gunfire NEVER false-matches!
               Always search 3D history first even if Center (lv[2]) is dominant, so elevated 3D
               sounds straight ahead of the player (balconies/Banshees) aren't forced to ear level! */
            DWORD now = GetTickCount();
            LONG wr = g_3d_hist_wr;
            int best_h = -1;
            float best_dot = 0.985f;
            for (k = 1; k <= H2_HIST_N; k++) {
                int idx = (int)((wr - k) & (H2_HIST_N - 1));
                Calc3dHist *h = &g_3d_hist[idx];
                if (!h->valid || h->driver != entry->dig) continue;
                if (now - h->tick > 20) continue;
                float dot = 0.0f;
                int c;
                for (c = 0; c < 8; c++) dot += nlv[c] * h->sig[c];
                if (dot > best_dot) {
                    best_dot = dot;
                    best_h = idx;
                    if (dot > 0.9998f) break;
                }
            }

            int use_center = (best_h < 0 && center);

            /* Check if s ALREADY owns an active slot (stationary sounds skip AIL_calculate_3D_channel_levels!) */
            int existing_slot = -1;
            int maxd = atmos_max_dyn();
            for (k = 0; k < ATMOS_MAX_VOICES; k++) {
                if (g_h2_slots[k].sample == s && g_h2_slots[k].active) { existing_slot = k; break; }
            }

            /* Follow a matched mono voice across the horizontal plane without
               releasing its object or resetting the audio queue. */
            if (existing_slot >= 0 && (existing_slot >= ATMOS_POSITIONAL_VOICES) != use_center) {
                h2_release_sample(s);
                existing_slot = -1;
            }
            if (best_h >= 0 || use_center) {
                Calc3dHist front = {.sz = -1.0f};
                Calc3dHist *h = use_center ? &front : &g_3d_hist[best_h];
                int elevated = h->sy > 0.12f;
                int slot = existing_slot, free_slot = -1, quiet_slot = -1;
                float eff_sv = (h->sy > 0.30f) ? (sv * 1.4f) : sv;
                float quiet_vol = eff_sv * 0.5f;
                if (slot < 0) {
                    /* Reserve the final third of dynamic objects for new height cues.
                       NEVER steal a live playing dynamic slot mid-waveform (causes audible pops!) —
                       prefer free/idle slots in [0..end) first so overflow voices smoothly use extra[20..120]! */
                    int limit = elevated ? maxd : maxd - maxd / 3;
                    int end = use_center ? ATMOS_MAX_VOICES : ATMOS_POSITIONAL_VOICES;
                    for (k = use_center ? ATMOS_POSITIONAL_VOICES : 0; k < end; k++) {
                        if (k >= limit && k < maxd) continue;
                        if (atmos_obj_pending(k) && now - g_h2_slots[k].last_ms < 250) continue;
                        if (!g_h2_slots[k].active || (now - g_h2_slots[k].last_ms > 250)) {
                            free_slot = k;
                            break;
                        } else if (k >= maxd && (now - g_h2_slots[k].start_ms > 300) && g_h2_slots[k].vol < quiet_vol) {
                            quiet_vol = g_h2_slots[k].vol;
                            quiet_slot = k;
                        }
                    }
                    slot = (free_slot >= 0) ? free_slot : quiet_slot;
                    if (slot < 0) InterlockedIncrement(&g_slot_misses);
                }

                if (slot >= 0) {
                    if (o_AIL_sample_channel_count(s, NULL) != 1) {
                        h2_release_sample(s);
                        o_AIL_set_sample_channel_levels(s, src, dst, lv, n);
                        return;
                    }
                    if (g_h2_slots[slot].sample != s || !g_h2_slots[slot].active) {
                        int same_recent = (g_h2_slots[slot].sample == s && (now - g_h2_slots[slot].last_ms < 200));
                        g_h2_slots[slot].active = 0;
                        g_h2_slots[slot].sample = s;
                        if (!same_recent) {
                            g_h2_slots[slot].tap_attached = 0;
                            g_h2_slots[slot].start_ms = now;
                            memset(&g_h2_slots[slot].ray_params, 0, sizeof g_h2_slots[slot].ray_params);
                            InterlockedIncrement(&g_h2_slots[slot].dsp_gen);
                            atmos_reset_obj(slot);
                        }
                    }
                    if (!g_h2_slots[slot].tap_attached) {
                        /* Leave the game's own stage-8 effects alone; attach AtmosTap to mono 3D voices
                           (including already-playing repeating environmental loops & NPCs). */
                        SINTa provider = o_AIL_sample_processor(s, 8);
                        if (!provider) {
                            o_AIL_set_sample_processor(s, 8, g_tap_prov);
                            provider = o_AIL_sample_processor(s, 8);
                        }
                        if (provider != g_tap_prov) {
                            g_h2_slots[slot].active = 0;
                            o_AIL_set_sample_channel_levels(s, src, dst, lv, n);
                            return;
                        }
                        g_h2_slots[slot].tap_attached = 1;
                    }
                    if (use_center && tot <= 260) InterlockedIncrement(&g_center_early);
                    g_h2_slots[slot].binding_ms = now;
                    g_h2_slots[slot].protect_center = use_center ? 1 : (elevated ? 0 : protect);
                    g_h2_slots[slot].sx = h->sx;
                    g_h2_slots[slot].sy = h->sy;
                    g_h2_slots[slot].sz = h->sz;
                    g_h2_slots[slot].vol = sv;
                    g_h2_slots[slot].last_ms = now;
                    if (!use_center && h->ray_params.valid) {
                        g_h2_slots[slot].ray_params = h->ray_params;
                        g_h2_slots[slot].last_ray_ms = now;
                    }
                    g_h2_slots[slot].active = 1;

                    if (!use_center && InterlockedIncrement(elevated ? &g_obj_bind_logs : &g_flat_logs) <= 15) {
                        logf_raw("[ATMOS_OBJ] slot=%d s=%p sv=%.3f dist=%.2f dot=%.4f pos=(%.2f,%.2f,%.2f)",
                                 slot, s, sv, h->dist, best_dot, h->sx, h->sy, h->sz);
                    }
                }
            } else if (existing_slot >= 0 && best_h < 0) {
                /* Stationary elevated 3D sound (no new 3D_CALC because pos didn't change): keep slot alive! */
                g_h2_slots[existing_slot].protect_center = 1;
                g_h2_slots[existing_slot].vol = sv;
                g_h2_slots[existing_slot].last_ms = now;
            } else {
                h2_release_sample(s);
            }
        } else {
            h2_release_sample(s);
        }
    }

    if (tick(C_chan_levels)) logf_raw("AIL_set_sample_channel_levels(%p, n=%d)", s, n);
    o_AIL_set_sample_channel_levels(s, src, dst, lv, n);
}

SINTa Hook_AIL_set_sample_processor(HSAMPLE s, S32 stage, SINTa provider)
{
    ORIG(SINTa, AIL_set_sample_processor, (HSAMPLE, S32, SINTa));
    if (InterlockedIncrement(&g_proc_logs) <= 12)
        logf_raw("[PROC] AIL_set_sample_processor(s=%p, stage=%d, prov=0x%I64X)", s, stage, provider);
    return o_AIL_set_sample_processor(s, stage, provider);
}

void Hook_AIL_start_sample(HSAMPLE s)
{
    ORIG(void, AIL_start_sample, (HSAMPLE));
    /* Miles can set position before starting a short voice. Only discard stale bindings. */
    DWORD now = GetTickCount();
    for (int i = 0; i < ATMOS_MAX_VOICES; i++) {
        if (g_h2_slots[i].active && g_h2_slots[i].sample == s) {
            if (now - g_h2_slots[i].start_ms <= 30) InterlockedIncrement(&g_kept_starts);
            else if (i >= ATMOS_POSITIONAL_VOICES && now - g_h2_slots[i].binding_ms <= 120)
                InterlockedIncrement(&g_center_refresh);
            else h2_release_sample(s);
            break;
        }
    }
    o_AIL_start_sample(s);
}

void Hook_AIL_end_sample(HSAMPLE s)
{
    ORIG(void, AIL_end_sample, (HSAMPLE));
    h2_release_sample(s);
    o_AIL_end_sample(s);
}

void Hook_AIL_release_sample_handle(HSAMPLE s)
{
    ORIG(void, AIL_release_sample_handle, (HSAMPLE));
    h2_release_sample(s);
    o_AIL_release_sample_handle(s);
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
        logf_raw("mss64 spatial proxy v3.12 loaded from %s (tweaks %s)", g_dir, cfg.enabled ? "ENABLED" : "disabled");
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
        if (!reserved) {
            atmos_stop();
            if (!InterlockedExchange(&g_summary_written, 1)) write_summary("process exit");
            if (g_logfile != INVALID_HANDLE_VALUE) CloseHandle(g_logfile);
        }
    }
    return TRUE;
}

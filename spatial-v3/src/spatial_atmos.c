/*
 * Windows Spatial Audio (ISpatialAudioClient / Dolby Atmos for Home Theater)
 * 3D Dynamic Object + 7.1.4 Static Bed Bridge for Halo 2 Anniversary.
 */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <initguid.h>
#include <objbase.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <spatialaudioclient.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include "spatial_atmos.h"
#include "../../ray-audio/steam_hrtf.h"

/* C1-continuous soft-knee limiter (value & slope = 1.0 at +/-knee, ZERO step-cliff pop!) */
static inline float soft_clip(float x, float knee, float ceil_v)
{
    float span = ceil_v - knee;
    if (x > knee)  return knee + span * tanhf((x - knee) / span);
    if (x < -knee) return -knee + span * tanhf((x + knee) / span);
    return x;
}

static const GUID kCLSID_MMDeviceEnumerator = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static const GUID kIID_IMMDeviceEnumerator  = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };
static const GUID kIID_ISpatialAudioClient  = { 0xBBF8E066, 0xAAAA, 0x49BE, { 0x9A, 0x4D, 0xFD, 0x2A, 0x85, 0x8E, 0xA2, 0x7F } };
static const GUID kIID_ISpatialAudioObjectRenderStream = { 0xBAB5F473, 0xB423, 0x477B, { 0x85, 0xF5, 0xB5, 0xA3, 0x32, 0xA0, 0x41, 0x53 } };
static const GUID kIID_IAudioClient         = { 0x1CB9AD4C, 0xDBFA, 0x4C32, { 0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2 } };
static const GUID kIID_IAudioRenderClient   = { 0xF294ACFC, 0x3146, 0x4483, { 0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2 } };

#define ATMOS_RING_FRAMES 8192
#define ATMOS_RING_MASK   (ATMOS_RING_FRAMES - 1)
#define BED_CAPACITY 32768
#define BED_MASK (BED_CAPACITY - 1)
#define ATMOS_BED_IN_CH   8
#define ATMOS_BED_CH      12
#define ATMOS_TOP_DLY     1024
#define ATMOS_TOP_MASK    (ATMOS_TOP_DLY - 1)

static const AudioObjectType BED_TYPES[ATMOS_BED_CH] = {
    AudioObjectType_FrontLeft,
    AudioObjectType_FrontRight,
    AudioObjectType_FrontCenter,
    AudioObjectType_LowFrequency,
    AudioObjectType_BackLeft,
    AudioObjectType_BackRight,
    AudioObjectType_SideLeft,
    AudioObjectType_SideRight,
    AudioObjectType_TopFrontLeft,
    AudioObjectType_TopFrontRight,
    AudioObjectType_TopBackLeft,
    AudioObjectType_TopBackRight
};

typedef struct {
    float ring[ATMOS_RING_FRAMES];
    volatile LONG wr;
    volatile LONG rd;
    volatile float sx, sy, sz;
    volatile int pos_valid;
    float cur_sx, cur_sy, cur_sz;
    float azimuth, elevation, radius;
    int cur_init;
    int primed;
    LONG waiting_wr;
    int wait_ticks;
    volatile LONG generation, rendered_generation, rendered_ms;
    volatile LONG pending_reset;
    float last_s;
    int need_fadein;
    int had_partial;
    float pan_g[ATMOS_BED_CH];
    int pan_init;
} AtmosObjBuf;

typedef struct {
    float ring[BED_CAPACITY * ATMOS_BED_IN_CH];
    volatile LONG wr;
    volatile LONG rd;
    int primed;
    LONG under, over, played;
    float peak, center, fill;
} AtmosBedBuf;

static AtmosBedBuf g_beds[ATMOS_MAX_BEDS];
static float g_bed_last[ATMOS_BED_CH];
static int g_bed_fadein[ATMOS_BED_CH];
static float g_bed_lim_env;
static float g_top_lim_env;
static LONG g_stat_obj_mid_under;
static LONG g_stat_obj_tail;
static DWORD g_stat_last_ms;
static float g_top_hpf_x1[4], g_top_hpf_y1[4];
static volatile float g_height_gain = 0.85f;
static AtmosObjBuf g_objs[ATMOS_MAX_VOICES];
static float g_top_refl_acc[ATMOS_RING_FRAMES * 4];
static volatile LONG g_top_refl_rd = 0, g_top_refl_wr = 0;
static CRITICAL_SECTION g_top_refl_cs;
static int g_top_refl_cs_init = 0;

static float g_center_fill;
void atmos_set_center_fill(float gain)
{
    g_center_fill = fminf(0.6f, fmaxf(0.0f, gain));
}

void atmos_set_height_gain(float gain)
{
    if (gain < 0.0f) gain = 0.0f;
    if (gain > 2.0f) gain = 2.0f;
    g_height_gain = gain;
}

static volatile int g_active;
static volatile int g_stop;
static volatile int g_max_dyn;
static volatile int g_output_mode = ATMOS_MODE_AUTO;
static volatile int g_is_headphones = 0;
static int g_sr = 48000;

static char g_sofa_path[MAX_PATH];

void atmos_set_output_mode(int mode)
{
    if (mode != ATMOS_MODE_HOME_THEATER && mode != ATMOS_MODE_HEADPHONES && mode != ATMOS_MODE_STEAM_HRTF)
        mode = ATMOS_MODE_AUTO;
    g_output_mode = mode;
}

void atmos_set_sofa_path(const char *path)
{
    if (!path) { g_sofa_path[0] = 0; return; }
    strncpy(g_sofa_path, path, MAX_PATH - 1);
    g_sofa_path[MAX_PATH - 1] = 0;
}

int atmos_is_headphones(void) { return g_is_headphones; }
static atmos_log_fn g_log;
static HANDLE g_thread;
static HANDLE g_init_ev;

static void alog(const char *fmt, ...)
{
    /* Forward simple formatted string through audio_fix logf_ */
    char buf[512];
    va_list ap;
    if (!g_log) return;
    va_start(ap, fmt);
    _vsnprintf(buf, sizeof buf - 1, fmt, ap);
    buf[sizeof buf - 1] = 0;
    va_end(ap);
    g_log("%s", buf);
}

void atmos_push_bed_idx(int bed_idx, const float *interleaved, unsigned frames, int nch)
{
    unsigned f;
    LONG wr;
    AtmosBedBuf *b;
    if (!g_active || !interleaved || frames == 0 || nch <= 0) return;
    if (bed_idx < 0 || bed_idx >= ATMOS_MAX_BEDS) return;
    b = &g_beds[bed_idx];
    wr = b->wr;
    for (f = 0; f < frames; f++) {
        unsigned idx = (unsigned)(wr & BED_MASK) * ATMOS_BED_IN_CH;
        const float *src = interleaved + (size_t)f * (size_t)nch;
        int c;
        for (c = 0; c < ATMOS_BED_IN_CH; c++) {
            b->ring[idx + c] = (c < nch) ? src[c] : 0.0f;
        }
        wr++;
    }
    InterlockedExchange(&b->wr, wr);
}

void atmos_push_bed(const float *interleaved, unsigned frames, int nch)
{
    atmos_push_bed_idx(0, interleaved, frames, nch);
}

void atmos_push_bed2(const float *interleaved, unsigned frames, int nch)
{
    atmos_push_bed_idx(1, interleaved, frames, nch);
}

int atmos_overhead_live(int slot)
{
    if (!g_active || slot < 0 || slot >= g_max_dyn) return 0;
    AtmosObjBuf *o = &g_objs[slot];
    DWORD stamp = (DWORD)o->rendered_ms;
    return stamp && GetTickCount() - stamp <= 25 &&
           o->rendered_generation == o->generation && o->wr - o->rd >= 240;
}

int atmos_obj_pending(int slot)
{
    return slot >= 0 && slot < ATMOS_MAX_VOICES && g_objs[slot].wr != g_objs[slot].rd;
}

void atmos_reset_obj(int slot)
{
    AtmosObjBuf *o;
    if (slot < 0 || slot >= ATMOS_MAX_VOICES) return;
    o = &g_objs[slot];
    InterlockedIncrement(&o->generation);
    InterlockedExchange(&o->rendered_ms, 0);
    o->pos_valid = 0;
    InterlockedExchange(&o->rd, o->wr);
    InterlockedExchange(&o->pending_reset, 1);
}

void atmos_push_obj(int slot, const float *in, unsigned frames, int stride,
                    float sx, float sy, float sz, int valid)
{
    AtmosObjBuf *o;
    unsigned f;
    LONG wr;
    if (!g_active || slot < 0 || slot >= ATMOS_MAX_VOICES || !in || frames == 0 || stride <= 0) return;
    o = &g_objs[slot];
    if (valid) {
        o->sx = sx; o->sy = sy; o->sz = sz;
        o->pos_valid = 1;
    }
    wr = o->wr;
    for (f = 0; f < frames; f++) {
        o->ring[wr & ATMOS_RING_MASK] = in[(size_t)f * (size_t)stride];
        wr++;
    }
    InterlockedExchange(&o->wr, wr);
}

void atmos_push_ray_refl(const float *mono, unsigned frames, float sx, float sz)
{
    float hlen, nx, nz, r, f, g0, g1, g2, g3;
    LONG base_wr, w;
    unsigned i;
    if (!g_active || !mono || frames == 0 || !g_top_refl_cs_init) return;
    hlen = sqrtf(sx * sx + sz * sz);
    nx = (hlen > 1e-4f) ? (sx / hlen) : 0.0f;
    nz = (hlen > 1e-4f) ? (sz / hlen) : -1.0f;
    r = 0.5f + 0.5f * nx; if (r < 0.0f) r = 0.0f; if (r > 1.0f) r = 1.0f;
    f = 0.5f - 0.5f * nz; if (f < 0.0f) f = 0.0f; if (f > 1.0f) f = 1.0f;
    g0 = sqrtf((1.0f - r) * f);
    g1 = sqrtf(r * f);
    g2 = sqrtf((1.0f - r) * (1.0f - f));
    g3 = sqrtf(r * (1.0f - f));

    if (!TryEnterCriticalSection(&g_top_refl_cs)) return;
    base_wr = g_top_refl_rd + 960;
    if (g_top_refl_wr < base_wr) g_top_refl_wr = base_wr;
    w = base_wr;
    for (i = 0; i < frames; i++) {
        unsigned idx = (unsigned)((w + (LONG)i) & ATMOS_RING_MASK) * 4;
        float s = mono[i] * 0.70f;
        g_top_refl_acc[idx + 0] += s * g0;
        g_top_refl_acc[idx + 1] += s * g1;
        g_top_refl_acc[idx + 2] += s * g2;
        g_top_refl_acc[idx + 3] += s * g3;
    }
    if (w + (LONG)frames > g_top_refl_wr) g_top_refl_wr = w + (LONG)frames;
    LeaveCriticalSection(&g_top_refl_cs);
}

static int (__cdecl *g_reverb_pull)(float *, float *, float *, float *, int) = NULL;
static void (__cdecl *g_mix_get)(void *) = NULL;

typedef struct {
    float dyn_gain;
    float height_gain;
    float bed_gain;
    float directionality;
    float elevation_lift;
    float turn_smooth_ms;
} H2SpeakerMix;

void atmos_set_reverb_pull(int (__cdecl *fn)(float *, float *, float *, float *, int))
{
    g_reverb_pull = fn;
}

void atmos_set_mix_get(void (__cdecl *fn)(void *))
{
    g_mix_get = fn;
}

static int atmos_pull_ray_refl(float out[4][2048], UINT32 frames)
{
    int has_sig = 0;
    UINT32 f;
    if (!g_top_refl_cs_init || frames == 0) return 0;
    if (frames > 2048) frames = 2048;
    EnterCriticalSection(&g_top_refl_cs);
    {
        LONG rd = g_top_refl_rd;
        LONG avail = g_top_refl_wr - rd;
        if (avail > 0) {
            UINT32 n = (UINT32)avail < frames ? (UINT32)avail : frames;
            for (f = 0; f < n; f++) {
                unsigned idx = (unsigned)((rd + (LONG)f) & ATMOS_RING_MASK) * 4;
                int c;
                for (c = 0; c < 4; c++) {
                    float v = g_top_refl_acc[idx + c];
                    g_top_refl_acc[idx + c] = 0.0f;
                    out[c][f] = v;
                    if (v > 1e-5f || v < -1e-5f) has_sig = 1;
                }
            }
            for (f = n; f < frames; f++) {
                out[0][f] = out[1][f] = out[2][f] = out[3][f] = 0.0f;
            }
            g_top_refl_rd = rd + (LONG)n;
        } else {
            for (int c = 0; c < 4; c++) memset(out[c], 0, (size_t)frames * sizeof(float));
        }
    }
    LeaveCriticalSection(&g_top_refl_cs);
    if (g_reverb_pull) {
        static float rev_q[4][2048];
        if (g_reverb_pull(rev_q[0], rev_q[1], rev_q[2], rev_q[3], (int)frames)) {
            for (int c = 0; c < 4; c++) {
                for (f = 0; f < frames; f++) out[c][f] += rev_q[c][f];
            }
            has_sig = 1;
        }
    }
    return has_sig;
}

static void run_steam_hrtf_h2(IMMDevice *dev)
{
    enum { SH_DYN = 64 };
    wchar_t dir[MAX_PATH] = {0};
    HMODULE self = NULL;
    SteamHrtfEngine sh;
    SteamHrtfVoice *dyn_v = NULL;
    SteamHrtfVoice bed_v[8];
    SteamHrtfVoice top_v[4];
    int dyn_live[SH_DYN] = {0}, dyn_idle[SH_DYN] = {0};
    IAudioClient *ac = NULL;
    IAudioRenderClient *rc = NULL;
    HANDLE ev = NULL;
    UINT32 buf_frames = 0;
    WAVEFORMATEXTENSIBLE wfxe;
    static const GUID kSubFloat = { 0x00000003, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71 } };
    /* Virtual ITU 7.1 bed speaker directions (+X right, +Y up, -Z front) */
    static const float bed_dir[8][3] = {
        { -0.50f, 0.0f, -0.866f }, /* FL -30 deg */
        {  0.50f, 0.0f, -0.866f }, /* FR +30 deg */
        {  0.00f, 0.0f, -1.000f }, /* FC   0 deg */
        {  0.00f, 0.0f, -1.000f }, /* LFE (passed direct) */
        { -0.64f, 0.0f,  0.766f }, /* BL -140 deg */
        {  0.64f, 0.0f,  0.766f }, /* BR +140 deg */
        { -0.98f, 0.0f,  0.174f }, /* SL -100 deg */
        {  0.98f, 0.0f,  0.174f }, /* SR +100 deg */
    };
    static const float top_dir[4][3] = {
        { -0.50f, 0.707f, -0.50f }, /* TFL */
        {  0.50f, 0.707f, -0.50f }, /* TFR */
        { -0.50f, 0.707f,  0.50f }, /* TBL */
        {  0.50f, 0.707f,  0.50f }, /* TBR */
    };
    int i, ok = 1;

    memset(&sh, 0, sizeof sh);
    memset(bed_v, 0, sizeof bed_v);
    memset(top_v, 0, sizeof top_v);
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCWSTR)(void *)&run_steam_hrtf_h2, &self) && self) {
        GetModuleFileNameW(self, dir, MAX_PATH);
        { wchar_t *sl = wcsrchr(dir, L'\\'); if (sl) *sl = 0; }
        /* Try ..\MCC\Binaries\Win64\phonon.dll first, then halo2\phonon.dll */
        {
            wchar_t mcc_dir[MAX_PATH] = {0};
            wcsncpy(mcc_dir, dir, MAX_PATH - 32);
            wcscat(mcc_dir, L"\\..\\MCC\\Binaries\\Win64");
            if (!steam_hrtf_init(&sh, mcc_dir, 48000, g_sofa_path)) {
                if (!steam_hrtf_init(&sh, dir, 48000, g_sofa_path)) {
                    alog("[SteamHRTF] Failed to load phonon.dll for Halo 2");
                    return;
                }
            }
        }
    } else if (!steam_hrtf_init(&sh, NULL, 48000, g_sofa_path)) {
        alog("[SteamHRTF] Failed to load phonon.dll for Halo 2");
        return;
    }

    dyn_v = (SteamHrtfVoice *)calloc(SH_DYN, sizeof(SteamHrtfVoice));
    if (!dyn_v) goto done;
    for (i = 0; i < SH_DYN && ok; i++) ok = steam_hrtf_voice_init(&sh, &dyn_v[i]);
    for (i = 0; i < 8 && ok; i++) if (i != 3) ok = steam_hrtf_voice_init(&sh, &bed_v[i]);
    for (i = 0; i < 4 && ok; i++) ok = steam_hrtf_voice_init(&sh, &top_v[i]);
    if (!ok) goto done;

    memset(&wfxe, 0, sizeof wfxe);
    wfxe.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    wfxe.Format.nChannels = 2;
    wfxe.Format.nSamplesPerSec = 48000;
    wfxe.Format.wBitsPerSample = 32;
    wfxe.Format.nBlockAlign = 8;
    wfxe.Format.nAvgBytesPerSec = 48000 * 8;
    wfxe.Format.cbSize = 22;
    wfxe.Samples.wValidBitsPerSample = 32;
    wfxe.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    wfxe.SubFormat = kSubFloat;

    if (FAILED(IMMDevice_Activate(dev, &kIID_IAudioClient, CLSCTX_INPROC_SERVER, NULL, (void **)&ac)) || !ac) goto done;
    ev = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!ev) goto done;
    if (FAILED(IAudioClient_Initialize(ac, AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
            200000, 0, &wfxe.Format, NULL))) goto done;
    if (FAILED(IAudioClient_SetEventHandle(ac, ev))) goto done;
    if (FAILED(IAudioClient_GetBufferSize(ac, &buf_frames)) || !buf_frames) goto done;
    if (FAILED(IAudioClient_GetService(ac, &kIID_IAudioRenderClient, (void **)&rc)) || !rc) goto done;
    if (FAILED(IAudioClient_Start(ac))) goto done;

    g_is_headphones = 1;
    g_max_dyn = SH_DYN;
    g_active = 1;
    alog("[ok] [SteamHRTF] Valve Steam Audio 3D Binaural HRTF Active for Halo 2! hrtf=%s maxDyn=%d",
         sh.using_sofa ? g_sofa_path : "MIT KEMAR (built-in)", SH_DYN);
    SetEvent(g_init_ev);

    {
        float bed_ch[8][2048];
        float top_ch[4][2048];
        float obj_tmp[2048];
        float sh_bed_last[ATMOS_MAX_BEDS][8];
        int   sh_bed_fadein[ATMOS_MAX_BEDS];
        float sh_lim_env = 0.0f;
        float sh_lpl = 0.0f, sh_lpr = 0.0f;
        memset(sh_bed_last, 0, sizeof sh_bed_last);
        memset(sh_bed_fadein, 0, sizeof sh_bed_fadein);
        while (!g_stop) {
            UINT32 pad = 0, frames = 0;
            BYTE *raw = NULL;
            float *out_lr;
            int bi, c;
            UINT32 f;
            if (WaitForSingleObject(ev, 50) != WAIT_OBJECT_0) continue;
            if (FAILED(IAudioClient_GetCurrentPadding(ac, &pad))) continue;
            frames = (buf_frames > pad) ? (buf_frames - pad) : 0;
            if (!frames) continue;
            if (frames > 2048) frames = 2048;
            if (FAILED(IAudioRenderClient_GetBuffer(rc, frames, &raw)) || !raw) continue;
            out_lr = (float *)raw;
            memset(out_lr, 0, (size_t)frames * 2 * sizeof(float));

            /* 1) Mix 7.1 bed streams with smooth click-free underrun fade-out/fade-in */
            for (c = 0; c < 8; c++) memset(bed_ch[c], 0, (size_t)frames * sizeof(float));
            for (bi = 0; bi < ATMOS_MAX_BEDS; bi++) {
                AtmosBedBuf *b = &g_beds[bi];
                LONG rd = b->rd, wr = b->wr, avail = wr - rd;
                UINT32 copy;
                if (!b->primed) {
                    if (avail >= 1920) { b->primed = 1; sh_bed_fadein[bi] = 1; }
                    else continue;
                }
                if (avail > BED_CAPACITY / 2) { rd = wr - 2400; avail = wr - rd; sh_bed_fadein[bi] = 1; }
                copy = (avail > 0) ? ((UINT32)avail < frames ? (UINT32)avail : frames) : 0;
                for (f = 0; f < copy; f++) {
                    unsigned idx = (unsigned)((rd + (LONG)f) & BED_MASK) * ATMOS_BED_IN_CH;
                    float env = (sh_bed_fadein[bi] && f < 64) ? ((float)f / 64.0f) : 1.0f;
                    for (c = 0; c < 8; c++) {
                        float s = b->ring[idx + c] * env;
                        bed_ch[c][f] += s;
                        if (f + 1 == copy) sh_bed_last[bi][c] = s;
                    }
                }
                if (copy > 0) {
                    sh_bed_fadein[bi] = 0;
                    InterlockedExchange(&b->rd, rd + (LONG)copy);
                }
                if (copy < frames) {
                    for (c = 0; c < 8; c++) {
                        float lv = sh_bed_last[bi][c];
                        for (f = copy; f < frames; f++) {
                            lv *= 0.90f;
                            bed_ch[c][f] += lv;
                        }
                        sh_bed_last[bi][c] = lv;
                    }
                    if (copy == 0) sh_bed_fadein[bi] = 1;
                }
            }
            for (c = 0; c < 8; c++) {
                if (c == 3) {
                    for (f = 0; f < frames; f++) {
                        float lf = bed_ch[3][f] * 0.22f;
                        out_lr[f * 2 + 0] += lf;
                        out_lr[f * 2 + 1] += lf;
                    }
                } else {
                    steam_hrtf_voice_process(&sh, &bed_v[c], bed_ch[c], out_lr, frames,
                                             bed_dir[c][0], bed_dir[c][1], bed_dir[c][2], 1.0f, 0.32f, 1);
                }
            }

            /* 2) Render raytraced overhead early reflections through 4 overhead SteamHRTF speakers */
            if (atmos_pull_ray_refl(top_ch, frames)) {
                for (c = 0; c < 4; c++) {
                    steam_hrtf_voice_process(&sh, &top_v[c], top_ch[c], out_lr, frames,
                                             top_dir[c][0], top_dir[c][1], top_dir[c][2], 1.0f, 0.50f, 1);
                }
            }

            /* 2b) Render center-channel dialogue backup slots (ATMOS_POSITIONAL_VOICES..ATMOS_MAX_VOICES-1) */
            for (i = ATMOS_POSITIONAL_VOICES; i < ATMOS_MAX_VOICES; i++) {
                AtmosObjBuf *o = &g_objs[i];
                LONG rd = o->rd, wr = o->wr, avail = wr - rd;
                UINT32 copy;
                if (avail <= 0) continue;
                if (avail > ATMOS_RING_FRAMES / 2) { rd = wr - 1920; avail = wr - rd; }
                copy = (UINT32)avail < frames ? (UINT32)avail : frames;
                for (f = 0; f < copy; f++) {
                    float s = o->ring[(rd + (LONG)f) & ATMOS_RING_MASK] * 0.42f;
                    out_lr[f * 2 + 0] += s;
                    out_lr[f * 2 + 1] += s;
                }
                InterlockedExchange(&o->rd, rd + (LONG)copy);
                o->rendered_generation = o->generation;
                InterlockedExchange(&o->rendered_ms, (LONG)GetTickCount());
            }

            H2SpeakerMix smix = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 22.0f };
            if (g_mix_get) g_mix_get(&smix);

            /* 3) Render active dynamic 3D objects through Steam Audio Binaural HRTF */
            for (i = 0; i < SH_DYN; i++) {
                AtmosObjBuf *o = &g_objs[i];
                LONG rd = o->rd, wr = o->wr, avail = wr - rd;
                UINT32 copy;
                float dx = 0.0f, dy = 0.0f, dz = -1.0f;
                if (!o->primed) {
                    if (avail >= 2880) {
                        o->primed = 1; o->need_fadein = 1; o->wait_ticks = 0;
                    } else if (avail > 0 && wr == o->waiting_wr) {
                        if (++o->wait_ticks >= 6) { o->primed = 1; o->need_fadein = 1; o->wait_ticks = 0; }
                        else avail = 0;
                    } else {
                        o->waiting_wr = wr; o->wait_ticks = 0; avail = 0;
                    }
                }
                if (avail > 6144) { rd = wr - 3072; avail = wr - rd; o->need_fadein = 1; }
                if (avail > 0) { dyn_live[i] = 1; dyn_idle[i] = 0; }
                else if (dyn_live[i]) { dyn_idle[i]++; }
                if (!dyn_live[i]) continue;
                copy = (avail > 0) ? ((UINT32)avail < frames ? (UINT32)avail : frames) : 0;
                for (f = 0; f < copy; f++) obj_tmp[f] = o->ring[(rd + (LONG)f) & ATMOS_RING_MASK];
                if (copy > 0 && o->need_fadein) {
                    UINT32 fi = copy < 96 ? copy : 96;
                    for (f = 0; f < fi; f++) obj_tmp[f] *= (float)(f + 1) / (float)fi;
                    o->need_fadein = 0;
                }
                if (copy > 0) o->last_s = obj_tmp[copy - 1];
                if (copy < frames) {
                    float lv = o->last_s;
                    for (f = copy; f < frames; f++) { lv *= 0.94f; obj_tmp[f] = lv; }
                    o->last_s = lv; o->need_fadein = 1;
                }
                if (copy > 0) {
                    InterlockedExchange(&o->rd, rd + (LONG)copy);
                    o->rendered_generation = o->generation;
                    InterlockedExchange(&o->rendered_ms, (LONG)GetTickCount());
                }
                if (o->pos_valid) {
                    float tx = o->sx, ty = o->sy, tz = o->sz;
                    float h = hypotf(tx, tz), r = hypotf(h, ty);
                    float az = h > 0.001f ? atan2f(tx, -tz) : o->azimuth;
                    float el = atan2f(ty, h);
                    if (el > 0.0f) {
                        el = el * smix.elevation_lift;
                        if (el > 1.54f) el = 1.54f;
                    }
                    if (!o->cur_init) {
                        o->azimuth = az; o->elevation = el; o->radius = r; o->cur_init = 1;
                    } else {
                        float dt = (float)frames / 48000.0f;
                        float tau = (smix.turn_smooth_ms > 5.0f ? smix.turn_smooth_ms : 22.0f) * 0.001f;
                        float alpha = 1.0f - expf(-dt / tau);
                        float delta = remainderf(az - o->azimuth, 6.283185307f);
                        o->azimuth += delta * alpha;
                        o->elevation += (el - o->elevation) * alpha;
                        o->radius += (r - o->radius) * alpha;
                    }
                    {
                        float plane = o->radius * cosf(o->elevation);
                        dx = plane * sinf(o->azimuth);
                        dy = o->radius * sinf(o->elevation);
                        dz = -plane * cosf(o->azimuth);
                    }
                }
                steam_hrtf_voice_process(&sh, &dyn_v[i], obj_tmp, out_lr, frames, dx, dy, dz, 1.0f, 0.42f, 1);
                if (dyn_idle[i] > 35) {
                    dyn_live[i] = 0; dyn_idle[i] = 0; o->primed = 0; o->cur_init = 0;
                    steam_hrtf_voice_reset(&sh, &dyn_v[i]);
                }
            }

            /* Diffuse-field +2.6 dB presence shelf (>3 kHz, 0 dB on bass) + smooth stereo peak-envelope limiter */
            for (f = 0; f < frames; f++) {
                float l = out_lr[f * 2 + 0];
                float r = out_lr[f * 2 + 1];
                /* Calibrated MIT KEMAR pinna air-shelf (+1.8 dB above ~4.5 kHz, crisp without harshness) */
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
                    l *= g;
                    r *= g;
                }
                if (l > 0.98f) l = 0.98f; else if (l < -0.98f) l = -0.98f;
                if (r > 0.98f) r = 0.98f; else if (r < -0.98f) r = -0.98f;
                out_lr[f * 2 + 0] = l;
                out_lr[f * 2 + 1] = r;
            }
            IAudioRenderClient_ReleaseBuffer(rc, frames, 0);
        }
        IAudioClient_Stop(ac);
    }

done:
    g_active = 0;
    if (dyn_v) {
        for (i = 0; i < SH_DYN; i++) steam_hrtf_voice_destroy(&sh, &dyn_v[i]);
        free(dyn_v);
    }
    for (i = 0; i < 8; i++) if (i != 3) steam_hrtf_voice_destroy(&sh, &bed_v[i]);
    for (i = 0; i < 4; i++) steam_hrtf_voice_destroy(&sh, &top_v[i]);
    steam_hrtf_shutdown(&sh);
    if (rc) IAudioRenderClient_Release(rc);
    if (ev) CloseHandle(ev);
    if (ac) IAudioClient_Release(ac);
}

static DWORD WINAPI atmos_thread(LPVOID unused)
{
    HRESULT hr;
    IMMDeviceEnumerator *enm = NULL;
    IMMDevice *dev = NULL;
    ISpatialAudioClient *sac = NULL;
    ISpatialAudioObjectRenderStream *stream = NULL;
    ISpatialAudioObject *bed_obj[ATMOS_BED_CH];
    ISpatialAudioObject *dyn_obj[ATMOS_MAX_DYN];
    int dyn_idle[ATMOS_MAX_DYN];
    unsigned peak_extra = 0, extra_frames = 0;
    unsigned center_fallback = 0;
    float center_peak = 0;
    HANDLE ev = NULL;
    UINT32 max_dyn = 0;
    AudioObjectType static_mask = AudioObjectType_None;
    AudioObjectType want_mask = AudioObjectType_None;
    WAVEFORMATEX wfx;
    SpatialAudioObjectRenderStreamActivationParams params;
    PROPVARIANT pv;
    int c, i;

    (void)unused;
    memset(bed_obj, 0, sizeof bed_obj);
    memset(dyn_obj, 0, sizeof dyn_obj);
    memset(dyn_idle, 0, sizeof dyn_idle);

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
        alog("[SpatialAtmos] CoInitializeEx failed: 0x%08lx", (unsigned long)hr);
        SetEvent(g_init_ev);
        return 0;
    }

    hr = CoCreateInstance(&kCLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL,
                          &kIID_IMMDeviceEnumerator, (void **)&enm);
    if (FAILED(hr) || !enm) {
        alog("[SpatialAtmos] IMMDeviceEnumerator failed: 0x%08lx", (unsigned long)hr);
        goto fail;
    }

    hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(enm, eRender, eConsole, &dev);
    if (FAILED(hr) || !dev) {
        alog("[SpatialAtmos] GetDefaultAudioEndpoint failed: 0x%08lx", (unsigned long)hr);
        goto fail;
    }

    if (g_output_mode == ATMOS_MODE_STEAM_HRTF) {
        run_steam_hrtf_h2(dev);
        goto fail;
    }

    hr = IMMDevice_Activate(dev, &kIID_ISpatialAudioClient, CLSCTX_INPROC_SERVER, NULL, (void **)&sac);
    if (FAILED(hr) || !sac) {
        alog("[SpatialAtmos] Activate(ISpatialAudioClient) failed: 0x%08lx", (unsigned long)hr);
        goto fail;
    }

    hr = ISpatialAudioClient_GetMaxDynamicObjectCount(sac, &max_dyn);
    if (FAILED(hr) || max_dyn == 0) {
        alog("[SpatialAtmos] Spatial Sound / Dolby Atmos not active on default device (maxDyn=%u, hr=0x%08lx); falling back to normal Miles output",
             (unsigned)max_dyn, (unsigned long)hr);
        goto fail;
    }
    if (max_dyn > ATMOS_MAX_DYN) max_dyn = ATMOS_MAX_DYN;

    ISpatialAudioClient_GetNativeStaticObjectTypeMask(sac, &static_mask);
    {
        int detected_hp = (max_dyn >= 64) || (((unsigned)static_mask & 0x3C000u) != 0);
        g_is_headphones = (g_output_mode == ATMOS_MODE_HEADPHONES) ||
                          (g_output_mode == ATMOS_MODE_AUTO && detected_hp);
    }
    for (c = 0; c < ATMOS_BED_CH; c++) {
        if (static_mask & BED_TYPES[c]) want_mask |= BED_TYPES[c];
    }
    if (want_mask == AudioObjectType_None) {
        want_mask = AudioObjectType_FrontLeft | AudioObjectType_FrontRight;
    }

    memset(&wfx, 0, sizeof wfx);
    wfx.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = (DWORD)(g_sr > 8000 ? g_sr : 48000);
    wfx.wBitsPerSample = 32;
    wfx.nBlockAlign = 4;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * 4;

    hr = ISpatialAudioClient_IsAudioObjectFormatSupported(sac, &wfx);
    if (FAILED(hr)) {
        alog("[SpatialAtmos] 32-bit float %lu Hz mono not supported (hr=0x%08lx); falling back",
             (unsigned long)wfx.nSamplesPerSec, (unsigned long)hr);
        goto fail;
    }

    ev = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!ev) goto fail;

    memset(&params, 0, sizeof params);
    params.ObjectFormat = &wfx;
    params.StaticObjectTypeMask = want_mask;
    params.MinDynamicObjectCount = 0;
    params.MaxDynamicObjectCount = max_dyn;
    params.Category = AudioCategory_GameEffects;
    params.EventHandle = ev;
    params.NotifyObject = NULL;

    PropVariantInit(&pv);
    pv.vt = VT_BLOB;
    pv.blob.cbSize = sizeof params;
    pv.blob.pBlobData = (BYTE *)&params;

    hr = ISpatialAudioClient_ActivateSpatialAudioStream(sac, &pv, &kIID_ISpatialAudioObjectRenderStream, (void **)&stream);
    if (FAILED(hr) || !stream) {
        alog("[SpatialAtmos] ActivateSpatialAudioStream failed: 0x%08lx", (unsigned long)hr);
        goto fail;
    }

    hr = ISpatialAudioObjectRenderStream_Start(stream);
    if (FAILED(hr)) {
        alog("[SpatialAtmos] Stream Start failed: 0x%08lx", (unsigned long)hr);
        goto fail;
    }

    g_max_dyn = (int)max_dyn;
    g_active = 1;
    alog("[ok] [SpatialAtmos] Active! mode=%s (cfg=%d) staticMask=0x%x, maxDynObjects=%u, rate=%lu Hz",
         g_is_headphones ? "Headphones (Dolby Atmos for Headphones)" : "HomeTheater",
         g_output_mode, (unsigned)want_mask, (unsigned)max_dyn, (unsigned long)wfx.nSamplesPerSec);
    SetEvent(g_init_ev);

    /* Activate static bed objects inside first update loop */
    while (!g_stop) {
        DWORD w = WaitForSingleObject(ev, 50);
        UINT32 avail_dyn = 0, frames = 0;
        if (w != WAIT_OBJECT_0) continue;

        hr = ISpatialAudioObjectRenderStream_BeginUpdatingAudioObjects(stream, &avail_dyn, &frames);
        if (FAILED(hr)) {
            for (i = 0; i < (int)max_dyn; i++) InterlockedExchange(&g_objs[i].rendered_ms, 0);
            continue;
        }

        H2SpeakerMix smix = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, g_is_headphones ? 22.0f : 28.0f };
        if (g_mix_get) g_mix_get(&smix);

        /* 1. Static 7.1.4 bed (sums up to 4 Miles DS buffers cleanly into 8 ear-level + 4 HPF overhead channels) */
        {
            LONG rd[ATMOS_MAX_BEDS];
            UINT32 copy[ATMOS_MAX_BEDS];
            float fill_start[ATMOS_MAX_BEDS];
            UINT32 maxc = 0;
            int bi;
            for (bi = 0; bi < ATMOS_MAX_BEDS; bi++) {
                LONG wr = g_beds[bi].wr;
                LONG avail;
                rd[bi] = g_beds[bi].rd;
                avail = wr - rd[bi];
                int starting = !g_beds[bi].primed;
                if (starting) {
                    if (avail >= 2880) g_beds[bi].primed = 1;
                    else avail = 0;
                }
                /* DirectSound can unlock the entire 256 ms buffer twice at startup.
                   Keep ring capacity separate from the desired playback latency. */
                if (avail > (starting ? 5120 : 6656)) {
                    rd[bi] = wr - 3072;
                    avail = 3072;
                    g_beds[bi].over++;
                }
                if (g_beds[bi].primed && avail < (LONG)frames) g_beds[bi].under++;
                /* Rebuild the startup cushion after a level unload drains the bed. */
                if (avail == 0) g_beds[bi].primed = 0;
                copy[bi] = (avail > 0) ? ((UINT32)avail < frames ? (UINT32)avail : frames) : 0;
                AtmosBedBuf *bed = &g_beds[bi];
                fill_start[bi] = bed->fill;
                float eff_center_fill = g_is_headphones ? 0.0f : g_center_fill;
                if (eff_center_fill > 0 && copy[bi]) {
                    /* Extract shared front content only on center-silent streams. */
                    float mid = 0, side = 0, fc = 0;
                    for (UINT32 f = 0; f < copy[bi]; f++) {
                        const float *p = &bed->ring[((rd[bi] + (LONG)f) & BED_MASK) * 8];
                        mid += (p[0]+p[1]) * (p[0]+p[1]);
                        side += (p[0]-p[1]) * (p[0]-p[1]);
                        fc += p[2]*p[2];
                    }
                    float target = fc < 1e-8f ? eff_center_fill * fmaxf(0, (mid-side)/(mid+side+1e-9f)) : 0;
                    bed->fill += (target - bed->fill) * (target > bed->fill ? 0.12f : 0.35f);
                } else bed->fill = 0;
                bed->played += copy[bi];
                if (copy[bi] > maxc) maxc = copy[bi];
            }

            /* Excess mono voices share the existing speaker channels. Give every
               fallback voice the same 60ms (2880-sample) priming (> Miles 42.7ms
               2048-sample burst interval, phase-aligned with bed[0]!), 96-sample
               fade-in, smooth per-speaker pan gain ramping, and exponential fade-out! */
            static float extra[ATMOS_BED_CH][ATMOS_RING_FRAMES];
            static float vbuf[ATMOS_RING_FRAMES];

            UINT32 extra_len = 0, voices = 0;
            for (int j = (int)max_dyn; j < ATMOS_MAX_VOICES; j++) {
                AtmosObjBuf *o = &g_objs[j];
                if (InterlockedExchange(&o->pending_reset, 0)) {
                    o->cur_init = 0;
                    o->pan_init = 0;
                    o->primed = 0;
                    o->waiting_wr = o->wr;
                    o->wait_ticks = 0;
                    o->need_fadein = 1;
                    o->had_partial = 0;
                }
                LONG rd = o->rd, wr = o->wr;
                LONG initial_rd = rd;
                LONG avail = wr - rd;
                if (!o->primed) {
                    if (avail >= 2880) {
                        o->primed = 1;
                        o->need_fadein = 1;
                        o->wait_ticks = 0;
                    } else if (avail > 0 && wr == o->waiting_wr) {
                        if (++o->wait_ticks >= 6) {
                            o->primed = 1;
                            o->need_fadein = 1;
                            o->wait_ticks = 0;
                        } else {
                            avail = 0;
                        }
                    } else {
                        o->waiting_wr = wr;
                        o->wait_ticks = 0;
                        avail = 0;
                    }
                }
                if (avail > 6144) {
                    rd = wr - 3072;
                    avail = wr - rd;
                    o->need_fadein = 1;
                }
                UINT32 count = (avail > 0) ? ((UINT32)avail < frames ? (UINT32)avail : frames) : 0;
                if (count == 0 && fabsf(o->last_s) < 1e-5f) {
                    o->last_s = 0.0f;
                    o->primed = 0;
                    o->pan_init = 0;
                    o->need_fadein = 1;
                    continue;
                }
                UINT32 f;
                for (f = 0; f < count; f++) {
                    vbuf[f] = o->ring[(rd + (LONG)f) & ATMOS_RING_MASK];
                }
                if (count > 0 && o->need_fadein) {
                    UINT32 fi = count < 96 ? count : 96;
                    for (f = 0; f < fi; f++) vbuf[f] *= (float)(f + 1) / (float)fi;
                    o->need_fadein = 0;
                }
                if (count > 0) o->last_s = vbuf[count - 1];
                if (count < frames) {
                    float lv = o->last_s;
                    for (f = count; f < frames; f++) {
                        lv *= 0.94f;
                        vbuf[f] = lv;
                    }
                    o->last_s = lv;
                    o->need_fadein = 1;
                    if (count == 0 && fabsf(lv) < 1e-5f) {
                        o->last_s = 0.0f;
                        o->primed = 0;
                        o->pan_init = 0;
                    }
                }
                float x = o->sx, y = o->sy, z = o->sz;
                /* Speaker directions in BED_TYPES order, excluding LFE. */
                float gains[ATMOS_BED_CH] = {
                    -0.5f*x-0.866f*z, 0.5f*x-0.866f*z, 0, 0,
                    0.707f*(-x+z), 0.707f*(x+z), -x, x,
                    0.5f*(-x-z)+0.707f*y, 0.5f*(x-z)+0.707f*y,
                    0.5f*(-x+z)+0.707f*y, 0.5f*(x+z)+0.707f*y
                };
                if (j >= ATMOS_POSITIONAL_VOICES) {
                    memset(gains, 0, sizeof gains);
                    gains[2] = 1.0f;
                }
                float power = 0;
                float pan_exp = 2.0f + smix.directionality; /* 2.5..3.5: higher = sharper speaker directionality */
                for (c=0; c<ATMOS_BED_CH; c++) {
                    float a = fmaxf(gains[c], 0);
                    if (c >= 8) a *= fminf(1, fmaxf(0, y * 2.0f * smix.elevation_lift));
                    if (!(want_mask & BED_TYPES[c]) && c != 2) a = 0;
                    gains[c] = powf(a, pan_exp);
                    power += gains[c]*gains[c];
                }
                float scale = 1.0f / sqrtf(power + 1e-10f);
                float inv_frames = 1.0f / (float)(frames > 0 ? frames : 1);
                for (c=0; c<ATMOS_BED_CH; c++) {
                    if (frames > extra_len) memset(extra[c]+extra_len, 0, (frames-extra_len)*sizeof(float));
                    float tgt_g = gains[c] * scale;
                    float cur_g = o->pan_init ? o->pan_g[c] : tgt_g;
                    if (cur_g < 1e-5f && tgt_g < 1e-5f) {
                        o->pan_g[c] = 0.0f;
                        continue;
                    }
                    float dg = (tgt_g - cur_g) * inv_frames;
                    float g = cur_g;
                    for (f = 0; f < frames; f++) {
                        g += dg;
                        extra[c][f] += g * vbuf[f];
                    }
                    o->pan_g[c] = tgt_g;
                }
                o->pan_init = 1;
                if (frames > extra_len) extra_len = frames;
                if (count > 0) InterlockedCompareExchange(&o->rd, rd+(LONG)count, initial_rd);
                voices++;
                extra_frames += count;
            }
            if (voices > peak_extra) peak_extra = voices;
            if (extra_len > maxc) maxc = extra_len;
            /* Request center first so that a failed output can use the front
               pair in this same render block. Keep extra effects out of FC. */
            static float top_refl[4][2048];
            static float bed_ear[ATMOS_BED_IN_CH][2048];
            static float bed_top[4][2048];
            float *bed_dst[ATMOS_BED_CH] = {0};
            int has_top_refl = atmos_pull_ray_refl(top_refl, frames);
            int center_ready = 0;
            UINT32 safe_frames = frames <= 2048 ? frames : 2048;
            UINT32 safe_maxc = maxc <= safe_frames ? maxc : safe_frames;
            for (int pass = 0; pass < ATMOS_BED_CH; pass++) {
                c = pass == 0 ? 2 : (pass < 3 ? pass-1 : pass);
                BYTE *buf = NULL;
                UINT32 blen = 0;
                if (!(want_mask & BED_TYPES[c])) continue;
                if (!bed_obj[c]) {
                    if (FAILED(ISpatialAudioObjectRenderStream_ActivateSpatialAudioObject(stream, BED_TYPES[c], &bed_obj[c])))
                        continue;
                }
                if (FAILED(ISpatialAudioObject_GetBuffer(bed_obj[c], &buf, &blen)) ||
                    !buf || blen < frames*sizeof(float)) {
                    ISpatialAudioObject_Release(bed_obj[c]);
                    bed_obj[c] = NULL;
                    continue;
                }
                if (c == 2) center_ready = 1;
                bed_dst[c] = (float *)buf;
            }

            /* Sum all 8 ear-level channels first, then apply a smooth linked peak-envelope limiter
               + C1-continuous soft_clip so bed[0]+bed[2]+extra NEVER pops or triggers Dolby MAT pumping! */
            for (c = 0; c < ATMOS_BED_IN_CH; c++) {
                if (!bed_dst[c]) continue;
                for (UINT32 f = 0; f < safe_maxc; f++) {
                    float v = 0.0f;
                    for (bi = 0; bi < ATMOS_MAX_BEDS; bi++) {
                        if (f < copy[bi]) {
                            AtmosBedBuf *b = &g_beds[bi];
                            float sample = b->ring[((rd[bi] + (LONG)f) & BED_MASK) * ATMOS_BED_IN_CH + c];
                            v += sample;
                            if (!center_ready && c < 2)
                                v += 0.70710678f * b->ring[((rd[bi]+(LONG)f)&BED_MASK)*8+2];
                            if (c == 2 && (b->fill || fill_start[bi])) {
                                const float *p = &b->ring[((rd[bi] + (LONG)f) & BED_MASK) * 8];
                                float gain = fill_start[bi] + (b->fill - fill_start[bi]) * (f+1) / copy[bi];
                                v += (p[0]+p[1]) * 0.5f * gain;
                            }
                            float level = fabsf(sample);
                            if (level > b->peak) b->peak = level;
                            if (c == 2 && level > b->center) b->center = level;
                        }
                    }
                    v *= 0.85f * smix.bed_gain;
                    if (f < extra_len) {
                        v += extra[c][f] * smix.dyn_gain;
                        if (!center_ready && c < 2) v += 0.70710678f * extra[2][f] * smix.dyn_gain;
                    }
                    bed_ear[c][f] = v;
                }
            }
            for (UINT32 f = 0; f < safe_maxc; f++) {
                float pk = 0.0f;
                for (c = 0; c < ATMOS_BED_IN_CH; c++) {
                    if (!bed_dst[c]) continue;
                    float av = fabsf(bed_ear[c][f]);
                    if (av > pk) pk = av;
                }
                if (pk > g_bed_lim_env) g_bed_lim_env += (pk - g_bed_lim_env) * 0.06f;
                else                    g_bed_lim_env += (pk - g_bed_lim_env) * 0.0003f;
                float lg = (g_bed_lim_env > 0.86f) ? (0.86f / g_bed_lim_env) : 1.0f;
                for (c = 0; c < ATMOS_BED_IN_CH; c++) {
                    if (bed_dst[c]) bed_dst[c][f] = soft_clip(bed_ear[c][f] * lg, 0.88f, 0.98f);
                }
            }

            /* Sum 4 overhead channels (HPF bed + extra height overflow + raytraced ceiling reflections & reverb),
               then apply a linked 4-ch peak limiter + single C1-continuous soft_clip! */
            for (int t = 0; t < 4; t++) {
                c = ATMOS_BED_IN_CH + t;
                if (!bed_dst[c]) continue;
                float x1 = g_top_hpf_x1[t], y1 = g_top_hpf_y1[t];
                float eff_height = g_is_headphones ? 0.0f : g_height_gain;
                for (UINT32 f = 0; f < safe_maxc; f++) {
                    float s = 0.0f;
                    for (bi = 0; bi < ATMOS_MAX_BEDS; bi++) {
                        if (f < copy[bi]) {
                            unsigned idx = ((unsigned)((rd[bi] + (LONG)f) & BED_MASK)) * ATMOS_BED_IN_CH;
                            if (t == 0)      s += g_beds[bi].ring[idx + 0] * 0.35f + g_beds[bi].ring[idx + 6] * 0.65f;
                            else if (t == 1) s += g_beds[bi].ring[idx + 1] * 0.35f + g_beds[bi].ring[idx + 7] * 0.65f;
                            else if (t == 2) s += g_beds[bi].ring[idx + 4] * 0.35f + g_beds[bi].ring[idx + 6] * 0.65f;
                            else             s += g_beds[bi].ring[idx + 5] * 0.35f + g_beds[bi].ring[idx + 7] * 0.65f;
                        }
                    }
                    float hp = 0.94f * (y1 + s - x1); /* ~480 Hz HPF */
                    x1 = s; y1 = hp;
                    float tv = hp * eff_height * 0.22f * smix.height_gain;
                    if (f < extra_len) tv += extra[c][f] * smix.height_gain;
                    if (has_top_refl)  tv += top_refl[t][f] * smix.height_gain;
                    bed_top[t][f] = tv;
                }
                if (has_top_refl && safe_maxc < safe_frames) {
                    for (UINT32 f = safe_maxc; f < safe_frames; f++)
                        bed_top[t][f] = top_refl[t][f] * smix.height_gain;
                }
                g_top_hpf_x1[t] = x1;
                g_top_hpf_y1[t] = y1;
            }
            {
                UINT32 top_end = has_top_refl ? safe_frames : safe_maxc;
                for (UINT32 f = 0; f < top_end; f++) {
                    float pk = 0.0f;
                    for (int t = 0; t < 4; t++) {
                        if (!bed_dst[ATMOS_BED_IN_CH + t]) continue;
                        float av = fabsf(bed_top[t][f]);
                        if (av > pk) pk = av;
                    }
                    if (pk > g_top_lim_env) g_top_lim_env += (pk - g_top_lim_env) * 0.05f;
                    else                    g_top_lim_env += (pk - g_top_lim_env) * 0.0002f;
                    float lg = (g_top_lim_env > 0.78f) ? (0.78f / g_top_lim_env) : 1.0f;
                    for (int t = 0; t < 4; t++) {
                        if (bed_dst[ATMOS_BED_IN_CH + t])
                            bed_dst[ATMOS_BED_IN_CH + t][f] = soft_clip(bed_top[t][f] * lg, 0.80f, 0.94f);
                    }
                }
            }

            /* Smooth fade-in/fade-out edge protection on all 12 static bed channels */
            for (c = 0; c < ATMOS_BED_CH; c++) {
                float *dst = bed_dst[c];
                UINT32 f;
                if (!dst) continue;
                if (safe_maxc > 0 && g_bed_fadein[c]) {
                    UINT32 fi = safe_maxc < 64 ? safe_maxc : 64;
                    for (f = 0; f < fi; f++) dst[f] *= (float)(f + 1) / (float)fi;
                    g_bed_fadein[c] = 0;
                }
                if (c == 2) {
                    for (f = 0; f < safe_maxc; f++) center_peak = fmaxf(center_peak, fabsf(dst[f]));
                }
                if (safe_maxc > 0) g_bed_last[c] = dst[safe_maxc - 1];
                if (safe_maxc < frames && !(c >= ATMOS_BED_IN_CH && has_top_refl)) {
                    float lv = g_bed_last[c];
                    for (f = safe_maxc; f < frames; f++) {
                        lv *= 0.94f;
                        dst[f] = lv;
                    }
                    g_bed_last[c] = lv;
                    g_bed_fadein[c] = 1;
                }
            }
            if (!center_ready) center_fallback++;
            for (bi = 0; bi < ATMOS_MAX_BEDS; bi++) {
                if (copy[bi] > 0) InterlockedExchange(&g_beds[bi].rd, rd[bi] + (LONG)copy[bi]);
            }
        }

        LONG generation[ATMOS_MAX_DYN];
        BYTE rendered[ATMOS_MAX_DYN] = {0};
        /* 2. Dynamic 3D Atmos objects (with vertical height!) */
        for (i = 0; i < (int)max_dyn; i++) {
            AtmosObjBuf *o = &g_objs[i];
            if (InterlockedExchange(&o->pending_reset, 0)) {
                o->cur_init = 0;
                o->pan_init = 0;
                o->primed = 0;
                o->waiting_wr = o->wr;
                o->wait_ticks = 0;
                o->need_fadein = 1;
                o->had_partial = 0;
            }
            generation[i] = o->generation;
            int positioned = 0;
            LONG rd = o->rd;
            LONG wr = o->wr;
            LONG avail = wr - rd;
            if (!o->primed) {
                /* 60ms (2880 samples) priming sits cleanly above Miles's 2048-sample (42.7ms)
                   DirectSound burst period AND phase-aligns 3D objects with bed[0] (~70ms)!
                   Only early-prime short one-shot clips after 6 idle ticks (60ms > 42.7ms). */
                if (avail >= 2880) {
                    o->primed = 1;
                    o->need_fadein = 1;
                    o->wait_ticks = 0;
                } else if (avail > 0 && wr == o->waiting_wr) {
                    if (++o->wait_ticks >= 6) {
                        o->primed = 1;
                        o->need_fadein = 1;
                        o->wait_ticks = 0;
                    } else {
                        avail = 0;
                    }
                } else {
                    o->waiting_wr = wr;
                    o->wait_ticks = 0;
                    avail = 0;
                }
            }
            if (avail > 6144) {
                rd = wr - 3072;
                avail = wr - rd;
                o->need_fadein = 1;
            }
            if (dyn_obj[i] && o->primed) {
                if (o->had_partial) {
                    if (avail > 0) { g_stat_obj_mid_under++; o->had_partial = 0; }
                    else if (dyn_idle[i] >= 2) { g_stat_obj_tail++; o->had_partial = 0; }
                }
                if (avail > 0 && avail < (LONG)frames) o->had_partial = 1;
            }

            if (avail > 0) {
                dyn_idle[i] = 0;
                if (!dyn_obj[i] && avail_dyn > 0) {
                    if (SUCCEEDED(ISpatialAudioObjectRenderStream_ActivateSpatialAudioObject(stream, AudioObjectType_Dynamic, &dyn_obj[i]))) {
                        avail_dyn--;
                    }
                }
            } else if (dyn_obj[i]) {
                dyn_idle[i]++;
            }

            if (dyn_obj[i]) {
                BYTE *buf = NULL;
                UINT32 blen = 0;
                UINT32 copy = (avail > 0) ? ((UINT32)avail < frames ? (UINT32)avail : frames) : 0;

                if (o->pos_valid) {
                    float tx = o->sx, ty = o->sy, tz = o->sz;
                    float h = hypotf(tx, tz);
                    float r = hypotf(h, ty);
                    float az = h > 0.001f ? atan2f(tx, -tz) : o->azimuth;
                    float el = atan2f(ty, h);
                    if (el > 0.0f) {
                        el = el * smix.elevation_lift;
                        if (el > 1.54f) el = 1.54f;
                    }
                    if (!o->cur_init) {
                        o->azimuth = az; o->elevation = el; o->radius = r;
                        o->cur_sx = tx; o->cur_sy = ty; o->cur_sz = tz;
                        o->cur_init = 1;
                    } else {
                        /* Live TurnSmoothingMs spherical smoothing in lockstep with the 7.1 bed! */
                        float dt = (float)frames / (float)g_sr;
                        float tau = (smix.turn_smooth_ms > 5.0f ? smix.turn_smooth_ms : 28.0f) * 0.001f;
                        float alpha = 1.0f - expf(-dt / tau);
                        float delta = remainderf(az - o->azimuth, 6.283185307f);
                        o->azimuth += delta * alpha;
                        o->elevation += (el - o->elevation) * alpha;
                        o->radius += (r - o->radius) * alpha;
                    }
                    float eff_r = g_is_headphones ? o->radius : 1.0f;
                    float plane = eff_r * cosf(o->elevation);
                    o->cur_sx = plane * sinf(o->azimuth);
                    o->cur_sy = eff_r * sinf(o->elevation);
                    o->cur_sz = -plane * cosf(o->azimuth);
                    positioned = SUCCEEDED(ISpatialAudioObject_SetPosition(dyn_obj[i], o->cur_sx, o->cur_sy, o->cur_sz))
                                 && (g_is_headphones || o->cur_sy > 0.12f);
                } else {
                    ISpatialAudioObject_SetPosition(dyn_obj[i], 0.0f, 0.0f, -2.5f);
                }
                /* Microsoft ISpatialAudioObject::SetVolume only accepts [0.0, 1.0]!
                   Always pass 1.0f to SetVolume and apply smix.dyn_gain in DSP PCM with soft-clipping. */
                if (FAILED(ISpatialAudioObject_SetVolume(dyn_obj[i], 1.0f))) positioned = 0;

                if (SUCCEEDED(ISpatialAudioObject_GetBuffer(dyn_obj[i], &buf, &blen)) && buf && blen >= frames * sizeof(float)) {
                    float *dst = (float *)buf;
                    float dvol = smix.dyn_gain;
                    if (dvol < 0.25f) dvol = 0.25f; else if (dvol > 1.99f) dvol = 1.99f;
                    UINT32 f;
                    for (f = 0; f < copy; f++) {
                        float s = o->ring[(rd + (LONG)f) & ATMOS_RING_MASK] * dvol;
                        dst[f] = soft_clip(s, 0.85f, 0.96f);
                    }
                    if (copy > 0 && o->need_fadein) {
                        UINT32 fi = copy < 96 ? copy : 96;
                        for (f = 0; f < fi; f++) dst[f] *= (float)(f + 1) / (float)fi;
                        o->need_fadein = 0;
                    }
                    if (copy > 0) o->last_s = dst[copy - 1];
                    if (copy < frames) {
                        float lv = o->last_s;
                        for (f = copy; f < frames; f++) {
                            lv *= 0.94f;
                            dst[f] = lv;
                        }
                        o->last_s = lv;
                        o->need_fadein = 1;
                    }
                    if (copy > 0 && generation[i] == o->generation) {
                        InterlockedExchange(&o->rd, rd + (LONG)copy);
                        if (positioned && copy == frames) rendered[i] = 1;
                    }
                }

                if (dyn_idle[i] >= 3 && fabsf(o->last_s) < 1e-5f) {
                    o->last_s = 0.0f;
                    o->primed = 0;
                }
                if (dyn_idle[i] > 40) {
                    ISpatialAudioObject_SetEndOfStream(dyn_obj[i], 0);
                    ISpatialAudioObject_Release(dyn_obj[i]);
                    dyn_obj[i] = NULL;
                    dyn_idle[i] = 0;
                    o->cur_init = 0;
                    o->pos_valid = 0;
                    o->primed = 0;
                }
            }
        }

        if (FAILED(ISpatialAudioObjectRenderStream_EndUpdatingAudioObjects(stream))) memset(rendered, 0, sizeof rendered);
        {
            DWORD now = GetTickCount();
            for (i = 0; i < (int)max_dyn; i++) {
                g_objs[i].rendered_generation = generation[i];
                InterlockedExchange(&g_objs[i].rendered_ms, rendered[i] ? (LONG)now : 0);
            }
            if (now - g_stat_last_ms >= 5000) {
                g_stat_last_ms = now;
                for (int bi = 0; bi < ATMOS_MAX_BEDS; bi++) {
                    AtmosBedBuf *b = &g_beds[bi];
                    if (b->played || b->under || b->over)
                        alog("[SpatialAtmos] bed[%d] frames=%ld peak=%.4f center=%.4f fill=%.3f queue_ms=%.1f under=%ld over=%ld",
                             bi, b->played, b->peak, b->center, b->fill, (b->wr - b->rd) / 48.0, b->under, b->over);
                    b->played = b->under = b->over = 0;
                    b->center = b->peak = 0;
                }
                alog("[SpatialAtmos] center_output_peak=%.4f center_fallback_blocks=%u", center_peak, center_fallback);
                center_peak = 0;
                center_fallback = 0;
                if (peak_extra) alog("[SpatialAtmos] fallback_peak=%u voice_frames=%u", peak_extra, extra_frames);
                peak_extra = extra_frames = 0;
                if (g_stat_obj_mid_under || g_stat_obj_tail)
                    alog("[SpatialAtmos] obj_mid_under=%ld obj_tail=%ld", g_stat_obj_mid_under, g_stat_obj_tail);
                g_stat_obj_mid_under = 0;
                g_stat_obj_tail = 0;
            }
        }
    }

    ISpatialAudioObjectRenderStream_Stop(stream);

fail:
    g_active = 0;
    for (c = 0; c < ATMOS_BED_CH; c++) if (bed_obj[c]) ISpatialAudioObject_Release(bed_obj[c]);
    for (i = 0; i < ATMOS_MAX_DYN; i++) if (dyn_obj[i]) ISpatialAudioObject_Release(dyn_obj[i]);
    if (stream) ISpatialAudioObjectRenderStream_Release(stream);
    if (sac) ISpatialAudioClient_Release(sac);
    if (dev) IMMDevice_Release(dev);
    if (enm) IMMDeviceEnumerator_Release(enm);
    if (ev) CloseHandle(ev);
    SetEvent(g_init_ev);
    CoUninitialize();
    return 0;
}

int atmos_start(int sample_rate, atmos_log_fn log_fn)
{
    if (g_thread) return g_active;
    g_sr = sample_rate > 8000 ? sample_rate : 48000;
    g_log = log_fn;
    g_stop = 0;
    g_active = 0;
    g_max_dyn = 0;
    memset(g_beds, 0, sizeof g_beds);
    memset(g_objs, 0, sizeof g_objs);
    memset(g_top_refl_acc, 0, sizeof g_top_refl_acc);
    g_top_refl_rd = g_top_refl_wr = 0;
    if (!g_top_refl_cs_init) { InitializeCriticalSection(&g_top_refl_cs); g_top_refl_cs_init = 1; }
    g_init_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    g_thread = CreateThread(NULL, 0, atmos_thread, NULL, 0, NULL);
    if (g_thread) {
        SetThreadPriority(g_thread, THREAD_PRIORITY_TIME_CRITICAL);
        WaitForSingleObject(g_init_ev, 1500);
    }
    return g_active;
}

void atmos_stop(void)
{
    if (!g_thread) return;
    g_stop = 1;
    WaitForSingleObject(g_thread, 1000);
    CloseHandle(g_thread);
    g_thread = NULL;
    if (g_init_ev) { CloseHandle(g_init_ev); g_init_ev = NULL; }
    if (g_top_refl_cs_init) { DeleteCriticalSection(&g_top_refl_cs); g_top_refl_cs_init = 0; }
    g_active = 0;
}

int atmos_is_active(void) { return g_active; }
int atmos_max_dyn(void) { return g_max_dyn; }

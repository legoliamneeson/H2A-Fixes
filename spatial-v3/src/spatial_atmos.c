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

static const GUID kCLSID_MMDeviceEnumerator = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static const GUID kIID_IMMDeviceEnumerator  = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };
static const GUID kIID_ISpatialAudioClient  = { 0xBBF8E066, 0xAAAA, 0x49BE, { 0x9A, 0x4D, 0xFD, 0x2A, 0x85, 0x8E, 0xA2, 0x7F } };
static const GUID kIID_ISpatialAudioObjectRenderStream = { 0xBAB5F473, 0xB423, 0x477B, { 0x85, 0xF5, 0xB5, 0xA3, 0x32, 0xA0, 0x41, 0x53 } };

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
    volatile LONG generation, rendered_generation, rendered_ms;
    float last_s;
    int need_fadein;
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
static LONG g_stat_obj_under;
static DWORD g_stat_last_ms;
static float g_top_hpf_x1[4], g_top_hpf_y1[4];
static volatile float g_height_gain = 0.85f;
static AtmosObjBuf g_objs[ATMOS_MAX_VOICES];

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

void atmos_set_output_mode(int mode)
{
    if (mode != ATMOS_MODE_HOME_THEATER && mode != ATMOS_MODE_HEADPHONES)
        mode = ATMOS_MODE_AUTO;
    g_output_mode = mode;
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
    o->cur_init = 0;
    o->pos_valid = 0;
    o->primed = 0;
    o->waiting_wr = o->wr;
    o->need_fadein = 1;
    InterlockedExchange(&o->rd, o->wr);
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
                    if (avail >= 1920) g_beds[bi].primed = 1;
                    else avail = 0;
                }
                /* DirectSound can unlock the entire 256 ms buffer twice at startup.
                   Keep ring capacity separate from the desired playback latency. */
                if (avail > (starting ? 4096 : 6144)) {
                    rd[bi] = wr - 2048;
                    avail = 2048;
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
                    bed->fill += (target - bed->fill) * (target > bed->fill ? 0.12f : 1.0f);
                } else bed->fill = 0;
                bed->played += copy[bi];
                if (copy[bi] > maxc) maxc = copy[bi];
            }

            /* Excess mono voices share the existing speaker channels. No extra
               Windows objects or independent playback clock are needed. */
            static float extra[ATMOS_BED_CH][ATMOS_RING_FRAMES];

            UINT32 extra_len = 0, voices = 0;
            for (int j = (int)max_dyn; j < ATMOS_MAX_VOICES; j++) {
                AtmosObjBuf *o = &g_objs[j];
                LONG rd = o->rd, wr = o->wr;
                if (wr == rd) continue;
                LONG initial_rd = rd;
                if ((unsigned)(wr-rd) > ATMOS_RING_FRAMES/2) rd = wr - 1536;
                UINT32 count = (UINT32)(wr-rd);
                if (count > frames) count = frames;
                if (!count) continue;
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
                for (c=0; c<ATMOS_BED_CH; c++) {
                    float a = fmaxf(gains[c], 0);
                    if (c >= 8) a *= fminf(1, fmaxf(0, y*2));
                    if (!(want_mask & BED_TYPES[c]) && c != 2) a = 0;
                    gains[c] = a*a*a;
                    power += gains[c]*gains[c];
                }
                float scale = 1.0f / sqrtf(power + 1e-10f);
                for (c=0; c<ATMOS_BED_CH; c++) {
                    if (count > extra_len) memset(extra[c]+extra_len, 0, (count-extra_len)*sizeof(float));
                    if (!gains[c]) continue;
                    float gain = gains[c]*scale;
                    for (UINT32 f=0; f<count; f++)
                        extra[c][f] += gain*o->ring[(rd+f)&ATMOS_RING_MASK];
                }
                if (count > extra_len) extra_len = count;
                InterlockedCompareExchange(&o->rd, rd+(LONG)count, initial_rd);
                voices++;
                extra_frames += count;
            }
            if (voices > peak_extra) peak_extra = voices;
            if (extra_len > maxc) maxc = extra_len;
            /* Request center first so that a failed output can use the front
               pair in this same render block. Keep extra effects out of FC. */
            int center_ready = 0;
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
                {
                    float *dst = (float *)buf;
                    UINT32 f;
                    if (c < ATMOS_BED_IN_CH) {
                        for (f = 0; f < maxc; f++) {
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
                            v *= 0.85f;
                            if (f < extra_len) {
                                v += extra[c][f];
                                if (!center_ready && c < 2) v += 0.70710678f * extra[2][f];
                            }
                            if (v > 0.98f || v < -0.98f) v = tanhf(v);
                            dst[f] = v;
                        }
                    } else {
                        /* Clean zero-delay high-passed overhead ambience bed */
                        int t = c - ATMOS_BED_IN_CH;
                        float x1 = g_top_hpf_x1[t], y1 = g_top_hpf_y1[t];
                        for (f = 0; f < maxc; f++) {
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
                            float eff_height = g_is_headphones ? 0.0f : g_height_gain;
                            dst[f] = hp * eff_height * 0.22f;
                            if (f < extra_len) dst[f] = tanhf(dst[f] + extra[c][f]);
                        }
                        g_top_hpf_x1[t] = x1;
                        g_top_hpf_y1[t] = y1;
                    }
                    if (maxc > 0 && g_bed_fadein[c]) {
                        UINT32 fi = maxc < 64 ? maxc : 64;
                        for (f = 0; f < fi; f++) dst[f] *= (float)(f + 1) / (float)fi;
                        g_bed_fadein[c] = 0;
                    }
                    if (c == 2) {
                        for (f = 0; f < maxc; f++) center_peak = fmaxf(center_peak, fabsf(dst[f]));
                    }
                    if (maxc > 0) g_bed_last[c] = dst[maxc - 1];
                    if (maxc < frames) {
                        float lv = g_bed_last[c];
                        for (f = maxc; f < frames; f++) {
                            lv *= 0.94f;
                            dst[f] = lv;
                        }
                        g_bed_last[c] = lv;
                        g_bed_fadein[c] = 1;
                    }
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
            generation[i] = o->generation;
            int positioned = 0;
            LONG rd = o->rd;
            LONG wr = o->wr;
            LONG avail = wr - rd;
            if (!o->primed) {
                /* A short clip may end before reaching the normal cushion. */
                if (avail >= 960 || (avail > 0 && wr == o->waiting_wr)) {
                    o->primed = 1;
                    o->need_fadein = 1;
                } else {
                    o->waiting_wr = wr;
                    avail = 0;
                }
            }
            if (avail > (ATMOS_RING_FRAMES / 2)) {
                rd = wr - 1536;
                avail = wr - rd;
                o->need_fadein = 1;
            }
            if (dyn_obj[i] && o->primed && avail > 0 && avail < (LONG)frames) g_stat_obj_under++;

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
                    if (!o->cur_init) {
                        o->azimuth = az; o->elevation = el; o->radius = r;
                        o->cur_sx = tx; o->cur_sy = ty; o->cur_sz = tz;
                        o->cur_init = 1;
                    } else {
                        /* Spherical angular smoothing: crisp 25ms on headphones, 75ms on speakers */
                        float dt = (float)frames / (float)g_sr;
                        float tau = g_is_headphones ? 0.025f : 0.075f;
                        float alpha = 1.0f - expf(-dt / tau);
                        float delta = remainderf(az - o->azimuth, 6.283185307f);
                        float limit = (g_is_headphones ? 48.0f : 24.0f) * dt;
                        o->azimuth += fminf(limit, fmaxf(-limit, delta * alpha));
                        o->elevation += (el - o->elevation) * alpha;
                        o->radius += (r - o->radius) * alpha;
                    }
                    float plane = o->radius * cosf(o->elevation);
                    o->cur_sx = plane * sinf(o->azimuth);
                    o->cur_sy = o->radius * sinf(o->elevation);
                    o->cur_sz = -plane * cosf(o->azimuth);
                    positioned = SUCCEEDED(ISpatialAudioObject_SetPosition(dyn_obj[i], o->cur_sx, o->cur_sy, o->cur_sz))
                                 && (g_is_headphones || o->cur_sy > 0.12f);
                } else {
                    ISpatialAudioObject_SetPosition(dyn_obj[i], 0.0f, 0.0f, -2.5f);
                }
                if (FAILED(ISpatialAudioObject_SetVolume(dyn_obj[i], 1.0f))) positioned = 0;

                if (SUCCEEDED(ISpatialAudioObject_GetBuffer(dyn_obj[i], &buf, &blen)) && buf && blen >= frames * sizeof(float)) {
                    float *dst = (float *)buf;
                    UINT32 f;
                    for (f = 0; f < copy; f++) {
                        dst[f] = o->ring[(rd + (LONG)f) & ATMOS_RING_MASK];
                    }
                    if (copy > 0 && o->need_fadein) {
                        UINT32 fi = copy < 128 ? copy / 4 : 32;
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
                if (g_stat_obj_under) alog("[SpatialAtmos] obj_under=%ld", g_stat_obj_under);
                g_stat_obj_under = 0;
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
    g_active = 0;
}

int atmos_is_active(void) { return g_active; }
int atmos_max_dyn(void) { return g_max_dyn; }

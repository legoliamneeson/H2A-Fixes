#pragma once
/*
 * wasapi_steam_hrtf.h — Process-wide WASAPI 7.1 Virtual Surround -> Valve Steam Audio 4.8.1
 * MIT KEMAR Binaural HRTF interceptor for MCC (Halo CE, Halo 3, ODST, Reach, Halo 4).
 *
 * Activates ONLY when MCCSpatialAudio.ini has OutputMode=SteamHRTF.
 * Leaves Dolby Atmos Home Theater & Headphones 100% untouched (zero COM hooks installed).
 *
 * How it works:
 * - Spoofs IAudioClient::GetMixFormat / IsFormatSupported to expose a 7.1 (8ch float)
 *   endpoint to XAudio2 (Halo 3/ODST/Reach/4) and FMOD (Halo CE) even on stereo headphones.
 * - Initializes the real WASAPI IAudioClient in 2ch stereo float.
 * - In IAudioRenderClient::GetBuffer / ReleaseBuffer, hands the game an 8ch scratch buffer
 *   and renders all 7 directional channels (FL, FR, FC, BL, BR, SL, SR) through Valve Steam
 *   Audio's measured MIT KEMAR Binaural HRTF (plus LFE + smooth peak-envelope limiter)
 *   straight into the real 2ch WASAPI buffer.
 * - Passes 2ch streams (such as our own elevated 3D object SteamHRTF streams and Halo 2's
 *   dedicated SteamHRTF stream) straight through untouched!
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <ksmedia.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include "steam_hrtf.h"
#include "MinHook.h"

namespace wasapi_sh {

typedef void (*LogFn)(const char *fmt, ...);
static LogFn g_log = nullptr;
static wchar_t g_dll_dir[MAX_PATH]{};
static char g_sofa_path[MAX_PATH]{};
static std::atomic<bool> g_installed{false};
static std::atomic<bool> g_ac_hooked{false};
static std::atomic<bool> g_rc_hooked{false};

static constexpr int MAX_CLIENTS = 16;

struct VirtClient {
    IAudioClient       *ac = nullptr;
    IAudioRenderClient *rc = nullptr;
    int                 in_ch = 0;
    int                 in_bits = 32;
    int                 is_float = 1;
    int                 sr = 48000;
    BYTE               *real_buf = nullptr;
    float              *scratch = nullptr;
    size_t              scratch_bytes = 0;
    SteamHrtfEngine     sh{};
    SteamHrtfVoice      spk[8]{};
    SteamHrtfVoice      top_spk[4]{};
    int                 sh_ok = 0;
    float               lim_env = 0.0f;
    float               hf_lp_l = 0.0f, hf_lp_r = 0.0f;
    ULONGLONG           last_used = 0;
};

static VirtClient g_clients[MAX_CLIENTS]{};
static CRITICAL_SECTION g_cs;
static bool g_cs_init = false;

/* Synchronous inline per-source binaural L/R accumulator + 4ch overhead reflection accumulator.
 * Source voice DSPs (XAPO / FMOD DSP / Wwise Effect) add their inline MIT KEMAR binaural output
 * right at g_inline_rd (0 ms latency!), and hk_rc_relbuf consumes & zeroes it on the exact same
 * audio quantum! */
static constexpr unsigned INLINE_CAP  = 8192;
static constexpr unsigned INLINE_MASK = INLINE_CAP - 1;
static float g_inline_lr[INLINE_CAP * 2]{};
static float g_inline_top[INLINE_CAP * 4]{};
static LONG  g_inline_rd = 0;
static LONG  g_inline_wr = 0;
static LONG  g_inline_top_wr = 0;
static CRITICAL_SECTION g_inline_cs;
static bool  g_inline_cs_init = false;
static std::atomic<int> g_active_clients{0};

inline int is_active() {
    return 0; /* Inline cross-thread mixing disabled; 7.1 bed + dedicated 3D object HRTF streams used instead */
}

inline void mix_lr(const float *interleaved_lr, int frames) {
    if (!interleaved_lr || frames <= 0 || !g_inline_cs_init || g_active_clients.load(std::memory_order_relaxed) <= 0) return;
    if (frames > 2048) frames = 2048;
    EnterCriticalSection(&g_inline_cs);
    LONG base = g_inline_rd;
    for (int i = 0; i < frames; ++i) {
        unsigned idx = unsigned((base + i) & INLINE_MASK) * 2;
        g_inline_lr[idx + 0] += interleaved_lr[i * 2 + 0];
        g_inline_lr[idx + 1] += interleaved_lr[i * 2 + 1];
    }
    if (base + frames > g_inline_wr) g_inline_wr = base + frames;
    LeaveCriticalSection(&g_inline_cs);
}

inline void mix_top_refl(const float *mono, int frames, float sx, float sz) {
    if (!mono || frames <= 0 || !g_inline_cs_init || g_active_clients.load(std::memory_order_relaxed) <= 0) return;
    if (frames > 2048) frames = 2048;
    float hlen = std::hypot(sx, sz);
    float nx = (hlen > 1e-4f) ? (sx / hlen) : 0.f;
    float nz = (hlen > 1e-4f) ? (sz / hlen) : -1.f;
    float r = std::clamp(0.5f + 0.5f * nx, 0.f, 1.f);
    float f = std::clamp(0.5f - 0.5f * nz, 0.f, 1.f);
    float g0 = std::sqrt((1.f - r) * f);
    float g1 = std::sqrt(r * f);
    float g2 = std::sqrt((1.f - r) * (1.f - f));
    float g3 = std::sqrt(r * (1.f - f));
    EnterCriticalSection(&g_inline_cs);
    LONG base = g_inline_rd;
    for (int i = 0; i < frames; ++i) {
        unsigned idx = unsigned((base + i) & INLINE_MASK) * 4;
        float s = mono[i] * 0.70f;
        g_inline_top[idx + 0] += s * g0;
        g_inline_top[idx + 1] += s * g1;
        g_inline_top[idx + 2] += s * g2;
        g_inline_top[idx + 3] += s * g3;
    }
    if (base + frames > g_inline_top_wr) g_inline_top_wr = base + frames;
    LeaveCriticalSection(&g_inline_cs);
}

static void destroy_client_locked(VirtClient &vc) {
    if (vc.sh_ok) {
        for (int c = 0; c < 8; ++c) {
            if (c != 3) steam_hrtf_voice_destroy(&vc.sh, &vc.spk[c]);
        }
        for (int c = 0; c < 4; ++c) {
            steam_hrtf_voice_destroy(&vc.sh, &vc.top_spk[c]);
        }
        steam_hrtf_shutdown(&vc.sh);
        vc.sh_ok = 0;
        g_active_clients.fetch_sub(1, std::memory_order_release);
    }
    if (vc.scratch) { free(vc.scratch); vc.scratch = nullptr; vc.scratch_bytes = 0; }
    vc.ac = nullptr;
    vc.rc = nullptr;
    vc.real_buf = nullptr;
    vc.lim_env = 0.0f;
}

static VirtClient *find_by_ac_locked(IAudioClient *ac) {
    for (int i = 0; i < MAX_CLIENTS; ++i) {
        if (g_clients[i].ac == ac) return &g_clients[i];
    }
    return nullptr;
}

static VirtClient *find_by_rc_locked(IAudioRenderClient *rc) {
    for (int i = 0; i < MAX_CLIENTS; ++i) {
        if (g_clients[i].rc == rc) return &g_clients[i];
    }
    return nullptr;
}

static VirtClient *alloc_client_locked(IAudioClient *ac) {
    VirtClient *existing = find_by_ac_locked(ac);
    if (existing) { destroy_client_locked(*existing); return existing; }
    for (int i = 0; i < MAX_CLIENTS; ++i) {
        if (!g_clients[i].ac) return &g_clients[i];
    }
    int oldest = 0;
    for (int i = 1; i < MAX_CLIENTS; ++i) {
        if (g_clients[i].last_used < g_clients[oldest].last_used) oldest = i;
    }
    destroy_client_locked(g_clients[oldest]);
    return &g_clients[oldest];
}

// Original function pointers
typedef HRESULT (STDMETHODCALLTYPE *FnActivate)(IMMDevice *, REFIID, DWORD, PROPVARIANT *, void **);
typedef HRESULT (STDMETHODCALLTYPE *FnAcInit)(IAudioClient *, AUDCLNT_SHAREMODE, DWORD, REFERENCE_TIME, REFERENCE_TIME, const WAVEFORMATEX *, LPCGUID);
typedef HRESULT (STDMETHODCALLTYPE *FnAcGetMixFmt)(IAudioClient *, WAVEFORMATEX **);
typedef HRESULT (STDMETHODCALLTYPE *FnAcIsFmtSup)(IAudioClient *, AUDCLNT_SHAREMODE, const WAVEFORMATEX *, WAVEFORMATEX **);
typedef HRESULT (STDMETHODCALLTYPE *FnAcGetService)(IAudioClient *, REFIID, void **);
typedef HRESULT (STDMETHODCALLTYPE *FnRcGetBuf)(IAudioRenderClient *, UINT32, BYTE **);
typedef HRESULT (STDMETHODCALLTYPE *FnRcRelBuf)(IAudioRenderClient *, UINT32, DWORD);

static FnActivate     o_activate = nullptr;
static FnAcInit       o_ac_init = nullptr;
static FnAcGetMixFmt  o_ac_getmix = nullptr;
static FnAcIsFmtSup   o_ac_isfmtsup = nullptr;
static FnAcGetService o_ac_getsvc = nullptr;
static FnRcGetBuf     o_rc_getbuf = nullptr;
static FnRcRelBuf     o_rc_relbuf = nullptr;

static HRESULT STDMETHODCALLTYPE hk_rc_getbuf(IAudioRenderClient *self, UINT32 numFrames, BYTE **ppData) {
    if (!ppData) return o_rc_getbuf(self, numFrames, ppData);
    VirtClient *vc = nullptr;
    EnterCriticalSection(&g_cs);
    vc = find_by_rc_locked(self);
    LeaveCriticalSection(&g_cs);
    if (!vc || !vc->sh_ok) return o_rc_getbuf(self, numFrames, ppData);

    BYTE *real_p = nullptr;
    HRESULT hr = o_rc_getbuf(self, numFrames, &real_p);
    if (FAILED(hr) || !real_p) return hr;

    size_t frame_bytes = (size_t)vc->in_ch * (size_t)(vc->in_bits / 8);
    size_t need = (size_t)numFrames * frame_bytes;
    if (need > vc->scratch_bytes) {
        float *nb = (float *)realloc(vc->scratch, need + 4096);
        if (!nb) {
            o_rc_relbuf(self, 0, 0);
            return E_OUTOFMEMORY;
        }
        vc->scratch = nb;
        vc->scratch_bytes = need + 4096;
    }
    if (need > 0) memset(vc->scratch, 0, need);
    vc->real_buf = real_p;
    vc->last_used = GetTickCount64();
    *ppData = (BYTE *)vc->scratch;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hk_rc_relbuf(IAudioRenderClient *self, UINT32 numFrames, DWORD dwFlags) {
    VirtClient *vc = nullptr;
    EnterCriticalSection(&g_cs);
    vc = find_by_rc_locked(self);
    LeaveCriticalSection(&g_cs);
    if (!vc || !vc->sh_ok) return o_rc_relbuf(self, numFrames, dwFlags);

    BYTE *real_p = vc->real_buf;
    vc->real_buf = nullptr;

    if (real_p && numFrames > 0 && !(dwFlags & AUDCLNT_BUFFERFLAGS_SILENT) && vc->scratch) {
        // ITU 7.1 virtual speaker directions (+X right, +Y up, -Z front)
        static constexpr float dir71[8][3] = {
            { -0.500f, 0.0f, -0.866f }, // 0: FL  -30 deg
            {  0.500f, 0.0f, -0.866f }, // 1: FR  +30 deg
            {  0.000f, 0.0f, -1.000f }, // 2: FC    0 deg
            {  0.000f, 0.0f, -1.000f }, // 3: LFE (direct)
            { -0.574f, 0.0f,  0.819f }, // 4: BL -145 deg
            {  0.574f, 0.0f,  0.819f }, // 5: BR +145 deg
            { -0.996f, 0.0f,  0.087f }, // 6: SL  -95 deg
            {  0.996f, 0.0f,  0.087f }, // 7: SR  +95 deg
        };
        static constexpr float dir51[6][3] = {
            { -0.500f, 0.0f, -0.866f }, // 0: FL  -30 deg
            {  0.500f, 0.0f, -0.866f }, // 1: FR  +30 deg
            {  0.000f, 0.0f, -1.000f }, // 2: FC    0 deg
            {  0.000f, 0.0f, -1.000f }, // 3: LFE (direct)
            { -0.906f, 0.0f,  0.423f }, // 4: BL -115 deg
            {  0.906f, 0.0f,  0.423f }, // 5: BR +115 deg
        };

        float *out_lr = reinterpret_cast<float *>(real_p);
        float ch_buf[8][2048];
        int nch = vc->in_ch;
        if (nch > 8) nch = 8;

        UINT32 off = 0;
        while (off < numFrames) {
            UINT32 blk = numFrames - off;
            if (blk > 2048) blk = 2048;

            if (vc->is_float && vc->in_bits == 32) {
                const float *in = vc->scratch + (size_t)off * (size_t)nch;
                for (UINT32 f = 0; f < blk; ++f) {
                    for (int c = 0; c < nch; ++c) ch_buf[c][f] = in[(size_t)f * (size_t)nch + c];
                }
            } else if (vc->in_bits == 16) {
                const short *in = reinterpret_cast<const short *>(vc->scratch) + (size_t)off * (size_t)nch;
                for (UINT32 f = 0; f < blk; ++f) {
                    for (int c = 0; c < nch; ++c) ch_buf[c][f] = (float)in[(size_t)f * (size_t)nch + c] * (1.0f / 32768.0f);
                }
            } else {
                for (int c = 0; c < nch; ++c) memset(ch_buf[c], 0, blk * sizeof(float));
            }

            float *dst = out_lr + (size_t)off * 2;
            memset(dst, 0, (size_t)blk * 2 * sizeof(float));

            const float (*dirs)[3] = (nch == 6) ? dir51 : dir71;
            for (int c = 0; c < nch; ++c) {
                if (c == 3) {
                    for (UINT32 f = 0; f < blk; ++f) {
                        float lf = ch_buf[3][f] * 0.20f;
                        dst[f * 2 + 0] += lf;
                        dst[f * 2 + 1] += lf;
                    }
                } else {
                    steam_hrtf_voice_process(&vc->sh, &vc->spk[c], ch_buf[c], dst, blk,
                                             dirs[c][0], dirs[c][1], dirs[c][2], 1.0f, 0.26f, 1);
                }
            }

            // Sum synchronous inline per-source MIT KEMAR binaural voices + overhead reflections (0 ms latency!)
            if (g_inline_cs_init) {
                static constexpr float topDir[4][3] = {
                    { -0.50f, 0.707f, -0.50f },
                    {  0.50f, 0.707f, -0.50f },
                    { -0.50f, 0.707f,  0.50f },
                    {  0.50f, 0.707f,  0.50f },
                };
                float top_ch[4][2048];
                int has_top = 0;
                EnterCriticalSection(&g_inline_cs);
                LONG rd = g_inline_rd;
                LONG avail_lr  = g_inline_wr - rd;
                LONG avail_top = g_inline_top_wr - rd;
                UINT32 n_lr  = (avail_lr > 0)  ? std::min<UINT32>((UINT32)avail_lr, blk)  : 0;
                UINT32 n_top = (avail_top > 0) ? std::min<UINT32>((UINT32)avail_top, blk) : 0;
                for (UINT32 f = 0; f < n_lr; ++f) {
                    unsigned idx = unsigned((rd + (LONG)f) & INLINE_MASK) * 2;
                    dst[f * 2 + 0] += g_inline_lr[idx + 0];
                    dst[f * 2 + 1] += g_inline_lr[idx + 1];
                    g_inline_lr[idx + 0] = 0.0f;
                    g_inline_lr[idx + 1] = 0.0f;
                }
                if (n_top > 0) {
                    for (UINT32 f = 0; f < n_top; ++f) {
                        unsigned idx = unsigned((rd + (LONG)f) & INLINE_MASK) * 4;
                        for (int c = 0; c < 4; ++c) {
                            float v = g_inline_top[idx + c];
                            g_inline_top[idx + c] = 0.0f;
                            top_ch[c][f] = v;
                            if (v > 1e-5f || v < -1e-5f) has_top = 1;
                        }
                    }
                    for (UINT32 f = n_top; f < blk; ++f) {
                        top_ch[0][f] = top_ch[1][f] = top_ch[2][f] = top_ch[3][f] = 0.0f;
                    }
                }
                g_inline_rd = rd + (LONG)blk;
                if (g_inline_wr < g_inline_rd) g_inline_wr = g_inline_rd;
                if (g_inline_top_wr < g_inline_rd) g_inline_top_wr = g_inline_rd;
                LeaveCriticalSection(&g_inline_cs);
                if (has_top) {
                    for (int c = 0; c < 4; ++c) {
                        steam_hrtf_voice_process(&vc->sh, &vc->top_spk[c], top_ch[c], dst, blk,
                                                 topDir[c][0], topDir[c][1], topDir[c][2], 1.0f, 0.55f, 1);
                    }
                }
            }

            // Diffuse-field +2.6 dB presence shelf (>3 kHz, 0 dB on bass) + smooth peak-envelope limiter
            float env = vc->lim_env;
            float lpl = vc->hf_lp_l, lpr = vc->hf_lp_r;
            for (UINT32 f = 0; f < blk; ++f) {
                float l = dst[f * 2 + 0];
                float r = dst[f * 2 + 1];
                /* Calibrated MIT KEMAR pinna air-shelf (+1.8 dB above ~4.5 kHz, crisp without harshness) */
                lpl += 0.44f * (l - lpl);
                lpr += 0.44f * (r - lpr);
                l += 0.22f * (l - lpl);
                r += 0.22f * (r - lpr);
                float pk = fabsf(l);
                float pr = fabsf(r);
                if (pr > pk) pk = pr;
                if (pk > env) env += (pk - env) * 0.04f;
                else env += (pk - env) * 0.00025f;
                if (env > 0.88f) {
                    float g = 0.88f / env;
                    l *= g; r *= g;
                }
                if (l > 0.98f) l = 0.98f; else if (l < -0.98f) l = -0.98f;
                if (r > 0.98f) r = 0.98f; else if (r < -0.98f) r = -0.98f;
                dst[f * 2 + 0] = l;
                dst[f * 2 + 1] = r;
            }
            vc->lim_env = env;
            vc->hf_lp_l = lpl;
            vc->hf_lp_r = lpr;
            off += blk;
        }
    }

    return o_rc_relbuf(self, numFrames, dwFlags);
}

static void hook_rc_vtable(IAudioRenderClient *rc) {
    if (g_rc_hooked.exchange(true)) return;
    void **vt = *reinterpret_cast<void ***>(rc);
    if (MH_CreateHook(vt[3], (void *)hk_rc_getbuf, (void **)&o_rc_getbuf) == MH_OK) MH_EnableHook(vt[3]);
    if (MH_CreateHook(vt[4], (void *)hk_rc_relbuf, (void **)&o_rc_relbuf) == MH_OK) MH_EnableHook(vt[4]);
}

static HRESULT STDMETHODCALLTYPE hk_ac_getmix(IAudioClient *self, WAVEFORMATEX **ppDeviceFormat) {
    HRESULT hr = o_ac_getmix(self, ppDeviceFormat);
    if (SUCCEEDED(hr) && ppDeviceFormat && *ppDeviceFormat && (*ppDeviceFormat)->nChannels == 2) {
        DWORD sr = (*ppDeviceFormat)->nSamplesPerSec;
        if (sr < 8000 || sr > 96000) sr = 48000;
        auto *wfxe = (WAVEFORMATEXTENSIBLE *)CoTaskMemAlloc(sizeof(WAVEFORMATEXTENSIBLE));
        if (wfxe) {
            memset(wfxe, 0, sizeof(*wfxe));
            wfxe->Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
            wfxe->Format.nChannels = 8;
            wfxe->Format.nSamplesPerSec = sr;
            wfxe->Format.wBitsPerSample = 32;
            wfxe->Format.nBlockAlign = 8 * 4;
            wfxe->Format.nAvgBytesPerSec = sr * 8 * 4;
            wfxe->Format.cbSize = 22;
            wfxe->Samples.wValidBitsPerSample = 32;
            wfxe->dwChannelMask = KSAUDIO_SPEAKER_7POINT1_SURROUND;
            wfxe->SubFormat = KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
            CoTaskMemFree(*ppDeviceFormat);
            *ppDeviceFormat = &wfxe->Format;
        }
    }
    return hr;
}

static HRESULT STDMETHODCALLTYPE hk_ac_isfmtsup(IAudioClient *self, AUDCLNT_SHAREMODE mode,
                                                 const WAVEFORMATEX *pFmt, WAVEFORMATEX **ppClosest) {
    if (mode == AUDCLNT_SHAREMODE_SHARED && pFmt && (pFmt->nChannels == 6 || pFmt->nChannels == 8) &&
        (pFmt->wBitsPerSample == 32 || pFmt->wBitsPerSample == 16)) {
        if (ppClosest) *ppClosest = nullptr;
        return S_OK;
    }
    return o_ac_isfmtsup(self, mode, pFmt, ppClosest);
}

static HRESULT STDMETHODCALLTYPE hk_ac_init(IAudioClient *self, AUDCLNT_SHAREMODE mode, DWORD flags,
                                            REFERENCE_TIME bufDur, REFERENCE_TIME period,
                                            const WAVEFORMATEX *pFmt, LPCGUID sessionGuid) {
    if (mode == AUDCLNT_SHAREMODE_SHARED && pFmt && (pFmt->nChannels == 6 || pFmt->nChannels == 8) &&
        (pFmt->wBitsPerSample == 32 || pFmt->wBitsPerSample == 16)) {
        int is_flt = (pFmt->wFormatTag == WAVE_FORMAT_IEEE_FLOAT);
        if (pFmt->wFormatTag == WAVE_FORMAT_EXTENSIBLE && pFmt->cbSize >= 22) {
            auto *ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(pFmt);
            is_flt = IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT) ? 1 : 0;
        }
        DWORD sr = pFmt->nSamplesPerSec ? pFmt->nSamplesPerSec : 48000;
        WAVEFORMATEXTENSIBLE st{};
        st.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        st.Format.nChannels = 2;
        st.Format.nSamplesPerSec = sr;
        st.Format.wBitsPerSample = 32;
        st.Format.nBlockAlign = 8;
        st.Format.nAvgBytesPerSec = sr * 8;
        st.Format.cbSize = 22;
        st.Samples.wValidBitsPerSample = 32;
        st.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
        st.SubFormat = KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;

        HRESULT hr = o_ac_init(self, mode, flags, bufDur, period, &st.Format, sessionGuid);
        if (FAILED(hr)) {
            hr = o_ac_init(self, mode, flags | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                           bufDur, period, &st.Format, sessionGuid);
        }
        if (SUCCEEDED(hr)) {
            EnterCriticalSection(&g_cs);
            VirtClient *vc = alloc_client_locked(self);
            vc->ac = self;
            vc->rc = nullptr;
            vc->in_ch = pFmt->nChannels;
            vc->in_bits = pFmt->wBitsPerSample;
            vc->is_float = is_flt;
            vc->sr = (int)sr;
            vc->lim_env = 0.0f;
            vc->last_used = GetTickCount64();
            vc->scratch_bytes = 8192 * 8 * sizeof(float);
            vc->scratch = (float *)calloc(1, vc->scratch_bytes);
            if (steam_hrtf_init(&vc->sh, g_dll_dir, (int)sr, g_sofa_path)) {
                int ok = 1;
                for (int c = 0; c < 8 && ok; ++c) {
                    if (c != 3) ok = steam_hrtf_voice_init(&vc->sh, &vc->spk[c]);
                }
                for (int c = 0; c < 4 && ok; ++c) {
                    ok = steam_hrtf_voice_init(&vc->sh, &vc->top_spk[c]);
                }
                vc->sh_ok = ok;
                if (ok) g_active_clients.fetch_add(1, std::memory_order_release);
            }
            int sh_ok = vc->sh_ok;
            int sofa = vc->sh.using_sofa;
            LeaveCriticalSection(&g_cs);
            if (g_log) {
                g_log("[ok] [WasapiSteamHRTF] Intercepted %dch %luHz WASAPI stream -> 7.1 Virtual Surround Binaural HRTF (ok=%d hrtf=%s)",
                      (int)pFmt->nChannels, (unsigned long)sr, sh_ok, sofa ? g_sofa_path : "MIT KEMAR");
            }
        }
        return hr;
    }
    return o_ac_init(self, mode, flags, bufDur, period, pFmt, sessionGuid);
}

static HRESULT STDMETHODCALLTYPE hk_ac_getsvc(IAudioClient *self, REFIID riid, void **ppv) {
    HRESULT hr = o_ac_getsvc(self, riid, ppv);
    if (SUCCEEDED(hr) && ppv && *ppv && IsEqualIID(riid, __uuidof(IAudioRenderClient))) {
        EnterCriticalSection(&g_cs);
        VirtClient *vc = find_by_ac_locked(self);
        if (vc && vc->sh_ok) {
            vc->rc = reinterpret_cast<IAudioRenderClient *>(*ppv);
            vc->last_used = GetTickCount64();
            hook_rc_vtable(vc->rc);
        }
        LeaveCriticalSection(&g_cs);
    }
    return hr;
}

static void hook_ac_vtable(IAudioClient *ac) {
    if (g_ac_hooked.exchange(true)) return;
    void **vt = *reinterpret_cast<void ***>(ac);
    if (MH_CreateHook(vt[3],  (void *)hk_ac_init,     (void **)&o_ac_init)     == MH_OK) MH_EnableHook(vt[3]);
    if (MH_CreateHook(vt[8],  (void *)hk_ac_getmix,   (void **)&o_ac_getmix)   == MH_OK) MH_EnableHook(vt[8]);
    if (MH_CreateHook(vt[9],  (void *)hk_ac_isfmtsup, (void **)&o_ac_isfmtsup) == MH_OK) MH_EnableHook(vt[9]);
    if (MH_CreateHook(vt[14], (void *)hk_ac_getsvc,   (void **)&o_ac_getsvc)   == MH_OK) MH_EnableHook(vt[14]);
}

static HRESULT STDMETHODCALLTYPE hk_activate(IMMDevice *self, REFIID iid, DWORD clsCtx,
                                             PROPVARIANT *actParams, void **ppInterface) {
    HRESULT hr = o_activate(self, iid, clsCtx, actParams, ppInterface);
    if (SUCCEEDED(hr) && ppInterface && *ppInterface && IsEqualIID(iid, __uuidof(IAudioClient))) {
        hook_ac_vtable(reinterpret_cast<IAudioClient *>(*ppInterface));
    }
    return hr;
}

static bool is_steam_hrtf_mode(const wchar_t *dll_dir) {
    wchar_t ini[MAX_PATH]{};
    wcsncpy_s(ini, dll_dir, _TRUNCATE);
    size_t len = wcslen(ini);
    if (len > 0 && ini[len - 1] != L'\\' && ini[len - 1] != L'/') wcscat_s(ini, L"\\");
    wcscat_s(ini, L"MCCSpatialAudio.ini");
    wchar_t buf[64]{};
    GetPrivateProfileStringW(L"Audio", L"OutputMode", L"Auto", buf, 64, ini);
    wchar_t sofa[MAX_PATH]{};
    GetPrivateProfileStringW(L"Audio", L"SteamHRTFSofa", L"", sofa, MAX_PATH, ini);
    if (sofa[0]) WideCharToMultiByte(CP_UTF8, 0, sofa, -1, g_sofa_path, MAX_PATH, nullptr, nullptr);
    return (_wcsicmp(buf, L"SteamHRTF") == 0 || _wcsicmp(buf, L"SteamAudio") == 0 ||
            _wcsicmp(buf, L"Steam") == 0 || _wcsicmp(buf, L"HRTF") == 0 || wcscmp(buf, L"3") == 0);
}

inline void install(const wchar_t *dll_dir, LogFn log_fn) {
    if (g_installed.exchange(true)) return;
    g_log = log_fn;
    if (!dll_dir || !dll_dir[0]) return;
    wcsncpy_s(g_dll_dir, dll_dir, _TRUNCATE);
    if (!is_steam_hrtf_mode(dll_dir)) return;

    if (!g_cs_init) { InitializeCriticalSection(&g_cs); g_cs_init = true; }
    if (!g_inline_cs_init) { InitializeCriticalSection(&g_inline_cs); g_inline_cs_init = true; }

    HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *enm = nullptr;
    IMMDevice *dev = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                   __uuidof(IMMDeviceEnumerator), (void **)&enm)) && enm) {
        if (SUCCEEDED(enm->GetDefaultAudioEndpoint(eRender, eConsole, &dev)) && dev) {
            void **vt = *reinterpret_cast<void ***>(dev);
            if (MH_CreateHook(vt[3], (void *)hk_activate, (void **)&o_activate) == MH_OK &&
                MH_EnableHook(vt[3]) == MH_OK) {
                if (g_log) g_log("[ok] [WasapiSteamHRTF] Armed 7.1 Virtual Surround -> Steam Audio HRTF hook (OutputMode=SteamHRTF)");
            }
            dev->Release();
        }
        enm->Release();
    }
    if (SUCCEEDED(co)) CoUninitialize();
}

} // namespace wasapi_sh

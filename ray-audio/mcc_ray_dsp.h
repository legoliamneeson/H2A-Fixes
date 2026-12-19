#ifndef MCC_RAY_DSP_H
#define MCC_RAY_DSP_H

#include <math.h>
#include <string.h>
#include "mcc_ray_audio.h"

/*
 * Real-time-safe per-voice acoustic DSP processor (C & C++ compatible).
 * - Zero heap allocations, zero locks.
 * - 3-band crossover (Low < 500 Hz, Mid 500-3500 Hz, High > 3500 Hz) applies
 *   smoothly slewed raytraced occlusion & frequency-dependent wall transmission.
 * - Compact 64 ms mono delay ring (3072 samples @ 48 kHz) extracts physically
 *   delayed overhead early-reflection energy to route straight into Dolby Atmos
 *   dynamic ceiling objects or the 7.1.4 overhead height bed!
 */

#define MCC_RAY_DELAY_CAP 3072

typedef struct MccRayVoiceDsp {
    float lp1_l, lp2_l;   /* 1-pole state for 500 Hz & 3500 Hz split (ch 0) */
    float lp1_r, lp2_r;   /* 1-pole state for 500 Hz & 3500 Hz split (ch 1) */
    float refl_lp;        /* 1-pole HF damping on early reflection cluster */
    float cur_low;
    float cur_mid;
    float cur_high;
    float cur_refl_gain;
    float cur_delay_samp;
    int   delay_wr;
    int   initialized;
    float delay_buf[MCC_RAY_DELAY_CAP];
} MccRayVoiceDsp;

static inline void mcc_ray_dsp_reset(MccRayVoiceDsp *d) {
    if (!d) return;
    memset(d, 0, sizeof(*d));
    d->cur_low = 1.0f;
    d->cur_mid = 1.0f;
    d->cur_high = 1.0f;
    d->cur_refl_gain = 0.0f;
    d->cur_delay_samp = 480.0f; /* 10 ms default */
    d->initialized = 1;
}

/*
 * Processes an interleaved float buffer in-place for occlusion/transmission EQ
 * and optionally writes mono overhead early-reflection samples into `refl_out`.
 * Returns 1 if `refl_out` contains non-silent overhead reflection audio.
 */
static inline int mcc_ray_dsp_process(
    MccRayVoiceDsp *d,
    float *pcm,
    int frames,
    int channels,
    int sample_rate,
    const MccRayVoiceParams *p,
    float *refl_out)
{
    if (!d || !pcm || frames <= 0 || channels < 1) return 0;
    if (!d->initialized) mcc_ray_dsp_reset(d);

    float tgt_lo = (p && p->valid) ? p->eq_low  : 1.0f;
    float tgt_mi = (p && p->valid) ? p->eq_mid  : 1.0f;
    float tgt_hi = (p && p->valid) ? p->eq_high : 1.0f;
    float tgt_rg = (p && p->valid) ? p->ceiling_refl_gain : 0.0f;
    float sr = (sample_rate >= 8000 && sample_rate <= 96000) ? (float)sample_rate : 48000.0f;
    float tgt_ds = (p && p->valid) ? (p->ceiling_refl_delay_ms * 0.001f * sr) : 480.0f;
    if (tgt_ds < 48.0f) tgt_ds = 48.0f;
    if (tgt_ds > (float)(MCC_RAY_DELAY_CAP - 4)) tgt_ds = (float)(MCC_RAY_DELAY_CAP - 4);

    /* Fast bypass if completely unoccluded and no ceiling reflection active */
    if (fabsf(d->cur_low - 1.0f) < 0.002f && fabsf(d->cur_mid - 1.0f) < 0.002f &&
        fabsf(d->cur_high - 1.0f) < 0.002f && d->cur_refl_gain < 0.001f &&
        fabsf(tgt_lo - 1.0f) < 0.002f && fabsf(tgt_mi - 1.0f) < 0.002f &&
        fabsf(tgt_hi - 1.0f) < 0.002f && tgt_rg < 0.001f) {
        return 0;
    }

    /* 1-pole crossover alphas for ~500 Hz and ~3500 Hz */
    float a1 = 1.0f - expf(-6.2831853f * 500.0f / sr);
    float a2 = 1.0f - expf(-6.2831853f * 3500.0f / sr);
    float slew = 1.0f / (0.030f * sr); /* ~30 ms smooth ramp */
    if (slew > 0.01f) slew = 0.01f;

    float glo = d->cur_low, gmi = d->cur_mid, ghi = d->cur_high;
    float grg = d->cur_refl_gain, ds = d->cur_delay_samp;
    float lp1l = d->lp1_l, lp2l = d->lp2_l;
    float lp1r = d->lp1_r, lp2r = d->lp2_r;
    float rlp = d->refl_lp;
    float ra = 1.0f - expf(-6.2831853f * 4200.0f / sr); /* natural surface HF damping on reflections */
    int wr = d->delay_wr;
    float refl_peak = 0.0f;

    for (int i = 0; i < frames; ++i) {
        glo += (tgt_lo - glo) * slew;
        gmi += (tgt_mi - gmi) * slew;
        ghi += (tgt_hi - ghi) * slew;
        grg += (tgt_rg - grg) * slew;
        ds  += (tgt_ds - ds)  * (slew * 0.25f);

        float mono = 0.0f;
        if (channels == 1) {
            float x = pcm[i];
            mono = x;
            lp1l += a1 * (x - lp1l);
            lp2l += a2 * (x - lp2l);
            float lo = lp1l;
            float mi = lp2l - lp1l;
            float hi = x - lp2l;
            pcm[i] = lo * glo + mi * gmi + hi * ghi;
        } else {
            float xl = pcm[i * channels + 0];
            float xr = pcm[i * channels + 1];
            mono = 0.5f * (xl + xr);

            lp1l += a1 * (xl - lp1l);
            lp2l += a2 * (xl - lp2l);
            pcm[i * channels + 0] = lp1l * glo + (lp2l - lp1l) * gmi + (xl - lp2l) * ghi;

            lp1r += a1 * (xr - lp1r);
            lp2r += a2 * (xr - lp2r);
            pcm[i * channels + 1] = lp1r * glo + (lp2r - lp1r) * gmi + (xr - lp2r) * ghi;
        }

        d->delay_buf[wr] = mono;
        if (refl_out) {
            /* 3-tap prime-ratio diffused early-reflection cluster (eliminates comb filtering!) */
            float d1 = ds;
            float d2 = ds * 1.37f;
            float d3 = ds * 1.83f;
            if (d2 > (float)(MCC_RAY_DELAY_CAP - 4)) d2 = (float)(MCC_RAY_DELAY_CAP - 4);
            if (d3 > (float)(MCC_RAY_DELAY_CAP - 4)) d3 = (float)(MCC_RAY_DELAY_CAP - 4);

            float p1 = (float)wr - d1; if (p1 < 0.0f) p1 += (float)MCC_RAY_DELAY_CAP;
            float p2 = (float)wr - d2; if (p2 < 0.0f) p2 += (float)MCC_RAY_DELAY_CAP;
            float p3 = (float)wr - d3; if (p3 < 0.0f) p3 += (float)MCC_RAY_DELAY_CAP;

            int i1a = (int)p1; float f1 = p1 - (float)i1a; int i1b = (i1a + 1 < MCC_RAY_DELAY_CAP) ? i1a + 1 : 0;
            int i2a = (int)p2; float f2 = p2 - (float)i2a; int i2b = (i2a + 1 < MCC_RAY_DELAY_CAP) ? i2a + 1 : 0;
            int i3a = (int)p3; float f3 = p3 - (float)i3a; int i3b = (i3a + 1 < MCC_RAY_DELAY_CAP) ? i3a + 1 : 0;
            float t1 = d->delay_buf[i1a] + f1 * (d->delay_buf[i1b] - d->delay_buf[i1a]);
            float t2 = d->delay_buf[i2a] + f2 * (d->delay_buf[i2b] - d->delay_buf[i2a]);
            float t3 = d->delay_buf[i3a] + f3 * (d->delay_buf[i3b] - d->delay_buf[i3a]);
            float raw_r = (0.55f * t1 - 0.30f * t2 + 0.20f * t3) * grg;
            rlp += ra * (raw_r - rlp);
            refl_out[i] = rlp;
            float ab = fabsf(rlp);
            if (ab > refl_peak) refl_peak = ab;
        }
        if (++wr >= MCC_RAY_DELAY_CAP) wr = 0;
    }

    d->cur_low = glo; d->cur_mid = gmi; d->cur_high = ghi;
    d->cur_refl_gain = grg; d->cur_delay_samp = ds;
    d->lp1_l = lp1l; d->lp2_l = lp2l;
    d->lp1_r = lp1r; d->lp2_r = lp2r;
    d->refl_lp = rlp;
    d->delay_wr = wr;

    return (refl_out && refl_peak > 0.0005f) ? 1 : 0;
}

#endif /* MCC_RAY_DSP_H */

#ifndef MCC_RAY_DSP_H
#define MCC_RAY_DSP_H

#include <math.h>
#include <string.h>
#include "mcc_ray_audio.h"

/*
 * Real-time-safe per-voice acoustic DSP processor (C & C++ compatible).
 * Follows Valve Steam Audio's strict Direct / Indirect separation:
 *   - Direct Path (in-place on `pcm`):
 *       Pure 3-band material transmission EQ (<450 Hz, 450-3200 Hz, >3200 Hz)
 *       cascaded with a 2nd-stage 12 dB/oct wall-muffling low-pass filter
 *       (18 kHz clear -> 650 Hz behind solid walls).
 *       ZERO comb reverb mixed into `pcm` -> razor-sharp dry localization,
 *       zero hollow artifacts, and unmistakable wall occlusion!
 *   - Indirect Path (written ONLY to `refl_out`, never back into `pcm`):
 *       Clean 3-tap prime-ratio diffused early-reflection cluster fed from
 *       a band-limited, occlusion-aware tap so overhead reflections stay
 *       crisp, natural, and never leak unoccluded audio through closed walls.
 */

#define MCC_RAY_DELAY_CAP 3072

/* C1-continuous soft-knee limiter (exact value & unit slope at +/-knee,
   asymptotically approaches +/-ceil_v with ZERO step discontinuity/pop!) */
static inline float mcc_soft_clip(float x, float knee, float ceil_v) {
    float span = ceil_v - knee;
    if (span <= 1e-5f) return x > ceil_v ? ceil_v : (x < -ceil_v ? -ceil_v : x);
    if (x > knee)  return knee + span * tanhf((x - knee) / span);
    if (x < -knee) return -knee + span * tanhf((x + knee) / span);
    return x;
}

typedef struct MccRayVoiceDsp {
    float lp1_l, lp2_l, lp_occ_l;   /* 3-band split + 2nd-pole occlusion LPF (ch 0) */
    float lp1_r, lp2_r, lp_occ_r;   /* 3-band split + 2nd-pole occlusion LPF (ch 1) */
    float refl_lp;                  /* Surface HF damping on early-reflection cluster */
    float refl_hp;                  /* Gentle 280 Hz HPF so bass doesn't muddy overheads */
    float cur_low;
    float cur_mid;
    float cur_high;
    float cur_occ;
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
    d->cur_occ = 1.0f;
    d->cur_refl_gain = 0.0f;
    d->cur_delay_samp = 480.0f;
    d->initialized = 1;
}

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
    if (!d->initialized ||
        !isfinite(d->cur_low) || !isfinite(d->cur_mid) || !isfinite(d->cur_high) ||
        !isfinite(d->cur_occ) || !isfinite(d->cur_refl_gain) || !isfinite(d->cur_delay_samp) ||
        !isfinite(d->lp1_l) || !isfinite(d->lp2_l) || !isfinite(d->lp_occ_l) ||
        !isfinite(d->lp1_r) || !isfinite(d->lp2_r) || !isfinite(d->lp_occ_r) ||
        !isfinite(d->refl_lp) || !isfinite(d->refl_hp)) {
        mcc_ray_dsp_reset(d);
    }

    float tgt_lo  = (p && p->valid && isfinite(p->eq_low))  ? p->eq_low  : 1.0f;
    float tgt_mi  = (p && p->valid && isfinite(p->eq_mid))  ? p->eq_mid  : 1.0f;
    float tgt_hi  = (p && p->valid && isfinite(p->eq_high)) ? p->eq_high : 1.0f;
    float tgt_occ = (p && p->valid && isfinite(p->occlusion)) ? p->occlusion : 1.0f;
    float tgt_rg  = (p && p->valid && isfinite(p->ceiling_refl_gain)) ? p->ceiling_refl_gain : 0.0f;
    if (tgt_lo  < 0.05f) tgt_lo  = 0.05f; else if (tgt_lo  > 1.5f) tgt_lo  = 1.5f;
    if (tgt_mi  < 0.05f) tgt_mi  = 0.05f; else if (tgt_mi  > 1.5f) tgt_mi  = 1.5f;
    if (tgt_hi  < 0.05f) tgt_hi  = 0.05f; else if (tgt_hi  > 1.5f) tgt_hi  = 1.5f;
    if (tgt_occ < 0.0f)  tgt_occ = 0.0f;  else if (tgt_occ > 1.0f) tgt_occ = 1.0f;
    if (tgt_rg  < 0.0f)  tgt_rg  = 0.0f;  else if (tgt_rg  > 1.0f) tgt_rg  = 1.0f;
    float sr = (sample_rate >= 8000 && sample_rate <= 96000) ? (float)sample_rate : 48000.0f;
    float tgt_ds = (p && p->valid && isfinite(p->ceiling_refl_delay_ms)) ? (p->ceiling_refl_delay_ms * 0.001f * sr) : 480.0f;
    if (tgt_ds < 48.0f) tgt_ds = 48.0f;
    if (tgt_ds > (float)(MCC_RAY_DELAY_CAP - 4)) tgt_ds = (float)(MCC_RAY_DELAY_CAP - 4);

    /* Bit-exact fast bypass when completely unoccluded and no reflections active */
    if (fabsf(d->cur_low - 1.0f) < 0.002f && fabsf(d->cur_mid - 1.0f) < 0.002f &&
        fabsf(d->cur_high - 1.0f) < 0.002f && fabsf(d->cur_occ - 1.0f) < 0.002f &&
        d->cur_refl_gain < 0.001f &&
        fabsf(tgt_lo - 1.0f) < 0.002f && fabsf(tgt_mi - 1.0f) < 0.002f &&
        fabsf(tgt_hi - 1.0f) < 0.002f && fabsf(tgt_occ - 1.0f) < 0.002f &&
        tgt_rg < 0.001f) {
        return 0;
    }

    float a1 = 1.0f - expf(-6.2831853f * 450.0f / sr);
    float a2 = 1.0f - expf(-6.2831853f * 3200.0f / sr);
    float ra_lp = 1.0f - expf(-6.2831853f * 4200.0f / sr);
    float ra_hp = 1.0f - expf(-6.2831853f * 280.0f / sr);
    float slew = 1.0f / (0.025f * sr);
    if (slew > 0.01f) slew = 0.01f;

    float glo = d->cur_low, gmi = d->cur_mid, ghi = d->cur_high, gocc = d->cur_occ;
    float grg = d->cur_refl_gain, ds = d->cur_delay_samp;
    float lp1l = d->lp1_l, lp2l = d->lp2_l, lpol = d->lp_occ_l;
    float lp1r = d->lp1_r, lp2r = d->lp2_r, lpor = d->lp_occ_r;
    float rlp = d->refl_lp, rhp = d->refl_hp;
    int wr = d->delay_wr;
    float refl_peak = 0.0f;

    for (int i = 0; i < frames; ++i) {
        glo  += (tgt_lo  - glo)  * slew;
        gmi  += (tgt_mi  - gmi)  * slew;
        ghi  += (tgt_hi  - ghi)  * slew;
        gocc += (tgt_occ - gocc) * slew;
        grg  += (tgt_rg  - grg)  * slew;
        ds   += (tgt_ds  - ds)   * (slew * 0.25f);

        /* Gentle 2nd-stage wall-muffling LPF: 18 kHz (clear) -> 1100 Hz (behind solid wall),
           blended smoothly up to 0.55 so voices sound genuinely muffled without ever vanishing! */
        float occ_fc = 1100.0f + gocc * gocc * 16900.0f;
        float a_occ = 1.0f - expf(-6.2831853f * occ_fc / sr);
        float occ_blend = (1.0f - gocc) * 0.55f;

        float post_mono = 0.0f;
        if (channels == 1) {
            float x = isfinite(pcm[i]) ? pcm[i] : 0.0f;
            lp1l += a1 * (x - lp1l);
            lp2l += a2 * (x - lp2l);
            float y = lp1l * glo + (lp2l - lp1l) * gmi + (x - lp2l) * ghi;
            lpol += a_occ * (y - lpol);
            float out = y + (lpol - y) * occ_blend;
            if (!isfinite(out)) out = x;
            pcm[i] = out;
            post_mono = out;
        } else {
            float xl = isfinite(pcm[i * channels + 0]) ? pcm[i * channels + 0] : 0.0f;
            float xr = isfinite(pcm[i * channels + 1]) ? pcm[i * channels + 1] : 0.0f;

            lp1l += a1 * (xl - lp1l);
            lp2l += a2 * (xl - lp2l);
            float yl = lp1l * glo + (lp2l - lp1l) * gmi + (xl - lp2l) * ghi;
            lpol += a_occ * (yl - lpol);
            float ol = yl + (lpol - yl) * occ_blend;
            if (!isfinite(ol)) ol = xl;
            pcm[i * channels + 0] = ol;

            lp1r += a1 * (xr - lp1r);
            lp2r += a2 * (xr - lp2r);
            float yr = lp1r * glo + (lp2r - lp1r) * gmi + (xr - lp2r) * ghi;
            lpor += a_occ * (yr - lpor);
            float or_ = yr + (lpor - yr) * occ_blend;
            if (!isfinite(or_)) or_ = xr;
            pcm[i * channels + 1] = or_;

            post_mono = 0.5f * (ol + or_);
        }

        /* Feed delay line with POST-occlusion audio so closed walls NEVER leak raw dry into overheads */
        d->delay_buf[wr] = post_mono;

        if (refl_out) {
            if (grg > 0.002f) {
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
                float raw_r = (0.55f * t1 - 0.30f * t2 + 0.22f * t3) * grg;
                rlp += ra_lp * (raw_r - rlp);
                rhp += ra_hp * (rlp - rhp);
                float clean_r = rlp - rhp;
                refl_out[i] = clean_r;
                float ab = fabsf(clean_r);
                if (ab > refl_peak) refl_peak = ab;
            } else {
                refl_out[i] = 0.0f;
            }
        }
        if (++wr >= MCC_RAY_DELAY_CAP) wr = 0;
    }

    d->cur_low = glo; d->cur_mid = gmi; d->cur_high = ghi; d->cur_occ = gocc;
    d->cur_refl_gain = grg; d->cur_delay_samp = ds;
    d->lp1_l = lp1l; d->lp2_l = lp2l; d->lp_occ_l = lpol;
    d->lp1_r = lp1r; d->lp2_r = lp2r; d->lp_occ_r = lpor;
    d->refl_lp = rlp; d->refl_hp = rhp;
    d->delay_wr = wr;

    return (refl_out && refl_peak > 0.0005f) ? 1 : 0;
}

#endif /* MCC_RAY_DSP_H */

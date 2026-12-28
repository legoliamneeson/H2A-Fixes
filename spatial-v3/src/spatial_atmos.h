#ifndef SPATIAL_ATMOS_H
#define SPATIAL_ATMOS_H

#define ATMOS_MAX_DYN ATMOS_POSITIONAL_VOICES
#define ATMOS_POSITIONAL_VOICES 128
#define ATMOS_MAX_VOICES (ATMOS_POSITIONAL_VOICES + 8)
#define ATMOS_MAX_BEDS 4

typedef void (*atmos_log_fn)(const char *fmt, ...);

#define ATMOS_MODE_AUTO         0
#define ATMOS_MODE_HOME_THEATER 1
#define ATMOS_MODE_HEADPHONES   2
#define ATMOS_MODE_STEAM_HRTF   3

int  atmos_start(int sample_rate, atmos_log_fn log_fn);
void atmos_stop(void);
int  atmos_is_active(void);
int  atmos_max_dyn(void);
int  atmos_is_headphones(void);

void atmos_set_output_mode(int mode);
void atmos_set_sofa_path(const char *path);
void atmos_set_center_fill(float gain);
void atmos_set_height_gain(float gain);
void atmos_push_bed_idx(int bed_idx, const float *interleaved, unsigned frames, int nch);
void atmos_push_bed(const float *interleaved, unsigned frames, int nch);
void atmos_push_bed2(const float *interleaved, unsigned frames, int nch);
void atmos_push_obj(int slot, const float *in, unsigned frames, int stride,
                    float sx, float sy, float sz, int valid);
void atmos_push_ray_refl(const float *mono, unsigned frames, float sx, float sz);
void atmos_set_reverb_pull(int (__cdecl *fn)(float *, float *, float *, float *, int));
void atmos_set_mix_get(void (__cdecl *fn)(void *));
int atmos_overhead_live(int slot);
int atmos_obj_pending(int slot);
void atmos_reset_obj(int slot);

#endif

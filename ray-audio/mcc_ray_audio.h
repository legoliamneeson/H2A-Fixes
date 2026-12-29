#ifndef MCC_RAY_AUDIO_H
#define MCC_RAY_AUDIO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Game IDs matching Halo MCC titles */
#define MCC_GAME_UNKNOWN  0
#define MCC_GAME_HALO1    1
#define MCC_GAME_HALO2    2
#define MCC_GAME_HALO3    3
#define MCC_GAME_ODST     4
#define MCC_GAME_REACH    5
#define MCC_GAME_HALO4    6
#define MCC_GAME_H2AMP    7

/* Lock-free raytraced acoustic parameters returned per voice */
typedef struct MccRayVoiceParams {
    int   valid;                 /* 1 if raytracing scene is active and voice was simulated */
    float occlusion;             /* 0.0 (fully blocked) .. 1.0 (clear line of sight) */
    float transmission[3];       /* Low / Mid / High transmission through occluding geometry (0..1) */
    float eq_low;                /* Combined direct-path 3-band filter gain: Low  (~400 Hz) */
    float eq_mid;                /* Combined direct-path 3-band filter gain: Mid  (~2 kHz)  */
    float eq_high;               /* Combined direct-path 3-band filter gain: High (~8 kHz)  */
    float ceiling_refl_gain;     /* Overhead early-reflection send gain (0..1) for Dolby Atmos height */
    float ceiling_refl_delay_ms; /* Physical delay in ms of primary overhead reflection (4..60 ms) */
    float ceiling_refl_dir[3];   /* Listener-space (+X right, +Y up, -Z front) unit dir for Atmos */
    float reverb_rt60[3];        /* Live geometry-driven Low / Mid / High RT60 decay times (sec) */
    float reverb_wet;            /* Live indoor/outdoor reverb wetness (0..1) */
} MccRayVoiceParams;

/* Function pointer types for dynamic GetProcAddress loading */
typedef int  (__cdecl *pfn_mcc_ray_init)(int game_id, const wchar_t *ini_path);
typedef void (__cdecl *pfn_mcc_ray_shutdown)(void);
typedef int  (__cdecl *pfn_mcc_ray_load_map)(int game_id, const wchar_t *map_path);
typedef void (__cdecl *pfn_mcc_ray_set_listener)(
    int game_id,
    float px, float py, float pz,
    float fx, float fy, float fz,
    float ux, float uy, float uz);
typedef int  (__cdecl *pfn_mcc_ray_update_voice)(
    uint64_t voice_key,
    int game_id,
    float ex, float ey, float ez,
    MccRayVoiceParams *out_params);
typedef int  (__cdecl *pfn_mcc_ray_update_voice_ex)(
    uint64_t voice_key,
    int game_id,
    float ex, float ey, float ez,
    float clearance_m,
    MccRayVoiceParams *out_params);
typedef void (__cdecl *pfn_mcc_ray_remove_voice)(uint64_t voice_key);
typedef int  (__cdecl *pfn_mcc_ray_is_active)(void);

typedef struct MccSpeakerMix {
    float dyn_gain;       /* linear gain from DynamicObjectGainDb (-6..+6 dB) */
    float height_gain;    /* linear gain from HeightBedGainDb (-6..+6 dB) */
    float bed_gain;       /* linear gain from SpatialBedGainDb (-6..+6 dB) */
    float directionality; /* 0.50..1.50 speaker panning sharpness / width */
    float elevation_lift; /* 0.00..1.50 overhead elevation lift multiplier */
    float turn_smooth_ms; /* 10.0..80.0 ms spherical angular turn smoothing */
} MccSpeakerMix;

typedef struct MccRayApi {
    void                    *module;
    pfn_mcc_ray_init         init;
    pfn_mcc_ray_shutdown     shutdown;
    pfn_mcc_ray_load_map     load_map;
    pfn_mcc_ray_set_listener set_listener;
    pfn_mcc_ray_update_voice update_voice;
    pfn_mcc_ray_remove_voice remove_voice;
    pfn_mcc_ray_is_active    is_active;
    int  (__cdecl *hrtf_active)(void);
    void (__cdecl *hrtf_mix_lr)(const float *interleaved_lr, int frames);
    void (__cdecl *hrtf_mix_top_refl)(const float *mono, int frames, float sx, float sz);
    void (__cdecl *reverb_push)(const float *mono, int frames, float send_gain);
    int  (__cdecl *reverb_pull_quad)(float *tfl, float *tfr, float *tbl, float *tbr, int frames);
    void (__cdecl *get_speaker_mix)(MccSpeakerMix *out_mix);
    pfn_mcc_ray_update_voice_ex update_voice_ex;
} MccRayApi;

#ifdef MCC_RAY_AUDIO_EXPORTS
#define MCC_RAY_API __declspec(dllexport)
#else
#define MCC_RAY_API __declspec(dllimport)
#endif

#if defined(MCC_RAY_AUDIO_EXPORTS)
MCC_RAY_API int  __cdecl mcc_ray_init(int game_id, const wchar_t *ini_path);
MCC_RAY_API void __cdecl mcc_ray_shutdown(void);
MCC_RAY_API int  __cdecl mcc_ray_load_map(int game_id, const wchar_t *map_path);
MCC_RAY_API void __cdecl mcc_ray_set_listener(
    int game_id,
    float px, float py, float pz,
    float fx, float fy, float fz,
    float ux, float uy, float uz);
MCC_RAY_API int  __cdecl mcc_ray_update_voice(
    uint64_t voice_key,
    int game_id,
    float ex, float ey, float ez,
    MccRayVoiceParams *out_params);
MCC_RAY_API int  __cdecl mcc_ray_update_voice_ex(
    uint64_t voice_key,
    int game_id,
    float ex, float ey, float ez,
    float clearance_m,
    MccRayVoiceParams *out_params);
MCC_RAY_API void __cdecl mcc_ray_remove_voice(uint64_t voice_key);
MCC_RAY_API int  __cdecl mcc_ray_is_active(void);
MCC_RAY_API int  __cdecl mcc_ray_hrtf_active(void);
MCC_RAY_API void __cdecl mcc_ray_hrtf_mix_lr(const float *interleaved_lr, int frames);
MCC_RAY_API void __cdecl mcc_ray_hrtf_mix_top_refl(const float *mono, int frames, float sx, float sz);
MCC_RAY_API void __cdecl mcc_ray_reverb_push(const float *mono, int frames, float send_gain);
MCC_RAY_API int  __cdecl mcc_ray_reverb_pull_quad(float *tfl, float *tfr, float *tbl, float *tbr, int frames);
MCC_RAY_API void __cdecl mcc_ray_get_speaker_mix(MccSpeakerMix *out_mix);
#endif

/* Optional header-only dynamic loader for game mods (zero hard dependency) */
#ifdef _WIN32
static inline int mcc_ray_load_api(MccRayApi *api, const wchar_t *search_dir) {
    wchar_t full[MAX_PATH];
    HMODULE m = NULL;
    if (!api) return 0;
    if (api->module) return 1;
    if (search_dir && search_dir[0]) {
        _snwprintf_s(full, MAX_PATH, _TRUNCATE, L"%s\\MCCRayAudio.dll", search_dir);
        m = LoadLibraryExW(full, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    }
    if (!m) m = LoadLibraryW(L"MCCRayAudio.dll");
    if (!m) return 0;
    api->module       = (void *)m;
    api->init         = (pfn_mcc_ray_init)GetProcAddress(m, "mcc_ray_init");
    api->shutdown     = (pfn_mcc_ray_shutdown)GetProcAddress(m, "mcc_ray_shutdown");
    api->load_map     = (pfn_mcc_ray_load_map)GetProcAddress(m, "mcc_ray_load_map");
    api->set_listener = (pfn_mcc_ray_set_listener)GetProcAddress(m, "mcc_ray_set_listener");
    api->update_voice = (pfn_mcc_ray_update_voice)GetProcAddress(m, "mcc_ray_update_voice");
    api->remove_voice = (pfn_mcc_ray_remove_voice)GetProcAddress(m, "mcc_ray_remove_voice");
    api->is_active    = (pfn_mcc_ray_is_active)GetProcAddress(m, "mcc_ray_is_active");
    api->hrtf_active  = (int (__cdecl *)(void))GetProcAddress(m, "mcc_ray_hrtf_active");
    api->hrtf_mix_lr  = (void (__cdecl *)(const float *, int))GetProcAddress(m, "mcc_ray_hrtf_mix_lr");
    api->hrtf_mix_top_refl = (void (__cdecl *)(const float *, int, float, float))GetProcAddress(m, "mcc_ray_hrtf_mix_top_refl");
    api->reverb_push  = (void (__cdecl *)(const float *, int, float))GetProcAddress(m, "mcc_ray_reverb_push");
    api->reverb_pull_quad = (int (__cdecl *)(float *, float *, float *, float *, int))GetProcAddress(m, "mcc_ray_reverb_pull_quad");
    api->get_speaker_mix  = (void (__cdecl *)(MccSpeakerMix *))GetProcAddress(m, "mcc_ray_get_speaker_mix");
    api->update_voice_ex  = (pfn_mcc_ray_update_voice_ex)GetProcAddress(m, "mcc_ray_update_voice_ex");
    if (!api->init || !api->set_listener || !api->update_voice) {
        FreeLibrary(m);
        api->module = NULL;
        return 0;
    }
    return 1;
}
#endif

#ifdef __cplusplus
}
#endif

#endif /* MCC_RAY_AUDIO_H */

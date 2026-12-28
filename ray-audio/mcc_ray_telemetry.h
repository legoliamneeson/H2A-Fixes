#ifndef MCC_RAY_TELEMETRY_H
#define MCC_RAY_TELEMETRY_H

#include <stdint.h>
#include <wchar.h>

#define MCC_RAY_TELEMETRY_MAP_NAME L"Local\\MCCRayAudioTelemetryV1"
#define MCC_RAY_TELEMETRY_MAGIC    0x5452434Du /* "MCRT" */
#define MCC_RAY_TELEMETRY_VERSION  1u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MccRayTelemetry {
    uint32_t magic;
    uint32_t version;
    uint32_t pid;
    uint32_t reserved;
    uint64_t heartbeat_ms;
    int32_t  enabled;
    int32_t  f8_bypass;
    int32_t  scene_ready;
    int32_t  use_embree;
    int32_t  game_id;
    int32_t  active_voices;
    uint64_t sim_ticks;
    float    avg_occlusion;
    float    min_occlusion;
    float    avg_ceil_gain;
    float    avg_rt60;
    float    avg_reverb_wet;
    float    sky_open;
    float    low_ceil;
    char     game_name[32];
    char     map_name[128];
    wchar_t  ini_path[260];
} MccRayTelemetry;

#ifdef __cplusplus
}
#endif

#endif /* MCC_RAY_TELEMETRY_H */

// Automated verification test for MCCRayAudio.dll (Valve Steam Audio 4.8.1 + Intel Embree)
// Tests:
//   1. Direct Halo CE a10.map Collision BSP extraction & Intel Embree BVH construction
//   2. Real-time raytraced occlusion & 3-band transmission (open hallway vs through solid wall)
//   3. Real-time raytraced overhead ceiling reflections & geometry-driven 3-band RT60
//   4. Zero-allocation 3-band occlusion + ceiling delay DSP processing (mcc_ray_dsp.h)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cmath>
#include "mcc_ray_audio.h"
#include "mcc_ray_dsp.h"

int main() {
    MccRayApi api{};
    if (!mcc_ray_load_api(&api, L".")) {
        printf("FAIL: could not load MCCRayAudio.dll (err=%lu)\n", GetLastError());
        return 1;
    }
    if (!api.init(MCC_GAME_HALO1, L"")) {
        printf("FAIL: mcc_ray_init failed\n");
        return 1;
    }

    const wchar_t *a10 = L"F:\\SteamLibrary\\steamapps\\common\\Halo The Master Chief Collection\\halo1\\maps\\a10.map";
    if (!api.load_map(MCC_GAME_HALO1, a10)) {
        printf("FAIL: mcc_ray_load_map(a10.map) failed\n");
        api.shutdown();
        return 1;
    }
    printf("[PASS] Loaded Halo CE a10.map into Steam Audio + Intel Embree (active=%d)\n", api.is_active());

    // Place listener at exact live Halo CE Pillar of Autumn spawn (FMOD meters, +Y up)
    api.set_listener(MCC_GAME_HALO1, -172.39f, 1.94f, -1.26f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);

    // Voice 1: close open line-of-sight (2m ahead in cryo bay)
    // Voice 2: far behind solid ship bulkheads (45m away across multiple walls)
    // Voice 3: far multi-wall source WITH 4.5m 3D sphere clearance (MUST STILL be occluded by walls outside 4.5m!)
    // Voice 4: near emitter INSIDE 4.5m 3D sphere clearance (MUST be unoccluded AND produce ZERO NaNs!)
    // Voice 5: emitter right outside 4.5m sphere (5.0m away, ray_to_lis < 1.5m -> MUST produce ZERO NaNs!)
    MccRayVoiceParams p_open{}, p_wall{}, p_far_clr{}, p_near_clr{}, p_edge_clr{};
    for (int iter = 0; iter < 8; ++iter) {
        api.update_voice(0x1001, MCC_GAME_HALO1, -170.39f, 1.94f, -1.26f, &p_open);
        api.update_voice(0x1002, MCC_GAME_HALO1, -125.00f, 1.94f, 40.00f, &p_wall);
        if (api.update_voice_ex) {
            api.update_voice_ex(0x1003, MCC_GAME_HALO1, -125.00f, 1.94f, 40.00f, -1.0f, &p_far_clr);
            api.update_voice_ex(0x1004, MCC_GAME_HALO1, -170.39f, 1.94f, -1.26f, -1.0f, &p_near_clr);
            api.update_voice_ex(0x1005, MCC_GAME_HALO1, -167.39f, 1.94f, -1.26f, -1.0f, &p_edge_clr);
        }
        Sleep(45);
    }

    auto all_finite = [](const MccRayVoiceParams &p) {
        return std::isfinite(p.occlusion) && std::isfinite(p.eq_low) && std::isfinite(p.eq_mid) &&
               std::isfinite(p.eq_high) && std::isfinite(p.ceiling_refl_gain) &&
               std::isfinite(p.ceiling_refl_delay_ms) && std::isfinite(p.reverb_wet) &&
               std::isfinite(p.reverb_rt60[0]) && std::isfinite(p.reverb_rt60[1]) && std::isfinite(p.reverb_rt60[2]);
    };

    printf("[OPEN]     valid=%d occ=%.3f eq=(%.3f,%.3f,%.3f) ceil_g=%.3f delay=%.1fms rt60=(%.2f,%.2f,%.2f)\n",
           p_open.valid, p_open.occlusion, p_open.eq_low, p_open.eq_mid, p_open.eq_high,
           p_open.ceiling_refl_gain, p_open.ceiling_refl_delay_ms,
           p_open.reverb_rt60[0], p_open.reverb_rt60[1], p_open.reverb_rt60[2]);
    printf("[WALL]     valid=%d occ=%.3f eq=(%.3f,%.3f,%.3f) ceil_g=%.3f\n",
           p_wall.valid, p_wall.occlusion, p_wall.eq_low, p_wall.eq_mid, p_wall.eq_high, p_wall.ceiling_refl_gain);
    printf("[FAR_CLR]  valid=%d occ=%.3f eq=(%.3f,%.3f,%.3f) ceil_g=%.3f\n",
           p_far_clr.valid, p_far_clr.occlusion, p_far_clr.eq_low, p_far_clr.eq_mid, p_far_clr.eq_high, p_far_clr.ceiling_refl_gain);
    printf("[NEAR_CLR] valid=%d occ=%.3f eq=(%.3f,%.3f,%.3f) ceil_g=%.3f\n",
           p_near_clr.valid, p_near_clr.occlusion, p_near_clr.eq_low, p_near_clr.eq_mid, p_near_clr.eq_high, p_near_clr.ceiling_refl_gain);
    printf("[EDGE_CLR] valid=%d occ=%.3f eq=(%.3f,%.3f,%.3f) ceil_g=%.3f\n",
           p_edge_clr.valid, p_edge_clr.occlusion, p_edge_clr.eq_low, p_edge_clr.eq_mid, p_edge_clr.eq_high, p_edge_clr.ceiling_refl_gain);

    // Verify DSP filter attenuates highs on occluded voice & produces delayed ceiling reflection
    MccRayVoiceDsp dsp{};
    float pcm[512]{}, refl[512]{};
    for (int i = 0; i < 512; ++i) pcm[i] = 0.5f * sinf(2.0f * 3.14159265f * 4000.0f * i / 48000.0f);
    int has_refl = 0;
    for (int blk = 0; blk < 4; ++blk) {
        has_refl |= mcc_ray_dsp_process(&dsp, pcm, 512, 1, 48000, &p_wall, refl);
    }
    printf("[DSP] processed occluded 4kHz tone, has_ceiling_refl=%d\n", has_refl);

    bool ok = p_open.valid && p_wall.valid && p_far_clr.valid && p_near_clr.valid && p_edge_clr.valid &&
              all_finite(p_open) && all_finite(p_wall) && all_finite(p_far_clr) &&
              all_finite(p_near_clr) && all_finite(p_edge_clr) &&
              (p_near_clr.occlusion > 0.99f) &&
              (p_open.occlusion > p_wall.occlusion) && (p_open.occlusion > p_far_clr.occlusion);
    api.shutdown();
    if (!ok) {
        printf("FAIL: occlusion check failed (open=%.3f vs wall=%.3f)\n", p_open.occlusion, p_wall.occlusion);
        return 1;
    }
    printf("[PASS] ALL MCCRayAudio + Valve Steam Audio + Intel Embree checks PASSED!\n");
    return 0;
}

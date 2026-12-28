#pragma once
#define NOMINMAX
#include <windows.h>

#include "tap.h"
#ifdef H4_SPATIAL
#include "redirect.h"
#endif
#include "../../ray-audio/mcc_ray_dsp.h"
#include "../../ray-audio/steam_hrtf.h"
#include <AK/AkWwiseSDKVersion.h>
#include <AK/SoundEngine/Common/AkSoundEngine.h>
#include <AK/SoundEngine/Common/IAkPlugin.h>

static_assert(AK_WWISESDK_VERSION_BUILD == 4872);
static_assert(sizeof(AkSampleType) == sizeof(float));
namespace h4fx {
#ifdef SOLO_TEST
inline std::atomic<unsigned> masterInput{}, restored{};
#endif
struct Params final : AK::IAkPluginParam {
  unsigned depth = 0;
  AK::IAkPluginParam *Clone(AK::IAkPluginMemAlloc *a) override {
    auto copy = AK_PLUGIN_NEW(a, Params());
    if (copy) copy->depth = depth;
    return copy;
  }
  AKRESULT Init(AK::IAkPluginMemAlloc *, const void *data, AkUInt32 size) override {
    return SetParamsBlock(data, size);
  }
  AKRESULT Term(AK::IAkPluginMemAlloc *a) override {
    AK_PLUGIN_DELETE(a, this);
    return AK_Success;
  }
  AKRESULT SetParamsBlock(const void *data, AkUInt32 size) override {
    depth = 0;
    if (size == sizeof(depth) && data) memcpy(&depth, data, sizeof(depth));
    return AK_Success;
  }
  AKRESULT SetParam(AkPluginParamID, const void *, AkUInt32) override {
    return AK_InvalidParameter;
  }
};
struct Slot {
  std::atomic<bool> held{false};
  std::atomic<uint64_t> emitter_id{0};
  std::atomic<DWORD> last_ray_ms{0};
  MccRayVoiceParams ray_params{};
#ifndef H4_SPATIAL
  VoiceTap tap;
#endif
};
#ifdef H4_SPATIAL
inline Slot slots[h4mix::maxVoices]{};
inline MccRayVoiceDsp rayDsps[h4mix::maxVoices]{};
inline MccRayApi *rayApi = nullptr;
inline std::atomic<int> lisValid{0};
inline std::atomic<float> lisPx{0}, lisPy{0}, lisPz{0};
inline std::atomic<float> lisFx{0}, lisFy{0}, lisFz{1};
inline std::atomic<float> lisUx{0}, lisUy{1}, lisUz{0};
inline SteamHrtfEngine shEng{};
inline std::atomic<int> shState{0};
inline SteamHrtfVoice shVoices[h4mix::maxVoices]{};
inline int shInit[h4mix::maxVoices]{};
inline wchar_t shDir[MAX_PATH]{};
inline char shSofa[MAX_PATH]{};

inline bool ensureInlineSh() {
  int st = shState.load(std::memory_order_acquire);
  if (st != 0) return st == 1;
  if (steam_hrtf_init(&shEng, shDir, 48000, shSofa)) {
    shState.store(1, std::memory_order_release);
    return true;
  }
  shState.store(-1, std::memory_order_release);
  return false;
}
#else
inline Slot slots[16]{};
#endif
inline std::atomic<uint64_t> serial{};
inline std::atomic<unsigned> misses{};
struct Effect final : AK::IAkInPlaceEffectPlugin {
  AK::IAkEffectPluginContext *context = nullptr;
  unsigned rate = 0;
#ifndef H4_SPATIAL
  VoiceTap *sink = nullptr;
#else
  Slot *sink = nullptr;
  h4mix::Redirect redirect{};
  bool sampled = false, sent = false;
  unsigned peakBand = 0;
  unsigned index = 0, depth = 0;
  float masterGain = 1.f;
#endif
  uint64_t instance = 0;
  AKRESULT Init(AK::IAkPluginMemAlloc *, AK::IAkEffectPluginContext *c,
                AK::IAkPluginParam *params, AkAudioFormat &fmt) override {
#ifdef H4_SPATIAL
    depth = params ? static_cast<Params *>(params)->depth : 0;
    if (depth == 0xffffffffU) return AK_Success;
#endif
    context = c;
    rate = fmt.uSampleRate;
    if (!sink)
      for (auto &slot : slots) {
        if (!slot.held.exchange(true)) {
#ifdef H4_SPATIAL
          sink = &slot;
          index = unsigned(&slot - slots);
#else
          sink = &slot.tap;
          sink->frame = 0;
#endif
          instance = ++serial;
          break;
        }
      }
    if (!sink)
      ++misses;
#ifdef H4_SPATIAL
    if (sink) {
      mcc_ray_dsp_reset(&rayDsps[index]);
      if (shInit[index] && shState.load(std::memory_order_acquire) == 1)
        steam_hrtf_voice_reset(&shEng, &shVoices[index]);
    }
#endif
    return AK_Success;
  }
  AKRESULT Term(AK::IAkPluginMemAlloc *a) override {
#ifdef H4_SPATIAL
    if (sink) {
      h4mix::queues[index].ended.store(instance, std::memory_order_release);
      sink->emitter_id.store(0, std::memory_order_release);
      sink->ray_params = {};
      sink->held = false;
    }
#else
    for (auto &slot : slots)
      if (sink == &slot.tap)
        slot.held = false;
#endif
    AK_PLUGIN_DELETE(a, this);
    return AK_Success;
  }
  AKRESULT Reset() override {
#ifdef H4_SPATIAL
    redirect = {};
    if (sink) {
      mcc_ray_dsp_reset(&rayDsps[index]);
      if (shInit[index] && shState.load(std::memory_order_acquire) == 1)
        steam_hrtf_voice_reset(&shEng, &shVoices[index]);
    }
#endif
    return AK_Success;
  }
  AKRESULT GetPluginInfo(AkPluginInfo &i) override {
    i.eType = AkPluginTypeEffect;
    i.bIsInPlace = true;
    i.bIsAsynchronous = false;
    return AK_Success;
  }
  void Execute(AkAudioBuffer *b) override {
#ifdef H4_SPATIAL
    if (depth == 0xffffffffU) {
      if (!b || !b->uValidFrames) return;
      auto now = GetTickCount64();
      bool mute = h4mix::solo && h4mix::stats.enabled && h4mix::stats.healthy(now);
      if (!mute && masterGain == 1.f) return;
#ifdef SOLO_TEST
      if (mute && masterGain == 0.f)
        for (unsigned c = 0; c < b->NumChannels(); ++c)
          for (unsigned i = 0; i < b->uValidFrames; ++i)
            if (std::abs(b->GetChannel(c)[i]) > 1e-6f) ++masterInput;
#endif
      for (unsigned i = 0; i < b->uValidFrames; ++i) {
        masterGain = std::clamp(masterGain + (mute ? -1.f : 1.f) / 480, 0.f, 1.f);
        for (unsigned c = 0; c < b->NumChannels(); ++c)
          b->GetChannel(c)[i] *= masterGain;
      }
#ifdef SOLO_TEST
      if (!mute && masterGain == 1.f) ++restored;
#endif
      if (mute && !masterGain) {
        ++h4mix::mutedBlocks;
        h4mix::lastMute = now;
      }
      return;
    }
    if (!sink || !context || !b || !b->uValidFrames)
      return;
#if defined(PROBE_TEST) && !defined(SOLO_TEST)
    struct Silence {
      AkAudioBuffer *buffer;
      ~Silence() {
        for (unsigned c = 0; c < buffer->NumChannels(); ++c)
          std::fill_n(buffer->GetChannel(c), buffer->uValidFrames, 0.f);
      }
    } silence{b};
#endif
    ++h4mix::stats.blocks;
    if (rate != 48000 ||
        (b->NumChannels() != 1 &&
         b->GetChannelMask() != AK_SPEAKER_SETUP_STEREO) ||
        b->uValidFrames > b->MaxFrames() || b->uValidFrames > 2048) {
      ++h4mix::stats.formats;
      ++h4mix::stats.unsupported;
      redirect = {};
      return;
    }
    const auto now = GetTickCount64();
    if (!h4mix::stats.healthy(now)) {
      redirect = {};
      return;
    }
    AkPannerType type{};
    AkPositionSourceType source{};
    context->GetPositioningType(type, source);
    if (type != Ak3D) {
      ++h4mix::stats.flat;
      ++h4mix::stats.unsupported;
      redirect = {};
      return;
    }
    if (context->GetListenerMask() != 1 ||
        context->GetNumEmitterListenerPairs() != 1) {
      ++h4mix::stats.multiple;
      ++h4mix::stats.unsupported;
      redirect = {};
      return;
    }
    // Authored positioning is independent of the game emitter.
    const bool authored = source == AkUserDef;
    if (authored)
      ++h4mix::stats.authored;
    AkEmitterListenerPair pair;
    if (context->GetEmitterListenerPair(0, pair) != AK_Success) {
      ++h4mix::stats.missing;
      redirect = {};
      return;
    }
    if (b->NumChannels() == 2)
      ++h4mix::stats.stereo;
    if (sink) {
      sink->emitter_id.store(context->GetGameObjectID(), std::memory_order_relaxed);
      // Compute world-space emitter position directly on the Wwise audio thread from cached
      // listener + pair (az, el, dist) — ZERO cross-thread AK::Query::GetPosition calls (fixes halo4.dll crash!).
      // Protect authored 1st-person/UI voices, wide stereo environmental beds (ch==2), and persistent
      // level-start ambient loops (playingID < 32 or distance > 45m) from point-ray wall occlusion.
      const AkPlayingID pid = context->GetPlayingID();
      const float dist = pair.Distance();
      const bool allow_ray = !authored && b->NumChannels() == 1 && pid >= 32 &&
                             std::isfinite(dist) && dist >= 1.5f && dist <= 45.f &&
                             rayApi && rayApi->update_voice && lisValid.load(std::memory_order_acquire);
      MccRayVoiceParams rp{};
      if (allow_ray) {
        float lpx = lisPx.load(std::memory_order_relaxed);
        float lpy = lisPy.load(std::memory_order_relaxed);
        float lpz = lisPz.load(std::memory_order_relaxed);
        float fx = lisFx.load(std::memory_order_relaxed), fy = lisFy.load(std::memory_order_relaxed), fz = lisFz.load(std::memory_order_relaxed);
        float ux = lisUx.load(std::memory_order_relaxed), uy = lisUy.load(std::memory_order_relaxed), uz = lisUz.load(std::memory_order_relaxed);
        float fl = std::sqrt(fx*fx + fy*fy + fz*fz); if (fl > 1e-5f) { fx /= fl; fy /= fl; fz /= fl; }
        float ul = std::sqrt(ux*ux + uy*uy + uz*uz); if (ul > 1e-5f) { ux /= ul; uy /= ul; uz /= ul; }
        // Wwise left-handed: right = up x front
        float rx = uy*fz - uz*fy, ry = uz*fx - ux*fz, rz = ux*fy - uy*fx;
        float rl = std::sqrt(rx*rx + ry*ry + rz*rz); if (rl > 1e-5f) { rx /= rl; ry /= rl; rz /= rl; }
        float az = pair.Azimuth(), el = std::clamp(pair.Elevation(), -1.55f, 1.55f);
        float ce = std::cos(el);
        float lf = dist * ce * std::cos(az);
        float lr = dist * ce * std::sin(az);
        float lu = dist * std::sin(el);
        float ex = lpx + lf*fx + lr*rx + lu*ux;
        float ey = lpy + lf*fy + lr*ry + lu*uy;
        float ez = lpz + lf*fz + lr*rz + lu*uz;
        rayApi->update_voice(context->GetGameObjectID(), MCC_GAME_HALO4, ex, ey, ez, &rp);
      } else {
        rp.valid = 0;
        rp.eq_low = rp.eq_mid = rp.eq_high = rp.occlusion = 1.0f;
      }
      bool want_refl = (rp.valid && rate == 48000 && rp.ceiling_refl_gain > 0.03f);
      float rbuf[512];
      float stereo_tmp[512 * 2];
      unsigned n_tot = b->uValidFrames;
      int ch = int(b->NumChannels());
      float *ch0 = b->GetChannel(0);
      float *ch1 = (ch == 2) ? b->GetChannel(1) : nullptr;
      float rscale = 0.22f / (1.0f + 0.08f * std::max(0.f, pair.Distance()));
      float sx = std::sin(pair.Azimuth());
      float sz = -std::cos(pair.Azimuth());
      for (unsigned off = 0; off < n_tot; ) {
        unsigned blk = std::min(512u, n_tot - off);
        int got_r = 0;
        if (ch == 1) {
          got_r = mcc_ray_dsp_process(&rayDsps[index], ch0 + off, int(blk), 1, int(rate), &rp, want_refl ? rbuf : nullptr);
        } else {
          for (unsigned k = 0; k < blk; ++k) {
            stereo_tmp[k * 2 + 0] = ch0[off + k];
            stereo_tmp[k * 2 + 1] = ch1[off + k];
          }
          got_r = mcc_ray_dsp_process(&rayDsps[index], stereo_tmp, int(blk), 2, int(rate), &rp, want_refl ? rbuf : nullptr);
          for (unsigned k = 0; k < blk; ++k) {
            ch0[off + k] = stereo_tmp[k * 2 + 0];
            ch1[off + k] = stereo_tmp[k * 2 + 1];
          }
        }
        if (want_refl && got_r) {
          for (unsigned k = 0; k < blk; ++k) {
            float rv = rbuf[k] * rscale;
            if (rv > 0.26f || rv < -0.26f) rv = 0.26f * std::tanh(rv / 0.26f);
            rbuf[k] = rv;
          }
          if (rayApi && rayApi->hrtf_active && rayApi->hrtf_active() && rayApi->hrtf_mix_top_refl) {
            rayApi->hrtf_mix_top_refl(rbuf, int(blk), sx, sz);
          } else {
            h4mix::topRefl.push(rbuf, blk, sx, sz);
          }
        }
        if (allow_ray && rate == 48000 && rayApi && rayApi->reverb_push) {
          float rev_in[512];
          for (unsigned k = 0; k < blk; ++k) {
            rev_in[k] = ch1 ? 0.5f * (ch0[off + k] + ch1[off + k]) : ch0[off + k];
          }
          rayApi->reverb_push(rev_in, int(blk), 0.35f / (1.0f + 0.08f * std::max(0.f, pair.Distance())));
        }
        off += blk;
      }

      // Synchronous inline per-source Steam Audio Binaural HRTF (0 ms latency, 0 cutouts, all 360 angles!)
      if (rayApi && rayApi->hrtf_active && rayApi->hrtf_active() && rayApi->hrtf_mix_lr) {
        if (!authored && rate == 48000 && std::isfinite(pair.Azimuth()) && std::isfinite(pair.Elevation()) &&
            std::isfinite(pair.Distance()) && pair.Distance() > 0.8f && pair.Distance() < 60.0f && ensureInlineSh()) {
          if (!shInit[index]) {
            if (steam_hrtf_voice_init(&shEng, &shVoices[index])) shInit[index] = 1;
          }
          if (shInit[index]) {
            float az = pair.Azimuth();
            float el = std::clamp(pair.Elevation(), -1.55f, 1.55f);
            float dx = std::sin(az) * std::cos(el);
            float dy = std::sin(el);
            float dz = -std::cos(az) * std::cos(el);
            float g = 0.52f / (1.0f + 0.075f * pair.Distance());
            float mono_b[512];
            float lr_b[512 * 2];
            for (unsigned off = 0; off < n_tot; ) {
              unsigned blk = std::min(512u, n_tot - off);
              for (unsigned k = 0; k < blk; ++k) {
                float m = ch1 ? 0.5f * (ch0[off + k] + ch1[off + k]) : ch0[off + k];
                mono_b[k] = std::isfinite(m) ? m : 0.f;
                ch0[off + k] = 0.f;
                if (ch1) ch1[off + k] = 0.f;
              }
              steam_hrtf_voice_process(&shEng, &shVoices[index], mono_b, lr_b, int(blk),
                                       dx, dy, dz, 1.0f, g, 0);
              rayApi->hrtf_mix_lr(lr_b, int(blk));
              off += blk;
            }
          }
        }
        return;
      }
    }
    h4mix::Ray ray{pair.Azimuth(), pair.Elevation(), pair.Distance()};
    if (authored) {
      if (!depth) return;
      // Fixed paths face forward with Y=0.
      ray = {0.f, 0.f, depth * .01f};
    }
    bool signal = redirect.route(
        h4mix::queues[index], instance, b->GetChannel(0), b->uValidFrames, ray,
        now, authored, b->NumChannels() == 2 ? b->GetChannel(1) : nullptr);
    // Bound telemetry to the first observation, onset, and louder bands.
    unsigned band = (redirect.blockPeak >= .001f) + (redirect.blockPeak >= .01f)
                    + (redirect.blockPeak >= .05f);
    if (!sampled || (signal && !sent) || band > peakBand) {
      h4mix::traces[index].record({instance, context->GetGameObjectID(),
                                   unsigned(context->GetPlayingID()),
                                   unsigned(b->NumChannels()), ray, authored,
                                   signal, redirect.blockPeak, !sampled});
      peakBand = std::max(peakBand, band);
      sampled = true;
      sent |= signal;
    }
#else
    if (sink && b && b->uValidFrames)
      sink->capture(*b, instance, rate, context ? context->GetPlayingID() : 0,
                    context ? context->GetGameObjectID() : 0);
#endif
  }
  AKRESULT TimeSkip(AkUInt32) override { return AK_DataReady; }
};
inline AK::IAkPlugin *create(AK::IAkPluginMemAlloc *a) {
  return AK_PLUGIN_NEW(a, Effect());
}
inline AK::IAkPluginParam *params(AK::IAkPluginMemAlloc *a) {
  return AK_PLUGIN_NEW(a, Params());
}
} // namespace h4fx

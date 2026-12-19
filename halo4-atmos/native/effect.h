#pragma once
#define NOMINMAX
#include <windows.h>

#include "tap.h"
#ifdef H4_SPATIAL
#include "redirect.h"
#endif
#include "../../ray-audio/mcc_ray_audio.h"

struct H4RayEq {
  float lp1[2]{}, lp2[2]{};
  float glo = 1.f, gmi = 1.f, ghi = 1.f;
  void process(float *pcm, unsigned n, int ch, const MccRayVoiceParams &p) {
    if (!p.valid) return;
    if (std::abs(glo - 1.f) < 0.002f && std::abs(gmi - 1.f) < 0.002f && std::abs(ghi - 1.f) < 0.002f &&
        std::abs(p.eq_low - 1.f) < 0.002f && std::abs(p.eq_mid - 1.f) < 0.002f && std::abs(p.eq_high - 1.f) < 0.002f)
      return;
    constexpr float a1 = 0.06335f, a2 = 0.3675f, slew = 0.0007f;
    float l1 = lp1[ch], l2 = lp2[ch];
    for (unsigned i = 0; i < n; ++i) {
      glo += (p.eq_low - glo) * slew;
      gmi += (p.eq_mid - gmi) * slew;
      ghi += (p.eq_high - ghi) * slew;
      float x = pcm[i];
      l1 += a1 * (x - l1);
      l2 += a2 * (x - l2);
      pcm[i] = l1 * glo + (l2 - l1) * gmi + (x - l2) * ghi;
    }
    lp1[ch] = l1; lp2[ch] = l2;
  }
};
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
  MccRayVoiceParams ray_params{};
#ifndef H4_SPATIAL
  VoiceTap tap;
#endif
};
#ifdef H4_SPATIAL
inline Slot slots[h4mix::maxVoices]{};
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
  H4RayEq ray_eq{};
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
      if (sink->ray_params.valid) {
        ray_eq.process(b->GetChannel(0), b->uValidFrames, 0, sink->ray_params);
        if (b->NumChannels() == 2) {
          ray_eq.process(b->GetChannel(1), b->uValidFrames, 1, sink->ray_params);
        }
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

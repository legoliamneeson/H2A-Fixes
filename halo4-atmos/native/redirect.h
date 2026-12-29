#pragma once
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "../../ray-audio/mcc_ray_dsp.h"
namespace h4mix {
inline constexpr unsigned maxVoices = 128;
struct Metrics {
  std::atomic<unsigned> stereo{}, stereoSent{};
  std::atomic<unsigned> authored{}, authoredSent{}, flat{}, multiple{},
      missing{}, low{}, farAway{}, attack{}, formats{};
  std::atomic<unsigned> blocks{}, unsupported{}, positioned{}, routed{},
      nonzero{}, fallback{}, stale{}, underruns{}, tails{}, resumed{}, late{}, total{}, summit{}, objects{},
      above{}, peak{}, peakUp{}, capacity{}, bed{}, restarts{};
  std::atomic<ULONGLONG> output{}, present{}, retry{}, fadeUntil{};
  std::atomic<bool> enabled{true}, strong{false}, running{}, steamHrtf{false};
  std::atomic<HRESULT> status{S_FALSE};
  std::atomic<unsigned> generation{};
  bool healthy(ULONGLONG now) const {
    auto time = output.load();
    return (enabled || now < fadeUntil.load()) && status == S_OK && time && time + 55 >= now &&
           present.load() + 300 >= now;
  }
};
inline Metrics stats;
inline std::atomic<bool> solo{};
inline std::atomic<unsigned> mutedBlocks{}, topBlocks{};
inline std::atomic<ULONGLONG> lastMute{};
struct Ray {
  float azimuth, elevation, distance;
};
struct Observation {
  uint64_t instance, emitter;
  unsigned playing, channels;
  Ray ray;
  bool authored, signal;
  float peak;
  bool first;
};
// Per-effect producer. Resolve event IDs only from the presentation thread.
struct Trace {
  std::atomic<unsigned> head{}, tail{};
  Observation rows[8]{};
  void record(Observation obs) {
    auto h = head.load(std::memory_order_relaxed);
    if (h - tail.load() >= 8)
      return;
    rows[h % 8] = obs;
    head.store(h + 1, std::memory_order_release);
  }
};
inline Trace traces[maxVoices]{};
struct Packet {
  uint64_t instance;
  ULONGLONG time;
  unsigned count;
  Ray ray;
  float samples[2048];
};
struct Queue {
  Packet data[6];
  std::atomic<uint64_t> ended{};
  std::atomic<unsigned> head{}, tail{};
  unsigned cursor = 0;
};
inline Queue queues[maxVoices]{};
struct TopReflAcc {
  static constexpr unsigned kCap = 8192;
  static constexpr unsigned kMask = kCap - 1;
  float acc[kCap * 4]{};
  LONG rd = 0, wr = 0;
  CRITICAL_SECTION cs{};
  TopReflAcc() { InitializeCriticalSection(&cs); }
  ~TopReflAcc() { DeleteCriticalSection(&cs); }
  void push(const float *mono, unsigned frames, float sx, float sz) {
    if (!mono || !frames) return;
    float hlen = std::hypot(sx, sz);
    float nx = (hlen > 1e-4f) ? (sx / hlen) : 0.f;
    float nz = (hlen > 1e-4f) ? (sz / hlen) : -1.f;
    float r = std::clamp(0.5f + 0.5f * nx, 0.f, 1.f);
    float f = std::clamp(0.5f - 0.5f * nz, 0.f, 1.f);
    float g0 = std::sqrt((1.f - r) * f);
    float g1 = std::sqrt(r * f);
    float g2 = std::sqrt((1.f - r) * (1.f - f));
    float g3 = std::sqrt(r * (1.f - f));
    if (!TryEnterCriticalSection(&cs)) return;
    LONG base_wr = rd + 960;
    if (wr < base_wr) wr = base_wr;
    LONG w = base_wr;
    for (unsigned i = 0; i < frames; ++i) {
      unsigned idx = unsigned((w + LONG(i)) & kMask) * 4;
      float s = mono[i] * 0.70f;
      acc[idx + 0] += s * g0;
      acc[idx + 1] += s * g1;
      acc[idx + 2] += s * g2;
      acc[idx + 3] += s * g3;
    }
    if (w + LONG(frames) > wr) wr = w + LONG(frames);
    LeaveCriticalSection(&cs);
  }
  bool pull(float *t0, float *t1, float *t2, float *t3, unsigned frames) {
    if (!frames || !t0 || !t1 || !t2 || !t3) return false;
    bool has_sig = false;
    EnterCriticalSection(&cs);
    LONG avail = wr - rd;
    if (avail > 0) {
      unsigned n = std::min(unsigned(avail), frames);
      for (unsigned i = 0; i < n; ++i) {
        unsigned idx = unsigned((rd + LONG(i)) & kMask) * 4;
        float v0 = acc[idx + 0], v1 = acc[idx + 1], v2 = acc[idx + 2], v3 = acc[idx + 3];
        acc[idx + 0] = acc[idx + 1] = acc[idx + 2] = acc[idx + 3] = 0.f;
        t0[i] = v0; t1[i] = v1; t2[i] = v2; t3[i] = v3;
        if (std::abs(v0) > 1e-5f || std::abs(v1) > 1e-5f || std::abs(v2) > 1e-5f || std::abs(v3) > 1e-5f)
          has_sig = true;
      }
      for (unsigned i = n; i < frames; ++i) t0[i] = t1[i] = t2[i] = t3[i] = 0.f;
      rd += LONG(n);
    } else {
      std::fill_n(t0, frames, 0.f);
      std::fill_n(t1, frames, 0.f);
      std::fill_n(t2, frames, 0.f);
      std::fill_n(t3, frames, 0.f);
    }
    LeaveCriticalSection(&cs);
    return has_sig;
  }
};
inline TopReflAcc topRefl{};
inline int (__cdecl *reverbPull)(float *, float *, float *, float *, int) = nullptr;
inline void (__cdecl *mixGet)(void *) = nullptr;
struct Redirect {
  float mix = 0, level = 0, blockPeak = 0;
  Ray last{};
  bool first = true;
  // The dry path is changed only after reserving space for this same block.
  bool route(Queue &q, uint64_t instance, float *pcm, unsigned n,
             const Ray &ray, ULONGLONG now, bool authored = false,
             float *right = nullptr, float nodeGain = 1.f,
             float nodeMaxDist = 40.f) {
    blockPeak = 0;
    auto w = q.head.load(std::memory_order_relaxed);
    if (!stats.healthy(now) || w - q.tail.load() >= 3 || !n || n > 2048) {
      if (mix > 0)
        ++stats.fallback;
      mix = level = 0;
      return false;
    }
    bool onset = first;
    first = false;
    const bool strong = stats.strong.load();
    float target = 0;
    if (std::isfinite(ray.elevation) && std::isfinite(ray.azimuth) &&
        std::isfinite(ray.distance) && std::abs(ray.azimuth) <= 3.15f &&
        std::abs(ray.elevation) <= 1.58f && ray.distance > .35f) {
      ++stats.positioned;
      const bool isSh = stats.steamHrtf.load() && !authored;
      if (ray.elevation <= .07f)
        ++stats.low;
      const float effRange = std::clamp(nodeMaxDist, 5.f, 40.f);
      if (ray.distance >= effRange)
        ++stats.farAway;
      const float rangeGain =
          std::clamp((effRange - ray.distance) / std::max(3.f, effRange * 0.45f), 0.f, 1.f);
      if (isSh) {
        const float nearFade = std::clamp((ray.distance - .8f) / 1.0f, 0.f, 1.f);
        // Keep ear-level pre-fader impacts/physics balanced with vanilla (0.30) while elevated cues stay crisp (0.58)
        const float up = std::clamp((ray.elevation - .07f) / .35f, 0.f, 1.f);
        const float base = 0.30f + 0.28f * up * up * (3 - 2 * up);
        target = base * nearFade * nearFade * (3 - 2 * nearFade) * rangeGain;
      } else {
        const float up = std::clamp((ray.elevation - .20f) / (strong ? .36f : .48f), 0.f, 1.f);
        target = (authored ? .28f : .72f) * up * up * (3 - 2 * up) * rangeGain;
      }
      if (target > 0)
        last = ray;
    }
    if (!stats.enabled)
      target = 0;
    if (!target && !mix)
      return false;
    auto &p = q.data[w % 6];
    p.instance = instance;
    p.time = now;
    p.count = n;
    p.ray = last;
    // Pre-fader PCM lacks the Wwise bus and distance gains. Scale by the node's
    // Wwise HIRC authored attenuation (nodeGain) and keep overhead headroom
    // calibrated to match Halo CE & Halo 2 without overpowering the ear-level mix!
    const float gScale = std::clamp(nodeGain, 0.04f, 1.f);
    float gain = (strong ? .32f / (1 + .075f * last.distance)
                         : .21f / (1 + .095f * last.distance)) * gScale;
    if (stats.steamHrtf.load() && last.elevation <= .07f) {
      gain = (.26f / (1 + .095f * last.distance)) * std::clamp(std::sqrt(gScale), 0.35f, 1.f);
    }
    // A new effect has no previous routing state. Preserve its attack, but
    // continue smoothing movement between successive blocks of the same sound.
    if (onset && target > 0) {
      mix = target;
      level = gain;
      ++stats.attack;
    }
    float peak = 0;
    for (unsigned i = 0; i < n; ++i) {
      // Smooth sustained motion over roughly 100 ms at 48 kHz.
      mix += (target - mix) * .00065f;
      if (std::abs(target - mix) < .0001f)
        mix = target;
      level += (gain - level) * .00065f;
      float sample = right ? (pcm[i] + right[i]) * .5f : pcm[i];
      float sent = std::isfinite(sample) ? sample * mix : 0;
      p.samples[i] = mcc_soft_clip(sent * level, 0.16f, 0.22f);
      peak = std::max(peak, std::abs(p.samples[i]));
      const bool pullDry = !stats.steamHrtf.load() || (last.elevation > .07f);
      if (pullDry) {
        pcm[i] -= sent;
        if (right)
          right[i] -= sent;
      }
    }
    q.head.store(w + 1, std::memory_order_release);
    ++stats.routed;
    if (right && peak > 1e-6f)
      ++stats.stereoSent;
    if (authored && target > 0 && peak > 1e-6f)
      ++stats.authoredSent;
    if (peak > 1e-6f)
      ++stats.nonzero;
    blockPeak = peak;
    return peak > 1e-6f;
  }
};
} // namespace h4mix

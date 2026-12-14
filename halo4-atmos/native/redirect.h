#pragma once
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdint>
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
  std::atomic<bool> enabled{true}, strong{true}, running{};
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
struct Redirect {
  float mix = 0, level = 0, blockPeak = 0;
  Ray last{};
  bool first = true;
  // The dry path is changed only after reserving space for this same block.
  bool route(Queue &q, uint64_t instance, float *pcm, unsigned n,
             const Ray &ray, ULONGLONG now, bool authored = false,
             float *right = nullptr) {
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
      // Elevation is listener-relative, in radians. Keep ear-level sounds dry.
      if (ray.elevation <= .07f)
        ++stats.low;
      if (ray.distance >= 40)
        ++stats.farAway;
      const float up = std::clamp((ray.elevation - .07f) / (strong ? .18f : .40f), 0.f, 1.f);
      const float rangeGain =
          std::clamp((40.f - ray.distance) / 20.f, 0.f, 1.f);
      target = (authored ? .28f : .68f) * up * up * (3 - 2 * up) * rangeGain;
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
    // Pre-fader PCM lacks the Wwise bus and distance gains. Bound the wet
    // level.
    float gain = strong ? .48f / (1 + .065f * last.distance)
                        : .29f / (1 + .09f * last.distance);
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
      p.samples[i] = std::clamp(sent * level, -.25f, .25f);
      peak = std::max(peak, std::abs(p.samples[i]));
      pcm[i] -= sent;
      if (right)
        right[i] -= sent;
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

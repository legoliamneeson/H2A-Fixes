#pragma once
#include "../shared/stream.h"
#include "redirect.h"
namespace h4mix {
struct H4SpeakerMix {
  float dyn_gain = 1.f;
  float height_gain = 1.f;
  float bed_gain = 1.f;
  float directionality = 1.f;
  float elevation_lift = 1.f;
  float turn_smooth_ms = 28.f;
};
// Keep the voice send unchanged. On Home Theater, apply gentle elevation lift
// for up-firing drivers; on Dolby Atmos for Headphones, preserve natural angles.
inline float renderElevation(float radians, bool strong, bool headphones = false, float lift_mult = 1.f) {
  if (headphones)
    return std::clamp(radians * lift_mult, -1.55f, 1.55f);
  return std::clamp((strong ? 1.95f : 1.65f) * radians * lift_mult, 0.f, 1.55f);
}
inline float audio[maxVoices][2048];
struct Reader {
  struct Track {
    uint64_t id;
    float az, el;
    mcc::Point position;
    bool partial;
    uint64_t primed, partialAt;
  };
  Track tracks[maxVoices]{};
  bool headphones = false;
  int pull(mcc::Voice *voices, unsigned frames, ULONGLONG now) {
    if (!frames || frames > 2048)
      throw E_INVALIDARG;
    H4SpeakerMix smix{};
    smix.turn_smooth_ms = headphones ? 22.f : 28.f;
    if (mixGet) mixGet(&smix);
    int count = 0;
    for (unsigned i = 0; i < maxVoices; ++i) {
      auto &q = queues[i];
      auto &t = tracks[i];
      auto dst = audio[i];
      unsigned filled = 0;
      const bool ended = t.partial && q.ended.load() >= t.id;
      unsigned stop = q.head.load(std::memory_order_acquire);
      unsigned r = q.tail.load(std::memory_order_relaxed);
      uint64_t id = 0;
      // A short final packet is normal. Resolve it only when the next
      // packet or Wwise effect termination establishes what happened.
      if (t.partial && (r != stop ? q.data[r % 6].instance != t.id
                                  : ended)) {
        ++stats.tails;
        t.partial = false;
      }
      while (r != stop && filled < frames) {
        auto &p = q.data[r % 6];
        if (p.time + 85 < now || (!stats.enabled && now >= stats.fadeUntil.load())) {
          if (stats.enabled)
            ++stats.stale;
          q.cursor = 0;
          q.tail.store(++r, std::memory_order_release);
          continue;
        }
        if (id && id != p.instance)
          break;
        // Give a new stream one Windows quantum of headroom. Avoid a second
        // delay for already queued blocks and never wait on the audio thread.
        if (!filled && r + 1 == stop && !q.cursor &&
            t.id != p.instance && t.primed != p.instance) {
          t.primed = p.instance;
          break;
        }
        t.primed = 0;
        id = p.instance;
        const float e = renderElevation(p.ray.elevation, stats.strong.load(), headphones, smix.elevation_lift);
        const auto angle = p.ray.azimuth;
        if (t.id != id) {
          t = {id, angle, e, {std::sin(angle) * std::cos(e), std::sin(e), -std::cos(angle) * std::cos(e)}, false};
        } else {
          // Live TurnSmoothingMs spherical smoothing — never cuts through the head on fast turns!
          float tau_samp = std::max(480.f, smix.turn_smooth_ms * 48.f);
          float blend = 1.f - std::exp(-float(frames) / tau_samp);
          float d_az = std::remainder(angle - t.az, 6.283185307f);
          t.az += d_az * blend;
          t.el += (e - t.el) * blend;
          t.position = {std::sin(t.az) * std::cos(t.el), std::sin(t.el), -std::cos(t.az) * std::cos(t.el)};
        }
        auto n = std::min(frames - filled, p.count - q.cursor);
        for (unsigned k = 0; k < n; ++k) {
          float s = p.samples[q.cursor + k] * smix.dyn_gain;
          if (s > 0.86f)       s = 0.86f + 0.11f * std::tanh((s - 0.86f) / 0.11f);
          else if (s < -0.86f) s = -0.86f + 0.11f * std::tanh((s + 0.86f) / 0.11f);
          dst[filled + k] = s;
        }
        filled += n;
        q.cursor += n;
        if (q.cursor == p.count) {
          q.cursor = 0;
          q.tail.store(++r, std::memory_order_release);
          // Pick up a packet published while copying this quantum.
          if (r == stop && filled < frames)
            stop = q.head.load(std::memory_order_acquire);
        }
      }
      if (!filled)
        continue;
      if (t.partial) {
        if (now - t.partialAt <= 50)
          ++stats.resumed;
        else
          ++stats.late;
        unsigned fade = std::min(filled, 64u);
        for (unsigned k = 0; k < fade; k++)
          dst[k] *= float(k) / fade;
      }
      t.partial = filled < frames;
      if (t.partial) {
        unsigned fade = std::min(filled, 64u);
        for (unsigned k = 0; k < fade; k++)
          dst[filled - 1 - k] *= float(k) / fade;
        std::fill(dst + filled, dst + frames, 0.f);
        t.partialAt = now;
        ++stats.underruns;
      }
      voices[count++] = {id, dst, t.position};
    }
    return count;
  }
};
inline void flush() {
  for (auto &q : queues) {
    q.cursor = 0;
    q.tail.store(q.head.load());
  }
}
inline void render(unsigned generation) {
  mcc::Stream stream;
  stats.capacity = stream.limit;
  if (!stream.limit)
    throw HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
  Reader reader;
  reader.headphones = stream.endpoint.headphones;
  stats.steamHrtf = stream.endpoint.steamHrtf;
  stats.status = S_OK;
  while (stats.present.load() + 1500 > GetTickCount64() &&
         stats.generation == generation) {
    unsigned received = 0;
    stream.render([&](mcc::Voice *v, UINT32 n) {
      stream.topOnly = solo && stats.enabled && lastMute.load() + 100 >= GetTickCount64();
      received = reader.pull(v, n, GetTickCount64());
      return int(received);
    }, [](float *t0, float *t1, float *t2, float *t3, UINT32 n) {
      bool a = topRefl.pull(t0, t1, t2, t3, n);
      H4SpeakerMix smix{};
      if (mixGet) mixGet(&smix);
      bool hasRev = false;
      if (reverbPull && n <= 2048) {
        static float rq[4][2048];
        if (reverbPull(rq[0], rq[1], rq[2], rq[3], int(n))) {
          for (UINT32 k = 0; k < n; ++k) {
            t0[k] = (t0[k] + rq[0][k]) * smix.height_gain;
            t1[k] = (t1[k] + rq[1][k]) * smix.height_gain;
            t2[k] = (t2[k] + rq[2][k]) * smix.height_gain;
            t3[k] = (t3[k] + rq[3][k]) * smix.height_gain;
          }
          a = true;
          hasRev = true;
        }
      }
      if (!hasRev && a && smix.height_gain != 1.f) {
        for (UINT32 k = 0; k < n; ++k) {
          t0[k] *= smix.height_gain; t1[k] *= smix.height_gain;
          t2[k] *= smix.height_gain; t3[k] *= smix.height_gain;
        }
      }
      return a;
    });
    if (stream.topOnly && stream.topSignal) ++topBlocks;
    if (!stream.topOnly && received > unsigned(stream.active))
      ++stats.bed;
    stats.objects = stream.submitted;
    stats.above = stream.above;
    if (stream.submitted) {
      ++stats.total;
      if (stream.submitted > stats.peak)
        stats.peak = stream.submitted;
    }
    if (stream.above) {
      ++stats.summit;
      if (stream.above > stats.peakUp)
        stats.peakUp = stream.above;
    }
    stats.output = GetTickCount64();
  }
}
inline DWORD WINAPI worker(void *) {
  auto init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  try {
    check(init);
    render(stats.generation.load());
    stats.status = S_FALSE;
  } catch (HRESULT hr) {
    stats.status = hr;
    stats.retry = GetTickCount64() + 5000;
  } catch (...) {
    stats.status = E_FAIL;
    stats.retry = GetTickCount64() + 5000;
  }
  stats.output = 0;
  stats.objects = 0;
  stats.above = 0;
  flush();
  if (SUCCEEDED(init))
    CoUninitialize();
  stats.running = false;
  return 0;
}
inline void start(ULONGLONG now) {
  stats.present = now;
  if (now < stats.retry || stats.running.exchange(true))
    return;
  ++stats.restarts;
  HANDLE thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
  if (thread)
    CloseHandle(thread);
  else {
    stats.status = E_FAIL;
    stats.running = false;
    stats.retry = now + 5000;
  }
}
} // namespace h4mix

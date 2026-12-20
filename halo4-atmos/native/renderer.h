#pragma once
#include "../shared/stream.h"
#include "redirect.h"
namespace h4mix {
// Keep the voice send unchanged. On Home Theater, apply gentle elevation lift
// for up-firing drivers; on Dolby Atmos for Headphones, preserve natural angles.
inline float renderElevation(float radians, bool strong, bool headphones = false) {
  if (headphones)
    return std::clamp(radians, -1.55f, 1.55f);
  return std::clamp((strong ? 1.95f : 1.65f) * radians, 0.f, 1.55f);
}
inline float audio[maxVoices][2048];
struct Reader {
  struct Track {
    uint64_t id;
    mcc::Point position;
    bool partial;
    uint64_t primed, partialAt;
  };
  Track tracks[maxVoices]{};
  bool headphones = false;
  int pull(mcc::Voice *voices, unsigned frames, ULONGLONG now) {
    if (!frames || frames > 2048)
      throw E_INVALIDARG;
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
        const float e = renderElevation(p.ray.elevation, stats.strong.load(), headphones);
        const auto angle = p.ray.azimuth;
        mcc::Point target{std::sin(angle) * std::cos(e), std::sin(e),
                          -std::cos(angle) * std::cos(e)};
        if (t.id != id)
          t = {id, target, false};
        else {
          float blend = 1 - std::exp(-float(frames) / (headphones ? 1200.f : 3800.f));
          t.position.x += (target.x - t.position.x) * blend;
          t.position.y += (target.y - t.position.y) * blend;
          t.position.z += (target.z - t.position.z) * blend;
        }
        auto n = std::min(frames - filled, p.count - q.cursor);
        std::copy_n(p.samples + q.cursor, n, dst + filled);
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
      return topRefl.pull(t0, t1, t2, t3, n);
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

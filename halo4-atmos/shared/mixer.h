#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace mcc {
using Id = uint64_t;
// Mono float PCM with gain/attenuation already applied. Coordinates in metres,
// listener relative, +X right, +Y up, -Z forward. Zero ID means unused.
struct Point {
  float x, y, z;
};
struct Voice {
  Id id;
  const float *pcm;
  Point p;
  bool dialogue = false;
};
struct Output {
  float *bed[12]{};
  float *objects[128]{};
  Point position[128]{};
  Id owner[128]{};
};
struct Mixer {
  struct State {
    Id id{};
    Point last{};
    float pan[12]{};
    float blend{};
  };
  State state[128]{};
  Id slots[128]{};
  // Call on one audio thread, 48 kHz. Output buffers are overwritten.
  bool mix(const Voice *voices, int count, int frames, int capacity,
           Output &out) {
    if (count < 0 || count > 128 || capacity < 0 || capacity > 128 ||
        frames <= 0 || (!voices && count))
      return false;
    for (int i = 0; i < count; i++) {
      auto &v = voices[i];
      if (!v.id || !v.pcm || !std::isfinite(v.p.x + v.p.y + v.p.z))
        return false;
      for (int j = 0; j < i; j++)
        if (voices[j].id == v.id)
          return false;
    }
    for (auto p : out.bed)
      if (!p)
        return false;
    for (int j = 0; j < capacity; j++)
      if (!out.objects[j])
        return false;
    for (auto p : out.bed)
      std::fill_n(p, frames, 0.f);
    for (int j = 0; j < 128; j++) {
      out.position[j] = {0, 0, -1};
      out.owner[j] = 0;
      if (j < capacity)
        std::fill_n(out.objects[j], frames, 0.f);
      else
        slots[j] = 0;
    }
    auto find = [&](Id id) {
      for (int i = 0; i < count; i++)
        if (voices[i].id == id)
          return i;
      return -1;
    };
    for (auto &s : state)
      if (s.id && find(s.id) < 0)
        s = {};
    int slot[128];
    std::fill_n(slot, 128, -1);
    for (int j = 0; j < capacity; j++)
      if (slots[j]) {
        int i = find(slots[j]);
        if (i < 0 || voices[i].dialogue)
          slots[j] = 0;
        else
          slot[i] = j;
      }
    State *current[128]{};
    float scores[128]{};
    int order[128]{}, eligible = 0;
    for (int i = 0; i < count; i++) {
      auto &v = voices[i];
      for (auto &s : state)
        if (s.id == v.id) {
          current[i] = &s;
          break;
        }
      if (!current[i])
        for (auto &s : state)
          if (!s.id) {
            s.id = v.id;
            s.last = v.p;
            current[i] = &s;
            break;
          }
      auto &s = *current[i];
      if (slot[i] < 0)
        s.blend = 0;
      if (v.dialogue)
        continue;
      float peak = 0;
      for (int k = 0; k < frames; k++)
        peak = std::max(peak, std::abs(v.pcm[k]));
      auto p = v.p;
      float d = std::hypot(p.x, p.y, p.z);
      float motion = std::hypot(p.x - s.last.x, p.y - s.last.y, p.z - s.last.z);
      scores[i] = peak *
                  (1 + 2 * std::max(0.f, p.y) / std::max(.01f, d) +
                   std::min(1.f, motion)) /
                  (1 + .05f * d) * (slot[i] >= 0 ? 1.2f : 1.f);
      order[eligible++] = i;
    }
    std::sort(order, order + eligible, [&](int a, int b) {
      return scores[a] == scores[b] ? voices[a].id < voices[b].id
                                    : scores[a] > scores[b];
    });
    bool selected[128]{};
    for (int r = 0; r < std::min(eligible, capacity); r++) {
      int i = order[r];
      selected[i] = true;
      if (slot[i] < 0)
        for (int j = 0; j < capacity; j++)
          if (!slots[j]) {
            slots[j] = voices[i].id;
            slot[i] = j;
            break;
          }
    }
    // Adjacent speaker pairs in azimuth order. Center reserved for dialogue.
    constexpr int floorRing[] = {6, 4, 0, 1, 5, 7, 6},
                  topRing[] = {10, 8, 9, 11, 10};
    constexpr float floorAngles[] = {-145, -90, -30, 30, 90, 145, 215},
                    topAngles[] = {-135, -45, 45, 135, 225};
    for (int i = 0; i < count; i++) {
      auto &v = voices[i];
      auto &s = *current[i];
      auto p = v.p;
      int j = slot[i];
      if (j >= 0) {
        out.position[j] = p;
        out.owner[j] = v.id;
      }
      float target[12]{};
      if (v.dialogue)
        target[2] = 1;
      else {
        float angle = std::atan2(p.x, -p.z) * 57.29578f;
        if (p.x == 0 && p.z == 0)
          angle = 0;
        float height = std::clamp(
            1.45f * p.y / std::max(.01f, std::hypot(p.x, p.y, p.z)), 0.f, 1.f);
        auto pan = [&](const int *ring, const float *angles, float level) {
          float a = angle < angles[0] ? angle + 360 : angle;
          int b = 0;
          while (a > angles[b + 1])
            ++b;
          float t = 1.57079633f * (a - angles[b]) / (angles[b + 1] - angles[b]);
          target[ring[b]] = level * std::cos(t);
          target[ring[b + 1]] = level * std::sin(t);
        };
        pan(floorRing, floorAngles, std::sqrt(1 - height * height));
        pan(topRing, topAngles, height);
      }
      float total = 0;
      for (float g : s.pan)
        total += g * g;
      if (total == 0 || v.dialogue || s.pan[2] > 0)
        std::copy_n(target, 12, s.pan);
      float step = (selected[i] && j >= 0 ? 1.f : -1.f) / 960;
      for (int k = 0; k < frames; k++) {
        s.blend = std::clamp(s.blend + step, 0.f, 1.f);
        float sample = v.pcm[k];
        if (j >= 0)
          out.objects[j][k] = sample * s.blend;
        for (int b = 0; b < 12; b++) {
          s.pan[b] += (target[b] - s.pan[b]) * .004f;
          out.bed[b][k] += sample * (1 - s.blend) * s.pan[b];
        }
      }
      if (j >= 0 && !selected[i] && s.blend == 0)
        slots[j] = 0;
      s.last = p;
    }
    // Shared peak control with fast attack and slow recovery.
    for (int k = 0; k < frames; k++) {
      float peak = 0;
      for (auto p : out.bed)
        peak = std::max(peak, std::abs(p[k]));
      for (int j = 0; j < capacity; j++)
        peak = std::max(peak, std::abs(out.objects[j][k]));
      gain = std::min(gain + .00004f, .98f / std::max(.98f, peak));
      for (auto p : out.bed)
        p[k] *= gain;
      for (int j = 0; j < capacity; j++)
        out.objects[j][k] *= gain;
    }
    return true;
  }
  float gain = 1;
};
} // namespace mcc

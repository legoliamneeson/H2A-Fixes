#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "renderer.h"
#include <cassert>
#include <cstdio>
using namespace h4mix;
static float bed[12][480], obj[20][480];
static mcc::Output output;
static mcc::Mixer mixer;
static float data[1024];
int main() {
  constexpr float rad = 3.14159265f / 180;
  assert(renderElevation(26 * rad, true) == 1.55f);
  assert(std::abs(renderElevation(20 * rad, true) - 70 * rad) < .00001f);
  assert(std::abs(renderElevation(20 * rad, false) - 35 * rad) < .00001f);
  puts("PASS v0.14 elevation profiles");
  for (int i = 0; i < 12; i++)
    output.bed[i] = bed[i];
  for (int i = 0; i < 20; i++)
    output.objects[i] = obj[i];
  Reader reader;
  Redirect routing[128]{};
  mcc::Voice voices[128]{};
  Ray up{.5f, 1.1f, 2.5f}, low{0, -.4f, 1};
  auto &q = queues[0];
  auto fill = []() { std::fill_n(data, 1024, .4f); };
  fill();
  routing[0].route(q, 22, data, 1024, up, 999);
  assert(data[1023] == .4f && q.head == 0);
  stats.output = stats.present = 1000;
  stats.status = S_OK;
  routing[0].route(q, 22, data, 1024, low, 1000);
  assert(data[1023] == .4f && q.head == 0);
  {
    Redirect onset;
    fill();
    onset.route(q, 23, data, 1024, {0, .35f, 5}, 1000, true);
    assert(q.head == 1 && q.data[0].samples[0] > .02f && data[0] >= .2f);
    flush();
    Redirect ground;
    fill();
    ground.route(q, 24, data, 1024, {0, 0, 10}, 1000, true);
    assert(q.head == q.tail && data[0] == .4f);
    puts("PASS authored attack and ear-level bypass");
  }
  {
    float right[1024];
    fill();
    Redirect stereo;
    std::fill_n(right, 1024, .2f);
    assert(stereo.route(q, 25, data, 1024, up, 1000, false, right));
    assert(std::abs((data[0] - right[0]) - .2f) < .00001f);
    flush();
    fill();
    std::fill_n(right, 1024, -.4f);
    assert(!stereo.route(q, 25, data, 1024, up, 1000, false, right));
    assert(data[0] == .4f && right[0] == -.4f);
    flush();
    puts("PASS stereo width and opposite phase");
  }
  routing[0] = Redirect{}; // New instance after the ear-level test.
  unsigned next = 0;
  for (unsigned t = 0; t < 480 * 200; t += 480) {
    unsigned now = 1000 + t / 48;
    stats.output = stats.present = now;
    if (next <= t) {
      for (unsigned j = 0; j < 128; j++) {
        fill();
        routing[j].route(queues[j], j + 1, data, 1024, up, now);
        assert(data[1023] > .12f && data[1023] < .14f);
      }
      next += 1024;
    }
    int count = reader.pull(voices, 480, now);
    assert(count == (t == 0 ? 0 : 128));
    assert(mixer.mix(voices, count, 480, 20, output));
    if (t >= 1440) {
      for (int j = 0; j < 20; j++)
        assert(output.owner[j] && obj[j][479] > 0);
      for (int k = 0; k < 480; k++)
        assert(bed[2][k] == 0 && bed[3][k] == 0 && bed[8][k] > 0);
    }
  }
  assert(!stats.stale && !stats.underruns && !stats.fallback);
  puts("PASS 128 voices 1024->480 frames, 20 objects, overhead bed, no gaps, "
       "protected center/LFE");
  flush();
  stats.present = stats.output = 4000;
  fill();
  routing[0].route(q, 1, data, 1024, low, 4000);
  assert(data[0] < .15f && data[1023] > .24f && data[1023] < .29f);
  for (int i = 0; i < 14; ++i) {
    flush();
    fill();
    routing[0].route(q, 1, data, 1024, low, 4000);
  }
  assert(data[1023] == .4f);
  flush();
  Redirect toggle;
  fill();
  toggle.route(q, 42, data, 1024, up, 4000);
  stats.fadeUntil = 4400;
  stats.enabled = false;
  flush();
  fill();
  toggle.route(q, 42, data, 1024, up, 4020);
  assert(data[0] < .15f && data[1023] > .24f && data[1023] < .29f);
  stats.enabled = true;
  flush();
  fill();
  routing[0].route(q, 1, data, 1024, up, 4000);
  for (int i = 0; i < 3; i++) {
    fill();
    routing[0].route(q, 1, data, 1024, up, 4000);
  }
  assert(data[0] == .4f && stats.fallback == 1);
  fill();
  routing[0].route(q, 1, data, 1024, up, 4400);
  assert(data[1023] == .4f);
  stats.enabled = false;
  flush();
  stats.present = stats.output = 4500;
  fill();
  routing[0].route(q, 1, data, 1024, up, 4500);
  assert(data[1023] == .4f);
  flush();
  stats.enabled = true;
  stats.present = stats.output = 5000;
  Reader probe{};
  Redirect tone;
  fill();
  assert(tone.route(q, 501, data, 200, up, 5000));
  assert(!probe.pull(voices, 480, 5000));
  assert(probe.pull(voices, 480, 5010) == 1);
  assert(stats.underruns == 1 && !stats.tails);
  fill();
  assert(tone.route(q, 501, data, 200, up, 5020));
  assert(probe.pull(voices, 480, 5020) == 1);
  assert(stats.resumed == 1 && !stats.tails);
  q.ended = 501;
  assert(!probe.pull(voices, 480, 5030));
  assert(stats.tails == 1 && stats.underruns == 2);
  puts("PASS same-voice immediate recovery and terminal tail classification");
  puts("PASS smooth descent, full queue, timeout and bypass preserve input");
}

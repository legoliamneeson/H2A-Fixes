#include "stream.h"
#include <cassert>
using namespace mcc;
static float buffers[140][1024], pcm[1024], silent[8192];
int main(int argc, char **argv) {
  Mixer m;
  Output o;
  Voice v[128];
  for (int i = 0; i < 12; i++)
    o.bed[i] = buffers[i];
  for (int i = 0; i < 128; i++) {
    o.objects[i] = buffers[12 + i];
    v[i] = {Id(i + 1), pcm, {0, 0, -1}};
  }
  std::fill_n(pcm, 1024, .005f);
  v[0].dialogue = true;
  v[127].p = {0, 1, 0};
  assert(m.mix(v, 128, 1024, 20, o));
  assert(o.owner[0] == 128 && o.owner[19] && o.bed[2][1023] == pcm[0] &&
         o.objects[0][1023] == pcm[0]);
  assert(o.bed[0][1023] > .35f);
  std::swap(v[1], v[127]);
  assert(m.mix(v, 128, 1024, 20, o) && o.owner[0] == 128);
  assert(m.mix(v, 2, 1024, 0, o) && o.bed[8][1023] > .003f &&
         o.bed[2][0] == pcm[0]);
  v[0].dialogue = false;
  assert(m.mix(v, 128, 1024, 128, o) && o.owner[127]);
  Mixer fade;
  assert(fade.mix(v, 2, 1024, 1, o) && o.owner[0] == 128);
  std::swap(v[0].p, v[1].p);
  assert(fade.mix(v, 2, 1024, 1, o) && o.objects[0][0] > .0049f &&
         o.objects[0][500] > .002f && o.objects[0][1023] == 0);
  assert(fade.mix(v, 2, 1024, 1, o) && o.owner[0] == 1);
  assert(!fade.mix(v, 129, 1024, 1, o));
  Mixer stress;
  std::fill_n(pcm, 1024, 1.f);
  assert(stress.mix(v, 128, 1024, 0, o));
  for (auto channel : o.bed)
    for (int k = 0; k < 1024; k++)
      assert(std::abs(channel[k]) <= .981f);
  v[1].id = v[0].id;
  assert(!stress.mix(v, 128, 1024, 20, o));
  puts("Offline routing tests passed");
  if (argc == 1)
    return 0;
  try {
    check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    {
      Stream s;
      for (int k = 0; k < 16; k++) {
        s.render([&](Voice *block, UINT32 frames) {
          if (frames > 8192)
            throw E_FAIL;
          for (int i = 0; i < 128; i++)
            block[i] = {Id(i + 1), silent, {0, 0, -1}};
          return k < 12 ? 128 : 0;
        });
        if (k == 10)
          printf("Silent stream: %d dynamic objects active\n", s.active);
      }
      printf("After silence: %d active\n", s.active);
    }
    CoUninitialize();
  } catch (HRESULT hr) {
    printf("Stream error %08lx\n", hr);
    return 1;
  }
}

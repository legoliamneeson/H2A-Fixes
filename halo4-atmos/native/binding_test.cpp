#define AKSOUNDENGINE_DLL
#include "binding.h"
#ifdef H4_SPATIAL
#include "renderer.h"
#endif
#include <AK/MusicEngine/Common/AkMusicEngine.h>
#include <AK/SoundEngine/Common/AkModule.h>
#include <AK/SoundEngine/Common/AkStreamMgrModule.h>
#include <AK/SoundEngine/Platforms/Windows/AkWinSoundEngine.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <vector>
struct AkMemSettings;
struct AkStreamMgrSettings;
struct AkDeviceSettings;
struct AkMusicSettings;
namespace AK::SOUNDENGINE_DLL {
__declspec(dllimport) AKRESULT Init(AkMemSettings *, AkStreamMgrSettings *,
                                    AkDeviceSettings *, AkInitSettings *,
                                    AkPlatformInitSettings *,
                                    AkMusicSettings *);
__declspec(dllimport) void Term();
} // namespace AK::SOUNDENGINE_DLL
using namespace voicecheck;
static void ok(const char *name, AKRESULT result) {
  printf("%s=%d\n", name, result);
  if (result != AK_Success)
    exit(2);
}
static std::vector<char> bank(const char *file) {
  std::ifstream f(file, std::ios::binary);
  assert(f);
  return {std::istreambuf_iterator<char>(f), {}};
}
static std::vector<char> haloBank(const char *path, unsigned id) {
  std::ifstream f(path, std::ios::binary);
  assert(f);
  auto read = [&]() {
    unsigned x;
    f.read((char *)&x, 4);
    assert(f);
    return x;
  };
  assert(read() == 0x4b504b41);
  f.seekg(12);
  unsigned table = 28 + read();
  f.seekg(table);
  unsigned count = read();
  for (unsigned j = 0; j < count; j++) {
    unsigned key = read(), block = read(), size = read(), pos = read();
    read();
    if (key != id)
      continue;
    assert(size >= 36 && size < 64000000);
    std::vector<char> data(size);
    f.seekg(uint64_t(block) * pos);
    f.read(data.data(), size);
    assert(f && memcmp(data.data(), "BKHD", 4) == 0 && data[8] == 88);
    return data;
  }
  abort();
}
int main(int argc, char **argv) {
#ifdef H4_SPATIAL
  struct Timer {
    Timer() { timeBeginPeriod(1); }
    ~Timer() { timeEndPeriod(1); }
  } timer;
#endif
  setvbuf(stdout, nullptr, _IONBF, 0);
  bool halo = argc > 1;
  unsigned index = argc > 2 ? unsigned(atoi(argv[2])) : 0;
  if (index >= std::size(cases))
    return 4;
  auto test = cases[index];
#ifdef H4_SCAN
  if (argc != 8)
    return 2;
  auto number = [&](int i) { return unsigned(strtoul(argv[i], nullptr, 10)); };
  test = {number(3), number(4), number(5), number(6)};
#endif
  auto init = halo ? haloBank(argv[1], 1355168291) : bank("Init.bnk");
#ifdef H4_SCAN
  auto sample = haloBank(argv[7], test.bank);
#else
  auto sample = halo ? haloBank(argv[1], test.bank) : bank("MarkerTest.bnk");
#endif
  if (!halo) {
    // Use only a private RAM copy of the SDK sample, no writes to any installed
    // bank.
    auto h = std::search(sample.begin(), sample.end(), "HIRC", &"HIRC"[4]);
    assert(h != sample.end());
    size_t i = (h - sample.begin()) + 12;
    bool found = false;
    while (i + 36 < sample.size()) {
      unsigned length, key;
      memcpy(&length, &sample[i + 1], 4);
      memcpy(&key, &sample[i + 5], 4);
      if (sample[i] == 2 && key == 323164640) {
        assert(!sample[i + 34] && !sample[i + 35]);
        sample[i + 34] = 1;
        found = true;
        break;
      }
      i += length + 5;
    }
    assert(found);
  }
  // Independent v88 ShareSet bank with a parameterless in-place effect.
  AkInitSettings settings{};
  AK::SoundEngine::GetDefaultInitSettings(settings);
#if defined(H4_SPATIAL) && defined(PROBE_TEST) && defined(H4_REAL_CLOCK)
  settings.eMainOutputType = AkSink_Main_XAudio2;
#else
  settings.eMainOutputType = AkSink_Dummy;
#endif
  AkMemSettings mem{};
  mem.uMaxNumPools = 32;
  AkStreamMgrSettings mgr{};
  AK::StreamMgr::GetDefaultSettings(mgr);
  AkDeviceSettings device{};
  AK::StreamMgr::GetDefaultDeviceSettings(device);
  AkPlatformInitSettings platform{};
  AK::SoundEngine::GetDefaultPlatformInitSettings(platform);
  AkMusicSettings music{};
  AK::MusicEngine::GetDefaultInitSettings(music);
  ok("init", AK::SOUNDENGINE_DLL::Init(&mem, &mgr, &device, &settings,
                                       &platform, &music));
  using namespace AK::SoundEngine;
  Api api;
  assert(api.resolve(GetModuleHandleW(L"AkSoundEngineDLL.dll")) && api.ready());
  AkBankID id;
  ok("init bank",
     LoadBank((const void *)init.data(), (AkUInt32)init.size(), id));
  ok(halo ? "Halo 4 bank" : "demo bank",
     LoadBank((const void *)sample.data(), (AkUInt32)sample.size(), id));
  ok("register", api.registerEffect());
  ok("effect bank", api.loadEffect());
  ok("emitter A", RegisterGameObj(12345));
  ok("emitter B", RegisterGameObj(12346));
  AkListenerPosition listener{};
  listener.OrientationFront.Z = 1;
  listener.OrientationTop.Y = 1;
  ok("listener", SetListenerPosition(listener, 0));
  AkSoundPosition emitter{};
  emitter.Position.X = 1;
#ifdef H4_SCAN
  char mode[16]{};
  GetEnvironmentVariableA("H4TEST", mode, sizeof(mode));
  const bool ground = !strcmp(mode, "ground");
#else
  const bool ground=argc==4 && strcmp(argv[3],"ground")==0;
#endif
  emitter.Position.Y = ground?0:2;
  emitter.Position.Z = 1;
  emitter.Orientation.Z = 1;
  ok("position", SetPosition(12345, emitter));
  emitter.Position.X = -1;
  if(ground) emitter.Position.Y=-2;
  ok("position", SetPosition(12346, emitter));
#ifdef H4_CHECK_ROUTE
  // SDK DLL lacks the game query export. Supply only events actually in
  // the test bank. The effect assignment and playback still run in Wwise.
  static std::vector<unsigned> bankEvents;
  if (!api.query) {
    auto word = [&](size_t off) {
      assert(off + 4 <= sample.size());
      unsigned v;
      memcpy(&v, sample.data() + off, 4);
      return v;
    };
    for (size_t j = 0; j + 8 <= sample.size(); j += 8 + word(j + 4)) {
      if (memcmp(sample.data() + j, "HIRC", 4)) continue;
      size_t pos = j + 12;
      for (unsigned k = 0; k < word(j + 8); ++k) {
        if (sample.at(pos) == 4) bankEvents.push_back(word(pos + 5));
        pos += 5 + word(pos + 1);
      }
    }
    api.query = [](AkUniqueID event, AkUInt32 &n, AkObjectInfo *) {
      n = std::count(bankEvents.begin(), bankEvents.end(), event);
      return n ? AK_Success : AK_Fail;
    };
  }
  int result = 0;
  auto match = api.present(index, result);
  printf("bank_match=%u node=%u expected=%u\n", match, cases[index].node, test.event);
  if (!match || test.node != cases[index].node) return 7;
#ifdef H4_ALL_ROUTES
  unsigned attached = 0;
  for (unsigned j = 0; j < std::size(cases); ++j)
    if (api.present(j, result)) {
      ok("effect slot", api.attach(j));
      ++attached;
    }
  printf("attached=%u\n", attached);
#else
  ok("effect slot", api.attach(index));
#endif
#else
  ok("effect slot", halo ? api.set(test.node, test.slot, presetFor(test.node))
                         : api.set(323164640, 0, preset));
#endif
  const AkUniqueID event = halo ? test.event : 3368417626U;
#ifdef H4_SPATIAL
  using namespace h4mix;
#ifdef SOLO_TEST
  assert(api.setBus);
  ok("master", api.setBus(masterBus, 3, soloPreset));
  solo = true;
#endif
  start(GetTickCount64());
  for (int i = 0; i < 200 && stats.status == S_FALSE; i++) {
    stats.present = GetTickCount64();
    Sleep(10);
  }
  assert(stats.status == S_OK);
  AkPlayingID first = PostEvent(event, 12345);
  assert(first);
  for (int j = 0; j < 120; ++j) {
    stats.present = GetTickCount64();
    if (j == 3)
      assert(PostEvent(event, 12346));
#ifdef SOLO_TEST
    if (j == 20) solo = false;
#endif
    if (j == 45) {
      emitter.Position.Y = -1;
      SetPosition(12345, emitter);
    }
    if (j == 70)
      stats.enabled = false;
    if (j == 90)
      stats.enabled = true;
    RenderAudio();
    Sleep(10);
  }
  ++stats.generation;
  for (int i = 0; i < 200 && stats.running; i++)
    Sleep(10);
  AK::SOUNDENGINE_DLL::Term();
  printf("case=%u blocks=%u unsupported=%u positioned=%u routed=%u signal=%u "
         "peak=%u above=%u fallback=%u stale=%u partial=%u\n",
         index, stats.blocks.load(), stats.unsupported.load(),
         stats.positioned.load(), stats.routed.load(), stats.nonzero.load(),
         stats.peak.load(), stats.peakUp.load(), stats.fallback.load(),
         stats.stale.load(), stats.underruns.load());
  printf("tails=%u resumed50=%u resumed_later=%u\n", stats.tails.load(),
         stats.resumed.load(), stats.late.load());
#ifdef H4_SCAN
  printf("stereo=%u stereoSignal=%u ", stats.stereo.load(),
         stats.stereoSent.load());
  printf("flat=%u multi=%u format=%u authored=%u\n", stats.flat.load(),
         stats.multiple.load(), stats.formats.load(), stats.authored.load());
  return 0;
#endif
  assert(!stats.running && stats.blocks && stats.fallback == 0 &&
         stats.stale == 0);
  printf("authored=%u authored_signal=%u attacks=%u\n", stats.authored.load(),
         stats.authoredSent.load(), stats.attack.load());
  if (index == 1 || index == 3 || index == 8) {
    assert(stats.authored && stats.positioned);
    unsigned checks = 0;
    for (auto &trace : traces) for (unsigned i = 0; i < trace.head && i < 8; ++i) {
      auto &x = trace.rows[i];
      if (!x.authored) continue;
      assert(x.ray.azimuth == 0 && x.ray.elevation == 0.f);
      assert(x.ray.distance == (index == 1 ? 3.5f : index == 3 ? 4.f : 5.f));
      ++checks;
    }
    assert(checks);
    assert(!stats.authoredSent && !stats.summit);
    return 0;
  }
  if(ground){
    assert(stats.positioned && !stats.routed && !stats.nonzero && !stats.summit);
    return 0;
  }
  bool traced=false;
  for(auto& trace:traces)for(unsigned i=0;i<trace.head&&i<8;i++){
    auto& x=trace.rows[i];
    if(x.signal&&x.playing&&x.ray.elevation>0&&(x.emitter==12345||x.emitter==12346))traced=true;
  }
  assert(traced);
#ifdef SOLO_TEST
  printf("muted=%u height=%u\n", mutedBlocks.load(), topBlocks.load());
  printf("masterInput=%u restored=%u\n",h4fx::masterInput.load(),h4fx::restored.load());
  return mutedBlocks && topBlocks && h4fx::masterInput && h4fx::restored ? 0 : 4;
#endif
  assert(stats.nonzero && stats.peakUp >= 2 && stats.summit);
  return 0;
#else
  AkPlayingID ids[2] = {PostEvent(event, 12345), 0};
  unsigned blocks[2]{}, frames[2]{}, overlap = 0;
  float peak[2]{};
  uint64_t instance[2]{};
  for (int j = 0; j < 100; j++) {
    if (j == (index ? 2 : 20))
      ids[1] = PostEvent(event, 12346);
    RenderAudio();
    Sleep(10);
    unsigned mask = 0;
    for (auto &s : h4fx::slots)
      while (s.tap.consume([&](auto &b) {
        assert(b.object == 12345 || b.object == 12346);
        unsigned i = unsigned(b.object - 12345);
        if (!blocks[i]) {
          instance[i] = b.instance;
          printf("instance=%llu playing=%u object=%llu rate=%u channels=%u\n",
                 b.instance, b.playing, b.object, b.rate, b.channels);
        }
        assert(b.playing == ids[i] && b.playing && b.rate == 48000 &&
               b.channels == 1);
        assert(instance[i] == b.instance && b.frame == frames[i]);
        ++blocks[i];
        frames[i] += b.frames;
        for (unsigned k = 0; k < b.frames; k++) {
          assert(std::isfinite(b.data[0][k]));
          peak[i] = std::max(peak[i], std::abs(b.data[0][k]));
        }
        mask |= 1 << i;
      })) {
      }
    if (mask == 3)
      ++overlap;
  }
  AK::SOUNDENGINE_DLL::Term();
  for (int i = 0; i < 2; i++)
    printf("emitter %u blocks=%u frames=%u peak=%.5f\n", 12345 + i, blocks[i],
           frames[i], peak[i]);
  printf("overlap polls=%u\n", overlap);
  for (auto &s : h4fx::slots)
    assert(!s.held && !s.tap.dropped);
  return overlap && ids[0] != ids[1] && instance[0] != instance[1] &&
                 peak[0] > 0 && peak[1] > 0
             ? 0
             : 3;
#endif
}

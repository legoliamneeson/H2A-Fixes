#pragma once
#include "effect.h"
#include <AK/SoundEngine/Common/AkQueryParameters.h>
#include <cstring>
namespace voicecheck {
constexpr unsigned company = 64, plugin = 4521, preset = 0x53004201,
                   bankId = 0x53004202;
struct Target {
  unsigned bank, node, slot, event;
  unsigned alternates[80]{};
};
inline constexpr Target cases[] = {
#include "auto_routes.inc"
};

// v88 listener-relative, fixed positions verified by audit_paths.py.
// Distances are stored in hundredths of a game unit in the preset.
// Presets 5..36 encode Wwise HIRC per-node authored volume & attenuation range
// in the upper 16 bits: ((range_m & 0xFF) << 24) | ((gain_pct & 0xFF) << 16).
// Presets 37..68 add NO_OCCLUDE_FLAG (0x8000) for authored environmental/scenery/machine
// nodes embedded in level geometry so Embree never muffles them below the vanilla mix.
constexpr unsigned masterBus = 3803692087U, soloPreset = preset + 4;
constexpr unsigned NO_OCCLUDE_FLAG = 0x8000u;
constexpr unsigned packGainRange(unsigned gain_pct, unsigned range_m, bool no_occlude = false) {
  return ((range_m & 0xFFu) << 24) | ((gain_pct & 0xFFu) << 16) |
         (no_occlude ? NO_OCCLUDE_FLAG : 0u);
}
constexpr unsigned depths[] = {
    0, 350, 400, 500, 0xffffffffU,
    // Normal 3D nodes (sub 0..31): gain_pct = 100..4%, range = 8 / 18 / 35 / 60 m
    packGainRange(100, 8), packGainRange(100, 18), packGainRange(100, 35), packGainRange(100, 60),
    packGainRange(71, 8),  packGainRange(71, 18),  packGainRange(71, 35),  packGainRange(71, 60),
    packGainRange(50, 8),  packGainRange(50, 18),  packGainRange(50, 35),  packGainRange(50, 60),
    packGainRange(35, 8),  packGainRange(35, 18),  packGainRange(35, 35),  packGainRange(35, 60),
    packGainRange(25, 8),  packGainRange(25, 18),  packGainRange(25, 35),  packGainRange(25, 60),
    packGainRange(18, 8),  packGainRange(18, 18),  packGainRange(18, 35),  packGainRange(18, 60),
    packGainRange(10, 8),  packGainRange(10, 18),  packGainRange(10, 35),  packGainRange(10, 60),
    packGainRange(4, 8),   packGainRange(4, 18),   packGainRange(4, 35),   packGainRange(4, 60),
    // Environmental/scenery/machine NO_OCCLUDE nodes (sub 32..63)
    packGainRange(100, 8, true), packGainRange(100, 18, true), packGainRange(100, 35, true), packGainRange(100, 60, true),
    packGainRange(71, 8, true),  packGainRange(71, 18, true),  packGainRange(71, 35, true),  packGainRange(71, 60, true),
    packGainRange(50, 8, true),  packGainRange(50, 18, true),  packGainRange(50, 35, true),  packGainRange(50, 60, true),
    packGainRange(35, 8, true),  packGainRange(35, 18, true),  packGainRange(35, 35, true),  packGainRange(35, 60, true),
    packGainRange(25, 8, true),  packGainRange(25, 18, true),  packGainRange(25, 35, true),  packGainRange(25, 60, true),
    packGainRange(18, 8, true),  packGainRange(18, 18, true),  packGainRange(18, 35, true),  packGainRange(18, 60, true),
    packGainRange(10, 8, true),  packGainRange(10, 18, true),  packGainRange(10, 35, true),  packGainRange(10, 60, true),
    packGainRange(4, 8, true),   packGainRange(4, 18, true),   packGainRange(4, 35, true),   packGainRange(4, 60, true),
};
struct NodeGainEntry {
  unsigned node, sub;
};
inline constexpr NodeGainEntry nodeGains[] = {
#include "node_gains.inc"
};
constexpr unsigned presetFor(unsigned node) {
  if (node == 510511161) return preset + 1;
  if (node == 826432265) return preset + 2;
  if (node == 451003547) return preset + 3;
  size_t lo = 0, hi = std::size(nodeGains);
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    if (nodeGains[mid].node < node) lo = mid + 1;
    else if (nodeGains[mid].node > node) hi = mid;
    else return preset + 5 + nodeGains[mid].sub;
  }
  return preset;
}
struct Bank {
  alignas(16) unsigned char bytes[48 + 24 * std::size(depths)]{};
  Bank() {
    auto put = [&](unsigned offset, unsigned value) {
      memcpy(bytes + offset, &value, 4);
    };
    memcpy(bytes, "BKHD", 4);
    put(4, 28);
    put(8, 88);
    put(12, bankId);
    put(20, 1);
    put(24, 671);
    memcpy(bytes + 36, "HIRC", 4);
    put(40, sizeof(bytes) - 44);
    put(44, std::size(depths));
    for (unsigned j = 0; j < std::size(depths); ++j) {
      unsigned base = 48 + 24 * j;
      bytes[base] = 18;
      put(base + 1, 19);
      put(base + 5, preset + j);
      put(base + 9, (plugin << 16) | (company << 4) | 3);
      put(base + 13, 4);
      put(base + 17, depths[j]);
    }
  }
};
inline Bank effectBank;
struct Api {
  using Load = AKRESULT (*)(const void *, AkUInt32, AkBankID &);
  using Query = AKRESULT (*)(AkUniqueID, AkUInt32 &, AkObjectInfo *);
  decltype(&AK::SoundEngine::IsInitialized) ready = nullptr;
  decltype(&AK::SoundEngine::RegisterPlugin) reg = nullptr;
  decltype(&AK::SoundEngine::SetActorMixerEffect) set = nullptr;
  AKRESULT (*setBus)(AkUniqueID, AkUInt32, AkUniqueID) = nullptr;
  Load load = nullptr;
  Query query = nullptr;
  bool resolve(HMODULE mod) {
#define RES(field, name)                                                       \
  field = reinterpret_cast<decltype(field)>(GetProcAddress(mod, name))
    RES(ready, "?IsInitialized@SoundEngine@AK@@YA_NXZ");
    RES(reg, "?RegisterPlugin@SoundEngine@AK@@YA?AW4AKRESULT@@W4AkPluginType@@"
             "KKP6APEAVIAkPlugin@2@PEAVIAkPluginMemAlloc@2@@"
             "ZP6APEAVIAkPluginParam@2@1@Z@Z");
    RES(load, "?LoadBank@SoundEngine@AK@@YA?AW4AKRESULT@@PEBXKAEAK@Z");
    RES(setBus, "?SetBusEffect@SoundEngine@AK@@YA?AW4AKRESULT@@KKK@Z");
    RES(set, "?SetActorMixerEffect@SoundEngine@AK@@YA?AW4AKRESULT@@KKK@Z");
    RES(query, "?QueryAudioObjectIDs@Query@SoundEngine@AK@@YA?AW4AKRESULT@@"
               "KAEAKPEAUAkObjectInfo@@@Z");
#undef RES
    return ready && reg && load && set;
  }
  AKRESULT registerEffect() const {
    return reg(AkPluginTypeEffect, company, plugin, h4fx::create, h4fx::params);
  }
  AKRESULT loadEffect() const {
    AkBankID id = 0;
    auto rc = load(effectBank.bytes, sizeof effectBank.bytes, id);
    if (rc == AK_Success && id != bankId)
      return AK_Fail;
    return rc;
  }
  unsigned present(unsigned index, int &result) const {
    if (!query)
      return false;
    auto loaded = [&](unsigned id) {
      AkUInt32 n = 0;
      auto rc = query(id, n, nullptr);
      result = int(rc);
      return (rc == AK_Success || rc == AK_PartialSuccess) && n > 0;
    };
    if (loaded(cases[index].event))
      return cases[index].event;
    for (auto other : cases[index].alternates)
      if (!other) break;
      else if (loaded(other))
        return other;
    return false;
  }
  AKRESULT attach(unsigned index) const {
    return set(cases[index].node, cases[index].slot, presetFor(cases[index].node));
  }
};
} // namespace voicecheck

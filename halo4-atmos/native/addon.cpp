#define WIN32_LEAN_AND_MEAN
#include "binding.h"
#include "renderer.h"

#ifndef H4_STANDALONE
#include <reshade.hpp>
#else
#include "winhttp_tbl.h"
#include <MinHook.h>
#endif
#include <bitset>
#include <cmath>
#include <cstdio>
#include <share.h>
#ifndef H4_STANDALONE
extern "C" {
__declspec(dllexport) const char *NAME = "Halo 4 Native Spatial Mix";
__declspec(dllexport) const char *DESCRIPTION =
    "Native Wwise overhead mix.";
}
#else
extern "C" void *g_wh_ptrs[WH_FWD_COUNT] = {};
static HMODULE g_wh_real = nullptr;
static INIT_ONCE g_wh_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK wh_load_real(PINIT_ONCE, PVOID, PVOID *) {
  wchar_t sysdir[MAX_PATH]{};
  if (GetSystemDirectoryW(sysdir, MAX_PATH)) {
    wchar_t full[MAX_PATH]{};
    _snwprintf_s(full, MAX_PATH, _TRUNCATE, L"%s\\winhttp.dll", sysdir);
    g_wh_real = LoadLibraryW(full);
  }
  return TRUE;
}

extern "C" void *wh_resolve(int idx) {
  if (idx < 0 || idx >= WH_FWD_COUNT) return nullptr;
  InitOnceExecuteOnce(&g_wh_once, wh_load_real, nullptr, nullptr);
  if (g_wh_real && !g_wh_ptrs[idx]) {
    g_wh_ptrs[idx] = reinterpret_cast<void *>(GetProcAddress(g_wh_real, g_wh_names[idx]));
  }
  return g_wh_ptrs[idx];
}
#endif
namespace {
using namespace voicecheck;
wchar_t path[MAX_PATH]{};
MccRayApi g_ray{};
std::atomic_flag busy = ATOMIC_FLAG_INIT;
void logline(const char *format, ...) {
  FILE *f = _wfsopen(path, L"a", _SH_DENYNO);
  if (!f)
    return;
  SYSTEMTIME t;
  GetLocalTime(&t);
  fprintf(f, "[%02u:%02u:%02u] H4 v0.21 ", t.wHour, t.wMinute, t.wSecond);
  va_list args;
  va_start(args, format);
  vfprintf(f, format, args);
  va_end(args);
  fputc('\n', f);
  fclose(f);
}
static bool safe_get_listener(decltype(&AK::SoundEngine::Query::GetListenerPosition) fn, AkListenerPosition &out) {
  if (!fn) return false;
  __try {
    return fn(0, out) == AK_Success &&
           std::isfinite(out.Position.X) && std::isfinite(out.Position.Y) && std::isfinite(out.Position.Z);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

#ifdef H4_STANDALONE
// Fix 343i's halo4.dll port64 compressed-pointer overflow (halo4.dll+0x6FD290 / +0x6FD326):
// halo4.dll reserves 16 1GB slots [0..15], wastes slots 2 & 3 on an unallocated 2GB region before its
// 2GB game pool (slots 4 & 5), and has an off-by-one `cmpl $16; ja` bug that lets the 10th dynamic 1GB
// bucket overwrite slot 5 (the upper 1GB of m020.map's live game pool!), causing instant 0xC0000005 crashes
// whenever MCC switches from Halo 2 Anniversary (or runs with ReShade/Luma + RayAudio) into Halo 4.
// Reclaiming the two unused dead slots (3 and 2) gives +2 GB of extra dynamic buckets and guarantees
// g_partition_bases[5] can NEVER be overwritten!
using Port64CompressFn = uint32_t (__fastcall *)(uint64_t);
static Port64CompressFn      o_port64_compress = nullptr;
static std::atomic<uint8_t *> g_p64_base{nullptr};
static std::atomic<uint64_t>  g_p64_spare[2]{};
static std::atomic<int>       g_p64_logged{0};
static void                  *g_p64_target = nullptr;
static bool                   g_mh_init = false;

static uint32_t __fastcall hk_port64_compress(uint64_t ptr) {
  uint8_t *b = g_p64_base.load(std::memory_order_acquire);
  if (!b || !o_port64_compress) return o_port64_compress ? o_port64_compress(ptr) : 0u;

  const uint64_t pstart = *reinterpret_cast<volatile uint64_t *>(b + 0x496A158);
  const uint64_t pend   = *reinterpret_cast<volatile uint64_t *>(b + 0x496A160);
  if (ptr >= pstart && ptr < pend) {
    return static_cast<uint32_t>(0x60000000ULL + ((ptr - pend) >> 2));
  }
  const uint64_t p1base = *reinterpret_cast<volatile uint64_t *>(b + 0x488B160);
  const uint64_t p1size = *reinterpret_cast<volatile uint64_t *>(b + 0x496A150);
  if (ptr - p1base < p1size) {
    return static_cast<uint32_t>(0x10000000ULL + ((ptr - p1base) >> 2));
  }
  if (ptr < 0x40000000ULL) {
    return static_cast<uint32_t>(ptr >> 2);
  }

  volatile uint32_t *p_used = reinterpret_cast<volatile uint32_t *>(b + 0x496A148);
  if (*p_used == 0) {
    return o_port64_compress(ptr);
  }

  const uint64_t page = ptr & ~0x3FFFFFFFULL;
  const uint32_t off4 = static_cast<uint32_t>((ptr ^ page) >> 2);
  volatile uint64_t *bases = reinterpret_cast<volatile uint64_t *>(b + 0x496A180);
  volatile uint32_t *p_min_dyn = reinterpret_cast<volatile uint32_t *>(b + 0xECE830);
  volatile uint32_t *p_max_fix = reinterpret_cast<volatile uint32_t *>(b + 0xECE834);

  uint32_t min_dyn = *p_min_dyn;
  uint32_t floor_s = min_dyn > 6u ? min_dyn : 6u;
  for (int s = 15; s >= (int)floor_s; --s) {
    if (bases[s] + (static_cast<uint64_t>(s) << 30) == page) {
      return (static_cast<uint32_t>(s) << 28) | off4;
    }
  }
  if (g_p64_spare[0].load(std::memory_order_acquire) == page && bases[3] + (3ULL << 30) == page) {
    return (3u << 28) | off4;
  }
  if (g_p64_spare[1].load(std::memory_order_acquire) == page && bases[2] + (2ULL << 30) == page) {
    return (2u << 28) | off4;
  }

  auto *cs = reinterpret_cast<CRITICAL_SECTION *>(b + 0x111A588);
  EnterCriticalSection(cs);
  min_dyn = *p_min_dyn;
  uint32_t max_fix = *p_max_fix;
  uint32_t safe_floor = max_fix >= 6u ? max_fix : 6u;
  for (int s = 15; s >= (int)min_dyn && s >= (int)safe_floor; --s) {
    if (bases[s] + (static_cast<uint64_t>(s) << 30) == page) {
      LeaveCriticalSection(cs);
      return (static_cast<uint32_t>(s) << 28) | off4;
    }
  }
  // If Halo 4 re-ran port64_init and re-wrote slots 2 & 3, clear our spare tracking
  uint64_t sp0 = g_p64_spare[0].load(std::memory_order_relaxed);
  if (sp0 && bases[3] + (3ULL << 30) != sp0) {
    g_p64_spare[0].store(0, std::memory_order_relaxed);
    g_p64_spare[1].store(0, std::memory_order_relaxed);
    sp0 = 0;
  }
  if (sp0 == page) {
    LeaveCriticalSection(cs);
    return (3u << 28) | off4;
  }
  uint64_t sp1 = g_p64_spare[1].load(std::memory_order_relaxed);
  if (sp1 == page) {
    LeaveCriticalSection(cs);
    return (2u << 28) | off4;
  }

  if (min_dyn > safe_floor) {
    uint32_t ns = min_dyn - 1u;
    bases[ns] = page - (static_cast<uint64_t>(ns) << 30);
    *p_min_dyn = ns;
    *p_used = *p_used + 1u;
    LeaveCriticalSection(cs);
    return (ns << 28) | off4;
  }
  // Slots [6..15] are full! Reclaim wasted dead slots 3 and 2 so slot 5 (m020.map pool) is NEVER overwritten!
  if (max_fix == 6u && sp0 == 0) {
    bases[3] = page - (3ULL << 30);
    g_p64_spare[0].store(page, std::memory_order_release);
    LeaveCriticalSection(cs);
    if ((g_p64_logged.fetch_or(1) & 1) == 0)
      logline("[port64] Reclaimed dead slot 3 for 1GB page 0x%llX (prevented Halo 4 slot 5 crash!)",
              (unsigned long long)page);
    return (3u << 28) | off4;
  }
  if (max_fix == 6u && sp1 == 0) {
    bases[2] = page - (2ULL << 30);
    g_p64_spare[1].store(page, std::memory_order_release);
    LeaveCriticalSection(cs);
    if ((g_p64_logged.fetch_or(2) & 2) == 0)
      logline("[port64] Reclaimed dead slot 2 for 1GB page 0x%llX (prevented Halo 4 slot 5 crash!)",
              (unsigned long long)page);
    return (2u << 28) | off4;
  }
  LeaveCriticalSection(cs);
  return o_port64_compress(ptr);
}

static void install_port64_fix(HMODULE mod) {
  if (!mod) return;
  auto *b = reinterpret_cast<uint8_t *>(mod);
  static const uint8_t kPrologue[24] = {
    0x48,0x89,0x5C,0x24,0x08, 0x48,0x89,0x74,0x24,0x10, 0x48,0x89,0x7C,0x24,0x18,
    0x41,0x57, 0x48,0x83,0xEC,0x20, 0x48,0x8B,0xD9
  };
  static const uint8_t kBugGuard[9] = { 0x83,0xF8,0x10, 0x0F,0x87,0x95,0x00,0x00,0x00 };
  void *target = b + 0x6FD290;
  // Verify exact halo4.dll code bytes before installing (100% version-safe!)
  if (memcmp(target, kPrologue, sizeof(kPrologue)) != 0 ||
      memcmp(b + 0x6FD326, kBugGuard, sizeof(kBugGuard)) != 0) {
    return;
  }
  if (!g_mh_init) {
    MH_Initialize();
    g_mh_init = true;
  }
  // If halo4.dll previously unloaded and reloaded freshly at the same address, clear stale MinHook entry first.
  MH_RemoveHook(target);
  g_p64_spare[0].store(0, std::memory_order_relaxed);
  g_p64_spare[1].store(0, std::memory_order_relaxed);
  g_p64_logged.store(0, std::memory_order_relaxed);
  g_p64_base.store(b, std::memory_order_release);
  if (MH_CreateHook(target, (void *)&hk_port64_compress, (void **)&o_port64_compress) == MH_OK &&
      MH_EnableHook(target) == MH_OK) {
    g_p64_target = target;
    logline("[ok] [port64] Installed Halo 4 1GB-page overflow guard at halo4.dll+0x6FD290 (reclaims dead slots 2 & 3)");
  }
}

static void clear_port64_fix() {
  void *t = g_p64_target;
  g_p64_base.store(nullptr, std::memory_order_release);
  g_p64_spare[0].store(0, std::memory_order_relaxed);
  g_p64_spare[1].store(0, std::memory_order_relaxed);
  g_p64_target = nullptr;
  // Only remove hook if halo4.dll is STILL mapped at that exact address (never touch another game DLL at 0x180000000!)
  if (t) {
    HMODULE hm = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(t), &hm) && hm == GetModuleHandleW(L"halo4.dll") &&
        *reinterpret_cast<uint8_t *>(t) == 0xE9) {
      MH_DisableHook(t);
      MH_RemoveHook(t);
    }
  }
}
#endif

struct Run {
  Api api{};
  unsigned matched[std::size(cases)]{};
  unsigned long (*eventID)(unsigned long) = nullptr;
  decltype(&AK::SoundEngine::Query::GetPlayingIDsFromGameObject) playingIDs = nullptr;
  decltype(&AK::SoundEngine::Query::GetGameObjectFromPlayingID) objectFor = nullptr;
  decltype(&AK::SoundEngine::Query::GetPosition) position = nullptr;
  decltype(&AK::SoundEngine::Query::GetListenerPosition) listener = nullptr;
  AkPlayingID anchor{}, cursor{}, seen[256]{};
  ULONGLONG nextAudit{};
  // Sample nearby playing IDs only during F6. Wwise IDs can skip, so a miss
  // proves nothing. Queries stay on the presentation thread.
  void audit(ULONGLONG now) {
#ifdef H4_DEBUG_HOTKEYS
    if (!h4mix::solo || !anchor || now < nextAudit || !eventID ||
        !objectFor || !listener || !position) return;
    nextAudit = now + 45;
    if (!cursor || cursor + 32 < anchor || cursor > anchor + 32)
      cursor = anchor > 10 ? anchor - 10 : 1;
    AkListenerPosition view{};
    if (listener(0, view) != AK_Success) return;
    for (unsigned j = 0; j < 12; ++j) {
      auto id = cursor++;
      if (seen[id % 256] == id) continue;
      auto event = eventID(id);
      if (!event || event == AK_INVALID_UNIQUE_ID || event == 0xffffffffUL) continue;
      auto object = objectFor(id);
      AkSoundPosition source{};
      if (object == AK_INVALID_GAME_OBJECT || position(object, source) != AK_Success) continue;
      seen[id % 256] = id;
      float x = source.Position.X - view.Position.X;
      float y = source.Position.Y - view.Position.Y;
      float z = source.Position.Z - view.Position.Z;
      float distance = std::sqrt(x*x + y*y + z*z);
      if (!(distance > .35f)) continue;
      float height = x * view.OrientationTop.X + y * view.OrientationTop.Y + z * view.OrientationTop.Z;
      logline("audit_playing=%lu audit_event=%lu object=%llu object_angle=%.1f range=%.2f",
              id, event, object, std::asin(std::clamp(height / distance, -1.f, 1.f)) * 57.29578f, distance);
    }
#else
    (void)now;
#endif
  }
  void observe() {
    // Drain trace ring buffers WITHOUT calling cross-thread Wwise Query APIs
    // (GetEventIDFromPlayingID / GetPlayingIDsFromGameObject from worker_proc race Wwise/Halo4!).
    for (auto &trace : h4mix::traces) {
      auto end = trace.head.load(std::memory_order_acquire);
      trace.tail.store(end, std::memory_order_release);
    }
  }
  HMODULE module = nullptr;
  bool available = false, active = false, attempted = false, loaded = false, worldReady = false;
  ULONGLONG activeAt = 0, nextProbe = 0, nextReport = 0;
  std::bitset<std::size(cases)> assigned{}, failed{};
  unsigned nextRoute = 0;
  bool pressed = false, soloPressed = false, busInstalled = false;
  void report() {
    logline("top_only=%d master_muted_blocks=%u top_only_signal_blocks=%u",
            int(h4mix::solo.load()), h4mix::mutedBlocks.load(), h4mix::topBlocks.load());
    using namespace h4mix;
    logline("stereo3d=%u stereo_signal=%u", stats.stereo.load(),
            stats.stereoSent.load());
    logline("authored=%u authored_signal=%u attack=%u low=%u distant=%u "
            "flat2d=%u format=%u multi=%u missing_ray=%u",
            stats.authored.load(), stats.authoredSent.load(),
            stats.attack.load(), stats.low.load(), stats.farAway.load(),
            stats.flat.load(), stats.formats.load(), stats.multiple.load(),
            stats.missing.load());
    logline(
        "loaded=%d routes=%zu failed=%zu enabled=%d strong=%d hr=0x%08lx capacity=%u "
        "voices=%llu no_slot=%u blocks=%u bypass=%u positioned=%u routed=%u "
        "non_silent=%u active=%u above=%u peak_objects=%u peak_overhead=%u "
        "object_buffers=%u overhead_buffers=%u overflow_bed=%u fallback=%u "
        "stale=%u partial=%u tails=%u resumed50=%u resumed_later=%u streams=%u",
        loaded, assigned.count(), failed.count(), int(stats.enabled.load()), int(stats.strong.load()),
        (unsigned long)stats.status.load(), stats.capacity.load(),
        h4fx::serial.load(), h4fx::misses.load(), stats.blocks.load(),
        stats.unsupported.load(), stats.positioned.load(), stats.routed.load(),
        stats.nonzero.load(), stats.objects.load(), stats.above.load(),
        stats.peak.exchange(0), stats.peakUp.exchange(0), stats.total.load(),
        stats.summit.load(), stats.bed.load(), stats.fallback.load(),
        stats.stale.load(), stats.underruns.load(), stats.tails.load(),
        stats.resumed.load(), stats.late.load(), stats.restarts.load());
  }
  void stop() {
#ifdef H4_STANDALONE
    clear_port64_fix();
#endif
    h4mix::solo = false;
    h4mix::lastMute = 0;
    if (active) {
      ++h4mix::stats.generation;
      report();
      logline("engine stopped");
    }
    *this = Run{};
  }
  void tick(HMODULE mod, ULONGLONG now) {
    if (module != mod) {
      stop();
      module = mod;
#ifdef H4_STANDALONE
      install_port64_fix(mod);
#endif
      eventID = reinterpret_cast<decltype(eventID)>(GetProcAddress(
          mod, "?GetEventIDFromPlayingID@Query@SoundEngine@AK@@YAKK@Z"));
      playingIDs = reinterpret_cast<decltype(playingIDs)>(GetProcAddress(
          mod, "?GetPlayingIDsFromGameObject@Query@SoundEngine@AK@@YA?AW4AKRESULT@@_KAEAKPEAK@Z"));
      objectFor = reinterpret_cast<decltype(objectFor)>(GetProcAddress(
          mod, "?GetGameObjectFromPlayingID@Query@SoundEngine@AK@@YA_KK@Z"));
      position = reinterpret_cast<decltype(position)>(GetProcAddress(
          mod, "?GetPosition@Query@SoundEngine@AK@@YA?AW4AKRESULT@@_KAEAUAkSoundPosition@@@Z"));
      listener = reinterpret_cast<decltype(listener)>(GetProcAddress(
          mod, "?GetListenerPosition@Query@SoundEngine@AK@@YA?AW4AKRESULT@@KAEAUAkListenerPosition@@@Z"));
      available = api.resolve(mod) && api.query;
      logline("Halo 4 detected exports=%d related_query=%d", available, playingIDs != nullptr);
    }
    if (!available)
      return;
    if (!api.ready()) {
      if (active)
        stop();
      return;
    }
    if (!active) {
      active = true;
      activeAt = now;
      worldReady = false;
      nextProbe = now + 3500;
      nextReport = now + 5000;
      logline("Wwise ready; waiting for campaign level & banks");
    }
    if (active && listener) {
      static ULONGLONG nextLis = 0;
      if (now >= nextLis) {
        nextLis = now + 16;
        AkListenerPosition view{};
        if (safe_get_listener(listener, view)) {
          bool nonzero = (std::abs(view.Position.X) > 0.05f || std::abs(view.Position.Y) > 0.05f || std::abs(view.Position.Z) > 0.05f);
          if (nonzero && !worldReady && now >= activeAt + 2500) {
            worldReady = true;
            if (nextProbe > now + 200) nextProbe = now + 200;
            logline("Gameplay listener active (%.1f, %.1f, %.1f); enabling route attachment",
                    view.Position.X, view.Position.Y, view.Position.Z);
          }
          if (loaded && g_ray.set_listener) {
            h4fx::lisPx.store(view.Position.X, std::memory_order_relaxed);
            h4fx::lisPy.store(view.Position.Y, std::memory_order_relaxed);
            h4fx::lisPz.store(view.Position.Z, std::memory_order_relaxed);
            h4fx::lisFx.store(view.OrientationFront.X, std::memory_order_relaxed);
            h4fx::lisFy.store(view.OrientationFront.Y, std::memory_order_relaxed);
            h4fx::lisFz.store(view.OrientationFront.Z, std::memory_order_relaxed);
            h4fx::lisUx.store(view.OrientationTop.X, std::memory_order_relaxed);
            h4fx::lisUy.store(view.OrientationTop.Y, std::memory_order_relaxed);
            h4fx::lisUz.store(view.OrientationTop.Z, std::memory_order_relaxed);
            h4fx::lisValid.store(1, std::memory_order_release);
            g_ray.set_listener(MCC_GAME_HALO4,
                               view.Position.X, view.Position.Y, view.Position.Z,
                               view.OrientationFront.X, view.OrientationFront.Y, view.OrientationFront.Z,
                               view.OrientationTop.X, view.OrientationTop.Y, view.OrientationTop.Z);
          }
        }
      }
    }
    if (!worldReady && now >= activeAt + 6000) {
      worldReady = true;
    }
    if (loaded) {
      observe();
      audit(now);
      DWORD pid = 0;
      GetWindowThreadProcessId(GetForegroundWindow(), &pid);
#ifdef H4_DEBUG_HOTKEYS
      bool soloDown = pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F6) & 0x8000);
      if (soloDown && !soloPressed) {
        if (h4mix::solo) {
          h4mix::solo = false;
        } else if (api.setBus && h4mix::stats.healthy(now)) {
          if (!busInstalled) {
            // Slot 3 is unused in the Halo 4 v88 init bank.
            auto result = api.setBus(masterBus, 3, soloPreset);
            busInstalled = result == AK_Success;
            logline("master_slot_3=%d", int(result));
          }
          h4mix::solo = busInstalled;
        }
        logline("F6 top_only=%d", int(h4mix::solo.load()));
      }
      soloPressed = soloDown;
      bool down =
          pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F7) & 0x8000);
      if (down && !pressed) {
        h4mix::solo = false;
        if (h4mix::stats.enabled)
          h4mix::stats.fadeUntil = now + 400;
        h4mix::stats.enabled = !h4mix::stats.enabled.load();
        logline("F7 spatial=%d", int(h4mix::stats.enabled.load()));
      }
      pressed = down;
      static bool markerPressed = false;
      bool markerDown = pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F9) & 0x8000);
      if (markerDown && !markerPressed)
        logline("F9 listening_marker tick=%llu", now);
      markerPressed = markerDown;
      static bool heightPressed = false;
      bool heightDown = pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F8) & 0x8000);
      if (heightDown && !heightPressed) {
        h4mix::stats.strong = !h4mix::stats.strong.load();
        logline("F8 strong=%d", int(h4mix::stats.strong.load()));
      }
      heightPressed = heightDown;
#endif
      if (pid == GetCurrentProcessId() && (h4mix::stats.enabled || now < h4mix::stats.fadeUntil.load()))
        h4mix::start(now);
      else
        h4mix::stats.present = 0;
    }
    if (worldReady && now >= nextProbe) {
      // Bound discovery work. Only attach AFTER level loading has finished (worldReady)
      // so LoadBank / SetActorMixerEffect NEVER race Halo 4's m020.map partition loader!
      LARGE_INTEGER startTime{}, frequency{};
      QueryPerformanceFrequency(&frequency);
      QueryPerformanceCounter(&startTime);
      unsigned attached = 0;
      for (unsigned scanned = 0; scanned < 12 && attached < 3 && now >= nextProbe; ++scanned) {
        LARGE_INTEGER current{};
        QueryPerformanceCounter(&current);
        if (scanned && (current.QuadPart - startTime.QuadPart) * 2000 >= frequency.QuadPart) break;
        const auto i = nextRoute++;
        if (nextRoute == std::size(cases)) {
          nextRoute = 0;
          nextProbe = now + (loaded ? 2500 : 600);
        }
        int result = 0;
        auto match = api.present(i, result);
        if (matched[i] != match) {
          assigned.reset(i);
          failed.reset(i);
          matched[i] = match;
        }
        if (!match) continue;
        if (!attempted) {
          attempted = true;
          // The engine keeps our callbacks and the in-memory bank until
          // shutdown.
          HMODULE self = nullptr;
          if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                      GET_MODULE_HANDLE_EX_FLAG_PIN,
                                  reinterpret_cast<LPCWSTR>(&path), &self)) {
            logline("unable to retain callbacks");
            return;
          }
          logline("registering effect for event=%u", cases[i].event);
          auto r = api.registerEffect();
          logline("register=%d", r);
          if (r != AK_Success)
            return;
          auto result = api.loadEffect();
          logline("load_bank=%d", result);
          loaded = result == AK_Success;
        }
        if (!loaded || assigned[i] || failed[i])
          continue;
        logline("assigning event=%u node=%u slot=%u", match,
                cases[i].node, cases[i].slot);
        ++attached;
        auto rc = api.attach(i);
        if (rc == AK_Success)
          assigned.set(i);
        else
          failed.set(i);
        logline("route=%u result=%d", i, rc);
      }
    }
    if (now >= nextReport) {
      nextReport = now + 2000;
      report();
    }
  }
};
void poll_once() {
  if (busy.test_and_set())
    return;
  struct Guard {
    ~Guard() { busy.clear(); }
  } guard;
  static Run run;
  static ULONGLONG next = 0;
  auto now = GetTickCount64();
  if (now < next)
    return;
  HMODULE mod = nullptr;
  if (!GetModuleHandleExW(0, L"halo4.dll", &mod)) {
    if (run.module)
      run.stop();
    next = now + 500;
    return;
  }
  next = now + 12;
  run.tick(mod, now);
  FreeLibrary(mod);
}

#ifndef H4_STANDALONE
void present(reshade::api::command_queue *, reshade::api::swapchain *,
             const reshade::api::rect *, const reshade::api::rect *, uint32_t,
             const reshade::api::rect *) {
  poll_once();
}
#else
std::atomic<bool> g_stop{false};
HANDLE g_worker = nullptr;
DWORD WINAPI worker_proc(LPVOID) {
  logline("standalone winhttp.dll proxy started (no ReShade, debug hotkeys disabled)");
  {
    wchar_t dir[MAX_PATH]{};
    wcsncpy_s(dir, path, _TRUNCATE);
    auto dslash = wcsrchr(dir, L'\\');
    if (dslash) *dslash = 0;
    if (mcc_ray_load_api(&g_ray, dir)) {
      g_ray.init(MCC_GAME_HALO4, nullptr);
      h4fx::rayApi = &g_ray;
      h4mix::reverbPull = g_ray.reverb_pull_quad;
      h4mix::mixGet = (void (__cdecl *)(void *))g_ray.get_speaker_mix;
      wcsncpy_s(h4fx::shDir, dir, _TRUNCATE);
      wchar_t ini_p[MAX_PATH]{};
      _snwprintf_s(ini_p, MAX_PATH, _TRUNCATE, L"%s\\MCCSpatialAudio.ini", dir);
      wchar_t sofa_w[MAX_PATH]{};
      GetPrivateProfileStringW(L"Audio", L"SteamHRTFSofa", L"", sofa_w, MAX_PATH, ini_p);
      if (sofa_w[0]) WideCharToMultiByte(CP_UTF8, 0, sofa_w, -1, h4fx::shSofa, MAX_PATH, nullptr, nullptr);
      logline("MCCRayAudio.dll loaded and initialized");
    }
    const wchar_t *extras[] = { L"HaloCEAtmos.dll", L"HaloXAudioAtmos.dll" };
    for (const wchar_t *dll : extras) {
      wchar_t p[MAX_PATH]{};
      wcsncpy_s(p, path, _TRUNCATE);
      auto slash = wcsrchr(p, L'\\');
      if (slash && wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - p), dll) == 0) {
        if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) {
          HMODULE hm = LoadLibraryW(p);
          logline("%S load=%d", dll, hm != nullptr);
        }
      }
    }
  }
  while (!g_stop.load()) {
    poll_once();
    Sleep(12);
  }
  return 0;
}
#endif
} // namespace
BOOL WINAPI DllMain(HMODULE self, DWORD reason, LPVOID reserved) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(self);
    DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
      return FALSE;
    auto slash = wcsrchr(path, L'\\');
    if (!slash ||
        wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - path), L"H4Atmos.log"))
      return FALSE;
#ifndef H4_STANDALONE
    if (!reshade::register_addon(self))
      return FALSE;
    reshade::register_event<reshade::addon_event::present>(present);
#else
    g_worker = CreateThread(nullptr, 0, worker_proc, nullptr, 0, nullptr);
#endif
  } else if (reason == DLL_PROCESS_DETACH) {
#ifndef H4_STANDALONE
    reshade::unregister_event<reshade::addon_event::present>(present);
    reshade::unregister_addon(self);
#else
    g_stop.store(true);
    if (!reserved && g_worker) {
      WaitForSingleObject(g_worker, 500);
      CloseHandle(g_worker);
      g_worker = nullptr;
    }
#endif
  }
  return TRUE;
}

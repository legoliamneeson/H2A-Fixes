#pragma once
#define NOMINMAX
#include <cstdio>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <spatialaudioclient.h>
#include <windows.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
inline void check(HRESULT hr) {
  if (FAILED(hr))
    throw hr;
}
struct Endpoint {
  ComPtr<IMMDevice> device;
  ComPtr<ISpatialAudioClient> client;
  UINT32 limit{};
  AudioObjectType mask{};
  bool headphones{};
  bool steamHrtf{};
  wchar_t dllDir[MAX_PATH]{};
  char sofaPath[MAX_PATH]{};
  static int readOutputModeIni(wchar_t *dirOut = nullptr, size_t dirCap = 0,
                               char *sofaOut = nullptr, size_t sofaCap = 0) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&readOutputModeIni),
                            &self) ||
        !self)
      return 0;
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(self, path, MAX_PATH);
    wchar_t *slash = wcsrchr(path, L'\\');
    if (slash)
      *(slash + 1) = L'\0';
    if (dirOut && dirCap > 0)
      wcsncpy_s(dirOut, dirCap, path, _TRUNCATE);
    wcscat_s(path, L"MCCSpatialAudio.ini");
    if (sofaOut && sofaCap > 0) {
      sofaOut[0] = '\0';
      wchar_t wsofa[MAX_PATH]{};
      GetPrivateProfileStringW(L"Audio", L"SteamHRTFSofa", L"", wsofa, MAX_PATH, path);
      if (wsofa[0])
        WideCharToMultiByte(CP_UTF8, 0, wsofa, -1, sofaOut, (int)sofaCap, nullptr, nullptr);
    }
    wchar_t buf[64]{};
    GetPrivateProfileStringW(L"Audio", L"OutputMode", L"Auto", buf, 64, path);
    if (_wcsicmp(buf, L"SteamHRTF") == 0 || _wcsicmp(buf, L"SteamAudio") == 0 ||
        _wcsicmp(buf, L"Steam") == 0 || _wcsicmp(buf, L"HRTF") == 0 ||
        wcscmp(buf, L"3") == 0)
      return 3;
    if (_wcsicmp(buf, L"Headphones") == 0 || _wcsicmp(buf, L"Headphone") == 0 ||
        wcscmp(buf, L"2") == 0)
      return 2;
    if (_wcsicmp(buf, L"HomeTheater") == 0 ||
        _wcsicmp(buf, L"Speakers") == 0 || wcscmp(buf, L"1") == 0)
      return 1;
    return 0;
  }
  Endpoint() {
    ComPtr<IMMDeviceEnumerator> enumerator;
    check(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                           IID_PPV_ARGS(&enumerator)));
    check(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device));
    int mode = readOutputModeIni(dllDir, MAX_PATH, sofaPath, MAX_PATH);
    if (mode == 3) {
      steamHrtf = true;
      headphones = true;
      limit = 64;
      mask = static_cast<AudioObjectType>(0x1ffe);
      printf("Default output: mode=SteamHRTF dynamic=%u\n", limit);
      return;
    }
    check(device->Activate(__uuidof(ISpatialAudioClient), CLSCTX_ALL, nullptr,
                           &client));
    check(client->GetMaxDynamicObjectCount(&limit));
    check(client->GetNativeStaticObjectTypeMask(&mask));
    bool detectedHp =
        (limit >= 64) || ((static_cast<unsigned>(mask) & 0x3c000u) != 0);
    headphones = (mode == 2) || (mode == 0 && detectedHp);
    printf("Default output: dynamic=%u static=0x%x mode=%s\n", limit,
           (unsigned)mask, headphones ? "Headphones" : "HomeTheater");
  }
};

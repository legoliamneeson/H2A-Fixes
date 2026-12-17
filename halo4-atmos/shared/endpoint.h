#pragma once
#define NOMINMAX
#include <cstdio>
#include <mmdeviceapi.h>
#include <spatialaudioclient.h>
#include <windows.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
inline void check(HRESULT hr) {
  if (FAILED(hr))
    throw hr;
}
struct Endpoint {
  ComPtr<ISpatialAudioClient> client;
  UINT32 limit{};
  AudioObjectType mask{};
  bool headphones{};
  static int readOutputModeIni() {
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
    wcscat_s(path, L"MCCSpatialAudio.ini");
    wchar_t buf[64]{};
    GetPrivateProfileStringW(L"Audio", L"OutputMode", L"Auto", buf, 64, path);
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
    ComPtr<IMMDevice> device;
    check(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                           IID_PPV_ARGS(&enumerator)));
    check(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device));
    check(device->Activate(__uuidof(ISpatialAudioClient), CLSCTX_ALL, nullptr,
                           &client));
    check(client->GetMaxDynamicObjectCount(&limit));
    check(client->GetNativeStaticObjectTypeMask(&mask));
    int mode = readOutputModeIni();
    bool detectedHp =
        (limit >= 64) || ((static_cast<unsigned>(mask) & 0x3c000u) != 0);
    headphones = (mode == 2) || (mode == 0 && detectedHp);
    printf("Default output: dynamic=%u static=0x%x mode=%s\n", limit,
           (unsigned)mask, headphones ? "Headphones" : "HomeTheater");
  }
};

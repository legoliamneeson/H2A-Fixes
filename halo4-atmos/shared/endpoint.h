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
    printf("Default output: dynamic=%u static=0x%x\n", limit, (unsigned)mask);
  }
};

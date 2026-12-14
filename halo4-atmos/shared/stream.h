#pragma once
#include "endpoint.h"
#include "mixer.h"
namespace mcc {
struct Stream {
  Endpoint endpoint;
  struct Signal {
    HANDLE handle = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    ~Signal() {
      if (handle)
        CloseHandle(handle);
    }
  } signal;
  ComPtr<ISpatialAudioObjectRenderStream> stream;
  ComPtr<ISpatialAudioObject> objects[140];
  Mixer mixer;
  int active = 0, limit = 0;
  unsigned submitted = 0, above = 0;
  bool topOnly = false, topSignal = false;
  Stream() {
    if (!signal.handle)
      throw HRESULT_FROM_WIN32(GetLastError());
    if ((endpoint.mask & 0x1ffe) != 0x1ffe)
      throw HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    limit = std::min(128u, endpoint.limit);
    WAVEFORMATEX fmt = {WAVE_FORMAT_IEEE_FLOAT, 1, 48000, 192000, 4, 32, 0};
    SpatialAudioObjectRenderStreamActivationParams params{};
    params.ObjectFormat = &fmt;
    params.StaticObjectTypeMask = static_cast<AudioObjectType>(0x1ffe);
    params.MaxDynamicObjectCount = limit;
    params.Category = AudioCategory_GameEffects;
    params.EventHandle = signal.handle;
    PROPVARIANT prop{};
    prop.vt = VT_BLOB;
    prop.blob.cbSize = sizeof(params);
    prop.blob.pBlobData = reinterpret_cast<BYTE *>(&params);
    check(endpoint.client->ActivateSpatialAudioStream(&prop,
                                                      IID_PPV_ARGS(&stream)));
    check(stream->Start());
  }
  ~Stream() {
    if (stream)
      stream->Stop();
  }
  // Provider supplies synchronous PCM blocks valid until render returns.
  // On failure discard the stream and keep the original game mix.
  template <class Provider> void render(Provider provide) {
    if (WaitForSingleObject(signal.handle, 1000) != WAIT_OBJECT_0)
      throw HRESULT_FROM_WIN32(ERROR_TIMEOUT);
    UINT32 available = 0, n = 0;
    check(stream->BeginUpdatingAudioObjects(&available, &n));
    try {
      if (n) {
        Voice v[128]{};
        int count = provide(v, n);
        if (count < 0 || count > 128)
          throw E_INVALIDARG;
        int wanted = 0;
        for (int i = 0; i < count; i++)
          if (!v[i].dialogue)
            ++wanted;
        wanted = topOnly ? 0 : std::min(wanted, limit);
        while (active < wanted && available) {
          if (FAILED(stream->ActivateSpatialAudioObject(AudioObjectType_Dynamic,
                                                        &objects[12 + active])))
            break;
          ++active;
          --available;
        }
        Output out{};
        for (int i = 0; i < 12 + active; i++) {
          if (i < 12 && !objects[i])
            check(stream->ActivateSpatialAudioObject(
                static_cast<AudioObjectType>(2u << i), &objects[i]));
          BYTE *bytes = nullptr;
          UINT32 size = 0;
          check(objects[i]->GetBuffer(&bytes, &size));
          if (!bytes || size != n * sizeof(float))
            throw E_FAIL;
          (i < 12 ? out.bed[i] : out.objects[i - 12]) =
              reinterpret_cast<float *>(bytes);
        }
        if (!mixer.mix(v, count, n, topOnly ? 0 : active, out))
          throw E_INVALIDARG;
        topSignal = false;
        if (topOnly) {
          for (int i = 0; i < 8; ++i) std::fill_n(out.bed[i], n, 0.f);
          for (int i = 0; i < active; ++i) std::fill_n(out.objects[i], n, 0.f);
          for (int i = 8; i < 12; ++i)
            topSignal |= std::any_of(out.bed[i], out.bed[i] + n,
                                     [](float x) { return std::abs(x) > 1e-6f; });
        }
        submitted = above = 0;
        for (int i = 0; i < active; i++) {
          auto p = out.position[i];
          if (out.owner[i] &&
              std::any_of(out.objects[i], out.objects[i] + n,
                          [](float x) { return std::abs(x) > 1e-6f; })) {
            ++submitted;
            if (p.y > .25f)
              ++above;
          }
          check(objects[12 + i]->SetPosition(p.x, p.y, p.z));
        }
#ifdef PROBE_TEST
#ifdef SOLO_TEST
        if (topOnly) {
          for (int i = 0; i < 8; ++i)
            for (unsigned k = 0; k < n; ++k)
              if (out.bed[i][k] != 0) throw E_FAIL;
          if (submitted) throw E_FAIL;
        }
#endif
        // Exercise the actual object route but submit only silence to the
        // device.
        for (auto channel : out.bed)
          std::fill_n(channel, n, 0.f);
        for (int j = 0; j < active; j++)
          std::fill_n(out.objects[j], n, 0.f);
#endif
        while (active > wanted && !out.owner[active - 1]) {
          auto &obj = objects[11 + active];
          check(obj->SetEndOfStream(n));
          obj.Reset();
          --active;
        }
      }
    } catch (...) {
      stream->EndUpdatingAudioObjects();
      throw;
    }
    check(stream->EndUpdatingAudioObjects());
  }
};
} // namespace mcc

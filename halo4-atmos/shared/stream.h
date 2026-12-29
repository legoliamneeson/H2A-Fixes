#pragma once
#include "endpoint.h"
#include "mixer.h"
#include "../../ray-audio/steam_hrtf.h"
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
  ComPtr<IAudioClient> shClient;
  ComPtr<IAudioRenderClient> shRender;
  UINT32 shBufFrames = 0;
  SteamHrtfEngine shEng{};
  SteamHrtfVoice *shVoices = nullptr;
  SteamHrtfVoice shTop[4]{};
  float shLimEnv = 0.f;
  float shLpL = 0.f, shLpR = 0.f;
  float topLimEnv = 0.f;
  uint64_t shOwner[64]{};
  Mixer mixer;
  int active = 0, limit = 0;
  unsigned submitted = 0, above = 0;
  bool topOnly = false, topSignal = false;
  Stream() {
    if (!signal.handle)
      throw HRESULT_FROM_WIN32(GetLastError());
    if (endpoint.steamHrtf) {
      if (!steam_hrtf_init(&shEng, endpoint.dllDir, 48000, endpoint.sofaPath))
        throw HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
      shVoices = new SteamHrtfVoice[64]{};
      for (int i = 0; i < 64; ++i) {
        if (!steam_hrtf_voice_init(&shEng, &shVoices[i]))
          throw E_FAIL;
      }
      for (int i = 0; i < 4; ++i) {
        if (!steam_hrtf_voice_init(&shEng, &shTop[i]))
          throw E_FAIL;
      }
      WAVEFORMATEXTENSIBLE wfxe{};
      wfxe.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
      wfxe.Format.nChannels = 2;
      wfxe.Format.nSamplesPerSec = 48000;
      wfxe.Format.wBitsPerSample = 32;
      wfxe.Format.nBlockAlign = 8;
      wfxe.Format.nAvgBytesPerSec = 48000 * 8;
      wfxe.Format.cbSize = 22;
      wfxe.Samples.wValidBitsPerSample = 32;
      wfxe.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
      static const GUID kSubFloat = {0x00000003,0x0000,0x0010,{0x80,0x00,0x00,0xAA,0x00,0x38,0x9B,0x71}};
      wfxe.SubFormat = kSubFloat;
      check(endpoint.device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                      reinterpret_cast<void **>(shClient.GetAddressOf())));
      check(shClient->Initialize(
          AUDCLNT_SHAREMODE_SHARED,
          AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
              AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
          200000, 0, &wfxe.Format, nullptr));
      check(shClient->SetEventHandle(signal.handle));
      check(shClient->GetBufferSize(&shBufFrames));
      check(shClient->GetService(IID_PPV_ARGS(&shRender)));
      check(shClient->Start());
      limit = 64;
      return;
    }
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
    if (shClient)
      shClient->Stop();
    if (shVoices) {
      for (int i = 0; i < 64; ++i)
        steam_hrtf_voice_destroy(&shEng, &shVoices[i]);
      delete[] shVoices;
      shVoices = nullptr;
    }
    for (int i = 0; i < 4; ++i)
      steam_hrtf_voice_destroy(&shEng, &shTop[i]);
    steam_hrtf_shutdown(&shEng);
  }
  // Provider supplies synchronous PCM blocks valid until render returns.
  // On failure discard the stream and keep the original game mix.
  template <class Provider> void render(Provider provide) {
    render(provide, [](float *, float *, float *, float *, UINT32) { return false; });
  }
  template <class Provider, class TopReflFn> void render(Provider provide, TopReflFn pullTopRefl) {
    if (WaitForSingleObject(signal.handle, 1000) != WAIT_OBJECT_0)
      throw HRESULT_FROM_WIN32(ERROR_TIMEOUT);
    if (endpoint.steamHrtf) {
      UINT32 pad = 0;
      check(shClient->GetCurrentPadding(&pad));
      UINT32 n = (shBufFrames > pad) ? (shBufFrames - pad) : 0;
      if (!n) return;
      if (n > 2048) n = 2048;
      BYTE *raw = nullptr;
      check(shRender->GetBuffer(n, &raw));
      float *out_lr = reinterpret_cast<float *>(raw);
      std::fill_n(out_lr, n * 2, 0.f);
      Voice v[128]{};
      int count = provide(v, n);
      if (count < 0 || count > 128) {
        shRender->ReleaseBuffer(n, 0);
        throw E_INVALIDARG;
      }
      submitted = above = 0;
      active = 0;
      bool used[64]{};
      for (int i = 0; i < count; ++i) {
        if (!v[i].pcm) continue;
        if (v[i].dialogue) {
          for (UINT32 k = 0; k < n; ++k) {
            float s = v[i].pcm[k] * 0.55f;
            out_lr[k * 2 + 0] += s;
            out_lr[k * 2 + 1] += s;
          }
          continue;
        }
        int slot = -1;
        for (int s = 0; s < 64; ++s) {
          if (shOwner[s] == v[i].id) { slot = s; break; }
        }
        if (slot < 0) {
          for (int s = 0; s < 64; ++s) {
            if (shOwner[s] == 0) { slot = s; shOwner[s] = v[i].id; steam_hrtf_voice_reset(&shEng, &shVoices[s]); break; }
          }
        }
        if (slot < 0) continue;
        used[slot] = true;
        ++active;
        ++submitted;
        if (v[i].p.y > .25f) ++above;
        steam_hrtf_voice_process(&shEng, &shVoices[slot], v[i].pcm, out_lr, n,
                                 v[i].p.x, v[i].p.y, v[i].p.z, 1.0f, 0.70f, 1);
      }
      for (int s = 0; s < 64; ++s) {
        if (!used[s] && shOwner[s]) {
          shOwner[s] = 0;
          steam_hrtf_voice_reset(&shEng, &shVoices[s]);
        }
      }
      static float shTopBuf[4][2048];
      if (pullTopRefl(shTopBuf[0], shTopBuf[1], shTopBuf[2], shTopBuf[3], n)) {
        static constexpr float topDir[4][3] = {
            {-0.50f, 0.707f, -0.50f},
            { 0.50f, 0.707f, -0.50f},
            {-0.50f, 0.707f,  0.50f},
            { 0.50f, 0.707f,  0.50f},
        };
        for (int c = 0; c < 4; ++c) {
          steam_hrtf_voice_process(&shEng, &shTop[c], shTopBuf[c], out_lr, n,
                                   topDir[c][0], topDir[c][1], topDir[c][2], 1.0f, 0.70f, 1);
        }
      }
      for (UINT32 k = 0; k < n; ++k) {
        float l = out_lr[k * 2 + 0];
        float r = out_lr[k * 2 + 1];
        // Calibrated MIT KEMAR pinna air-shelf (+1.8 dB above ~4.5 kHz, zero harsh sibilance)
        shLpL += 0.44f * (l - shLpL);
        shLpR += 0.44f * (r - shLpR);
        l += 0.22f * (l - shLpL);
        r += 0.22f * (r - shLpR);
        float pk = std::max(std::abs(l), std::abs(r));
        if (pk > shLimEnv) shLimEnv += (pk - shLimEnv) * 0.04f;
        else shLimEnv += (pk - shLimEnv) * 0.00025f;
        if (shLimEnv > 0.85f) {
          float g = 0.85f / shLimEnv;
          l *= g; r *= g;
        }
        out_lr[k * 2 + 0] = std::clamp(l, -0.98f, 0.98f);
        out_lr[k * 2 + 1] = std::clamp(r, -0.98f, 0.98f);
      }
      check(shRender->ReleaseBuffer(n, 0));
      return;
    }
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
        if (n <= 2048) {
          static float topBuf[4][2048];
          if (pullTopRefl(topBuf[0], topBuf[1], topBuf[2], topBuf[3], n)) {
            for (UINT32 k = 0; k < n; ++k) {
              float tv[4];
              float pk = 0.f;
              for (int c = 0; c < 4; ++c) {
                tv[c] = out.bed[8 + c][k] + topBuf[c][k];
                pk = std::max(pk, std::abs(tv[c]));
              }
              // Smooth linked 4-channel overhead peak-envelope limiter (keeps ceiling reverb &
              // early reflections lush and balanced without overpowering ear-level speakers!)
              topLimEnv += (pk - topLimEnv) * (pk > topLimEnv ? 0.05f : 0.00018f);
              const float lg = (topLimEnv > 0.62f) ? (0.62f / topLimEnv) : 1.f;
              for (int c = 0; c < 4; ++c) {
                float s = tv[c] * lg;
                if (s > 0.66f)       s = 0.66f + 0.12f * std::tanh((s - 0.66f) / 0.12f);
                else if (s < -0.66f) s = -0.66f + 0.12f * std::tanh((s + 0.66f) / 0.12f);
                out.bed[8 + c][k] = s;
              }
            }
          }
        }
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

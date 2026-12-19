# MCCRayAudio — Real-Time Raytraced Audio for Halo MCC Dolby Atmos Mods

Powered by **Valve Steam Audio v4.8.1** (Apache 2.0) and **Intel Embree v4.4.0** (Apache 2.0).

## What Is Built

| Artifact | Path | Role |
| :--- | :--- | :--- |
| **`MCCRayAudio.dll`** | `ray-audio/MCCRayAudio.dll` | Shared real-time raytraced audio engine (Steam Audio + Intel Embree, `CreateFileW` `.map` auto-detection, 30 Hz background simulation worker, `.mram` cache, direct Halo CE `.map` parser). |
| **`phonon.dll`** | `ray-audio/phonon.dll` | Official Valve Steam Audio 4.8.1 runtime (statically links Intel Embree v4.4.0). |
| **`HaloCEAtmos.dll`** | `halo-ce/HaloCEAtmos.dll` | Wired to `MCCRayAudio` (FMOD Ex listener/emitter -> 3-band occlusion/transmission EQ + overhead ceiling reflection feed into Dolby Atmos height bed). |
| **`HaloXAudioAtmos.dll`** | `halo-xaudio/HaloXAudioAtmos.dll` | Wired to `MCCRayAudio` for **Halo 3, Halo 3: ODST, and Halo: Reach** (X3DAudio listener/emitter -> `HaloTapXAPO` 3-band EQ + overhead ceiling reflections). |
| **`mss64.dll`** | `spatial-v3/mss64.dll` | Wired to `MCCRayAudio` for **Halo 2 / H2A** (loads shared `..\MCC\Binaries\Win64\MCCRayAudio.dll`, modulates Miles 3D levels via raytraced occlusion & transmission). |
| **`winhttp.dll`** | `halo4-atmos/winhttp.dll` | Master MCC loader (loads `MCCRayAudio.dll`, `HaloCEAtmos.dll`, `HaloXAudioAtmos.dll`) + wired to `MCCRayAudio` for **Halo 4** (Wwise `GetListenerPosition`/`GetPosition` -> `h4fx::Effect` 3-band EQ). |
| **`extract_mcc_maps.py`** | `ray-audio/extract_mcc_maps.py` | Offline batch `.mram` acoustic mesh extractor for Halo CE `.map` files. |
| **`ek_mram_exporter.cs`** | `ray-audio/ek_mram_exporter.cs` | Universal `ManagedBlam.dll` C# exporter for **H3EK, H3ODSTEK, HREK, H4EK, and H2AMPEK** `.scenario` -> `.mram`. |

## Map Format Research Summary (All 7 MCC Titles)

All 7 MCC titles use the Blam! v13 `daeh` cache header, with distinct engine IDs at header offset `0x0C`:

- **Halo CE (`0x0`, `halo1\maps\*.map`)**: Uncompressed classic tag layout (`magic = 0x50000000`). `scnr+0x5A4` lists `sbsp` entries; each `sbsp` contains `collision_materials` (`+0xA4`) and inline `collision_bsp` (`+0xB0`: half-edge `surfaces`, `edges`, `vertices`) + shader `material_type` (`shader+0x22`). **Parsed directly in C++ at runtime in ~31 ms (`a10.map`: 365,792 tris, 47 ms Embree BVH build).**
- **Halo 2 (`0x201`, `halo2\h2_maps_win64_dx11\*.map`)**: `0x380`-byte header followed by chunk-compressed payload. Raw uncompressed `.scenario_structure_bsp` tags (105 files) live in `H2EK\H2EK.7z`.
- **Halo 3 (`0x202`), Halo 3: ODST (`0x205`), Halo: Reach (`0x206`)**: Uncompressed Gen-3 64-bit maps. Section offset masks sit at `hdr+0x4CC`; 64-bit `virtual_base` & `tag_index_header` sit at `hdr+0x2E0` / `hdr+0x2E8`; 12-byte `s_tag_block` uses `(addr_enc << 2) + bias`. `collision_bsp` is paged in `zone` resources, and all raw `.scenario_structure_bsp` tags + `bin\ManagedBlam.dll` ship inside `H3EK`, `H3ODSTEK`, and `HREK`.
- **Halo 4 (`0x203`) & Halo 2A MP (`0x204`)**: Uncompressed Gen-3 64-bit maps with section masks at `hdr+0x4C4` and `virtual_base` / `tag_index_header` at `hdr+0x2D8` / `hdr+0x2E0`. Raw `.scenario_structure_bsp` tags + `bin\ManagedBlam.dll` ship inside `H4EK` and `H2AMPEK`.

## Quick Deployment for Live Testing

1. Copy into `MCC\Binaries\Win64\`:
   - `ray-audio\MCCRayAudio.dll`
   - `ray-audio\phonon.dll`
   - `halo4-atmos\winhttp.dll`
   - `halo-ce\HaloCEAtmos.dll`
   - `halo-xaudio\HaloXAudioAtmos.dll`
   - `MCCSpatialAudio.ini` (now includes `[RayAudio]` settings)
2. Copy into `halo2\`:
   - `spatial-v3\mss64.dll`
3. Launch MCC with **Anti-Cheat Disabled** and start **Halo CE (Pillar of Autumn)** — `MCCRayAudio.dll` automatically detects `a10.map`, extracts all 9 collision BSPs into Intel Embree in ~80 ms, caches `halo1_a10.mram`, and logs live telemetry to `MCC\Binaries\Win64\MCCRayAudio.log`.
4. To generate `.mram` acoustic meshes for Halo 3, ODST, Reach, Halo 4, and H2A MP, extract the Editing Kit `tags` and run `ek_mram_exporter.exe`, placing the output `.mram` files in `MCC\Binaries\Win64\meshes\`.

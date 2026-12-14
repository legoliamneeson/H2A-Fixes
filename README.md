# MCC Spatial Audio v3.12

[Download the combined release](https://github.com/legoliamneeson/H2A-Fixes/releases/latest) and follow [the installation guide](INSTALL.txt). Extract outside the game, close MCC, and run the included Windows installer. Select the Steam game root. Run it again to restore your previous files. A manual layout is included.

For Windows x64 offline campaign with anti-cheat disabled. Enable Windows Spatial Sound on a compatible playback device. The standalone loader requires no ReShade installation. Do not combine it with the earlier audio add-ons.

| Campaign | Audio component |
| --- | --- |
| Halo CE | HaloCEAtmos.dll adds positional overhead audio to the existing mix. |
| Halo 2 Anniversary | [Miles proxy v3.12](spatial-v3/README.md) with center dialogue recovery and optional [stutter fix 1.4.1](stutter/README.txt). |
| Halo 3, ODST and Reach | HaloXAudioAtmos.dll uses XAudio positioning for height cues. |
| Halo 4 | [Wwise v0.21](halo4-atmos/README.md) in the standalone winhttp.dll loader. |

## Build and package

Use the x64 Visual Studio developer tools, Clang and the Windows SDK. The CE and XAudio builds use MinHook from the external dependency directory specified in their build scripts. Run halo-ce/build_ce_atmos.cmd and halo-xaudio/build.cmd. The Halo 4 standalone build uses the Wwise SDK path in halo4-atmos/native/build_standalone.cmd. Copy the resulting winhttp.dll into halo4-atmos before packaging. See component notes for the Halo 2 builds.

Run `python package_mcc.py MCC-Spatial-v3.12.zip` on Windows with .NET Framework 4.x. The installer embeds the same DLLs as the manual package. Run `python installer/test_setup.py PATH_TO_STOCK_MILES_DLL` to exercise the installer in disposable folders.

## Older Halo 2 variants

| Component | Contents |
| --- | --- |
| [Spatial Proxy v2](spatial-v2/README.txt) | Configurable Miles audio wrapper with C source, export definitions and resource generator. |
| [Spatial Proxy v1](spatial-v1/README.txt) | Earlier wrapper with C source and export definitions. |
| [Surround Mix 0.1](surround-mix/Halo2Surround-README.md) | Experimental surround reverb adjustment. Includes the installed proxy, settings, research and historical test results. The source and installer mentioned in the archived notes are missing. |

## Using the archive

Use single-player campaign with anti-cheat disabled. Back up the original files first. Follow the stutter README for the MCC Win64 folder. To rebuild that component, run `sh build.sh` from `stutter/src` with MinGW-w64 and its zlib package.

For Halo 2 choose **one** audio mod. Halo 4 can be installed alongside it. All four use the same `halo2/mss64.dll` path. Restore the original before switching and follow the selected mod's backup naming instructions. The original Miles DLL is excluded.

For Surround Mix, preserve the matching original as `halo2/mss64_original.dll` and place the proxy and Halo2Surround.ini beside it. See the [test record](surround-mix/Halo2Surround-TEST-RESULTS.json) for the original and proxy SHA-256 hashes. The archived listening tests were still pending.

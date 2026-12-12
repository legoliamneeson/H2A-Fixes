# Halo 2 MCC Surround Mix 0.1

Experimental native audio mod intended for **Classic and Anniversary campaign audio** in Halo 2 MCC, Steam PC build **2025.08.16.178512.1**. It uses the supplied Miles 9.3f DLL as the original implementation.

**Status: isolated tests passed, and the mod loaded in the live game and adjusted both eight-channel Miles drivers. Listening tests in Classic and Anniversary are pending.** The change is intended to make existing room reflections more enveloping while retaining direct dialogue and directional effects. It is not a demonstrated improvement until heard in the game.

## What changes

The mod shifts the balance of **existing reverb returns** toward the rear/side speakers. The default increases their ratio to front L/R by 2 dB and power-normalizes the affected gains. Center/bass entries, direct sound, source panning, room decay, occlusion and silent sends are preserved. It adds no extra reverb, delays, phase processing or stereo music duplication. It does not add Atmos or overhead sound.

The game must already output native 5.1 or 7.1. Stereo and unsupported layouts pass through unchanged. Both modes share the inspected Miles interface, but every mode/scene has not been verified. Pre-rendered cutscenes played by a separate movie-audio path and audio bypassing Miles are not remixed.

## Install

Exit MCC completely. Launch MCC with **anti-cheat disabled** when using mods; no anti-cheat files or settings are changed by this package. Use single-player campaign.

The supplied install script takes the **halo2 folder**, not MCC's Win64 folder:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\Install-Halo2Surround.ps1 -Halo2Directory "F:\SteamLibrary\steamapps\common\Halo The Master Chief Collection\halo2"
```

It verifies the original Miles checksum, backs it up as **mss64_original.dll**, and installs the proxy as **mss64.dll** beside **Halo2Surround.ini**. It refuses a different original DLL or a running MCC process. It does not change the existing **version.dll**, stutter-fix settings, ReShade files or sound banks. Keep **mss64_original.dll** beside the new DLL: the proxy forwards all 394 original exports to it.

The game does not need Python, Frida, a separate launcher or a new Windows runtime for this mod. This x64 build links the C++ runtime statically.

## Tune and compare

Open **Halo2Surround.ini**:

```ini
[Halo2Surround]
Enabled=1
SurroundReverbDb=2.0
```

Use **1.0** for a subtler effect. Values from **0 to 4 dB** are accepted. **0** or **Enabled=0** gives original audio controls. Fully restart MCC after changing the INI. This is a relative wet balance, not a 2 dB boost to every rear-channel sound.

Keep the same volume, checkpoint and soundbar settings for comparison. Test dialogue during combat, turn around a fixed effect, fire in an indoor room and move outdoors. Check both Classic and Anniversary audio. Listen for missing sounds, sharper clipping, excessive rear echo or dialogue being masked. If any occur, disable the adjustment and retain the original mix.

**Halo2Surround.log** in the halo2 folder reports whether tuning is active, driver format, and each adjusted wet gain. An `active` header alone does not establish that reverb routing was changed; look for `Reverb routing` entries too. Settings are read once per Miles module lifetime.

## Restore

Exit MCC, then run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\Install-Halo2Surround.ps1 -Halo2Directory "F:\SteamLibrary\steamapps\common\Halo The Master Chief Collection\halo2" -Restore
```

This restores the exact original mss64.dll and keeps its backup, INI and log. Steam file verification may also replace the proxy; reinstall only against the supported original checksum. If the proxy cannot load its original DLL, restore the backup before starting again.

## Compatibility and evidence

The proxy enables tuning only in the inspected Halo 2 module/build with the matching Miles image. Other hosts/builds pass through. Known loaded anti-cheat client DLLs also suppress tuning; this check is not a substitute for launching MCC in its anti-cheat-disabled mode.

Isolated tests covered real Miles stereo/5.1/7.1 drivers, all original export names/ordinals, x64 integer/pointer/float/stack argument forwarding, exact bypass, the changed native reverb gains, unchanged dry gains and 10,000 randomized gain cases. They did not run campaign audio or establish subjective quality, clipping-free gameplay or compatibility across every effect path. See **TEST-RESULTS.json** and **RESEARCH.md**.

The package includes source and generated export stubs, but excludes the original proprietary Miles DLL. The installer uses your own matching copy. Rebuild with an x64 MSVC/MASM toolchain and CMake; generated sources are already included.

# Halo 4 Atmos v0.21

The standalone release and legacy ReShade build register a Wwise effect for positional sounds in loaded Halo 4 banks. It reads individual voice samples and their listener-relative positions before final mixing. A smoothed share of eligible elevated audio goes to Windows Spatial Sound. Fixed ear-level authored paths stay in the game mix. Up to 128 voices share the dynamic objects offered by Windows and a 7.1.4 speaker bed. Counts in H4Atmos.log measure software submissions, not physical speaker output.

## Standalone installation

Follow [the combined installation guide](../INSTALL.txt). The standalone build disables debug hotkeys and loads the CE and XAudio modules. Do not combine it with the ReShade add-on.

## Legacy ReShade installation (excluded from the release ZIP)

For MCC on Windows x64 with an existing add-on capable ReShade installation. Close MCC, back up existing files, and copy H4AudioProbe.addon64 to MCC/Binaries/Win64. Enable spatial sound on the output device. Use offline campaign with anti-cheat disabled. Remove the add-on to uninstall.

- F6 toggles an overhead-only listening test.
- F7 toggles spatial processing and clears solo mode.
- F8 switches between the default 1.95x elevation angle and the gentler 1.65x angle.
- F9 marks H4Atmos.log next to the add-on.

## Build

Use an x64 Visual Studio developer prompt with clang-cl and Windows SDK. Set RESHADE_INCLUDE to your ReShade include folder. Check the Wwise 2013.2.9 build 4872 SDK path in native/build.cmd. Run that script and copy the built file from native to this folder after testing.

The checked-in native/auto_routes.inc has 892 candidate paths for v88 banks. To regenerate it, run these commands here with Python 3 and a local copy of the game.

    python map_events.py "F:\SteamLibrary\steamapps\common\Halo The Master Chief Collection"
    python make_routes.py "F:\SteamLibrary\steamapps\common\Halo The Master Chief Collection"
    python generate_routes.py "F:\SteamLibrary\steamapps\common\Halo The Master Chief Collection"

Run shared/test.cmd from shared. From native, run the following for routing checks.

    clang-cl /nologo /std:c++17 /EHsc /O2 /MT route_test.cpp ole32.lib && route_test.exe

Standalone Wwise tests require the local game banks and SDK. H4_CHECK_ROUTE uses event IDs from the test bank to simulate discovery because the SDK DLL lacks the game's query export.

# Halo 2 Anniversary Spatial Proxy v3.12

This build supports up to 128 positional voices plus eight center backup voices. It uses the Windows dynamic object limit up to 128. Additional positional voices share the 7.1.4 speaker channels. It keeps the original mix available when overhead rendering drops out.

Version 3.12 allows center backup voices during startup and retains recently refreshed dialogue bindings. The native center takes priority while active.

## Installation

1. Close MCC. Back up the original `halo2/mss64.dll`. If another proxy is installed, restore the original first.
2. Rename the original Miles library to `mss64_orig.dll` in the same folder. Never rename a proxy to this filename.
3. Copy this folder's `mss64.dll` and `mss64_tweaks.ini` into `halo2`.
4. Enable Windows Spatial Sound on the playback device. Run the single-player campaign with anti-cheat disabled.

The included configuration enables spatial audio. `HeightGain` adjusts ambience, and `CenterFill` controls shared front content when the center is silent. Restart after editing. Check `mss64_tweaks.log` for renderer activation and session statistics.

To uninstall, close MCC, remove the proxy and restore the original library as `mss64.dll`.

## Build

Run `build_clang.bat` from `spatial-v3/src` with x64 Clang, LLD, the Windows SDK and Visual Studio Build Tools. The generated export stubs and resource file are included. Run `python gen_stubs.py` after changing `mss64.def`.

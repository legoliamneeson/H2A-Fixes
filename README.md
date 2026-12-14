# MCC fixes for Halo 2 Anniversary and Halo 4

The combined package includes the Halo 2 stutter fix, Spatial Proxy v3.11 and Halo 4 Atmos v0.20. Follow [the installation guide](INSTALL.txt). Run `python package_mcc.py MCC-Spatial.zip` to create a new install ZIP.

| Component | Contents |
| --- | --- |
| [Halo 4 Atmos v0.20](halo4-atmos/README.md) | Wwise routing and Windows Spatial Sound for up to 128 positional voices. |
| [Stutter Fix 1.4.1](stutter/README.txt) | Frame pacing, GPU stall and shader precache fixes. Includes source, build script, settings and version.dll. |
| [Spatial Proxy v3.11](spatial-v3/README.md) | Windows Spatial Audio, 7.1.4 output, positional voice mixing and center dialogue recovery. |
| [Spatial Proxy v2](spatial-v2/README.txt) | Configurable Miles audio wrapper with C source, export definitions and resource generator. |
| [Spatial Proxy v1](spatial-v1/README.txt) | Earlier wrapper with C source and export definitions. |
| [Surround Mix 0.1](surround-mix/Halo2Surround-README.md) | Experimental surround reverb adjustment. Includes the installed proxy, settings, research and historical test results. The source and installer mentioned in the archived notes are missing. |

## Using the archive

Use single-player campaign with anti-cheat disabled. Back up the original files first. Follow the stutter README for the MCC Win64 folder. To rebuild that component, run `sh build.sh` from `stutter/src` with MinGW-w64 and its zlib package.

For Halo 2 choose **one** audio mod. Halo 4 can be installed alongside it. All four use the same `halo2/mss64.dll` path. Restore the original before switching and follow the selected mod's backup naming instructions. The original Miles DLL is excluded.

For Surround Mix, preserve the matching original as `halo2/mss64_original.dll` and place the proxy and Halo2Surround.ini beside it. See the [test record](surround-mix/Halo2Surround-TEST-RESULTS.json) for the original and proxy SHA-256 hashes. The archived listening tests were still pending.

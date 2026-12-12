mss64 spatial proxy for Halo 2 (MCC) - Miles Sound System 9.3f
=================================================================

What it is
----------
A drop-in wrapper around the game's Miles Sound System DLL (mss64.dll,
RAD Game Tools, v9.3f, Oct 2013). It forwards all 394 Miles exports to the
real DLL and changes 28 of them, so you can:

  * make Miles render true 7.1 (or 5.1) instead of stereo/headphone-stereo
  * tune 3D panning sharpness, distance falloff, spread and stereo width
  * scale reverb (if the game uses Miles' reverb)
  * control the built-in limiter and the voice pool
  * LOG exactly which Miles features Halo 2 uses (mss64_tweaks.log)

Built against the 9.3 SDK prototypes and smoke-tested against the real 9.3f
DLL. Not yet tested in-game; the first run's log tells you what applies.
v2: carries the original's version/string resources (AIL_MSS_version()
now returns "9.3f"), logs startup calls, and records crashes in the log.
If a crash shows up right after "driver ready", set SpeakerLayout=5.1 or game.


Install
-------
1. Launch MCC with anti-cheat DISABLED (Steam: Play > "Halo: MCC Anti-Cheat
   Disabled"). Modified DLLs + EAC = no launch / no matchmaking.
2. In Halo 2's folder (...\Halo The Master Chief Collection\halo2), RENAME
   the game's original mss64.dll to mss64_orig.dll FIRST.
   Do not overwrite it - the proxy needs the original next to it, or the
   game crashes on its first audio call.
3. Then copy mss64.dll and mss64_tweaks.ini from this zip into that folder.
4. Play a mission for a minute, quit, and open mss64_tweaks.log.

Uninstall: delete mss64.dll / .ini / .log and rename mss64_orig.dll back
(or Steam "Verify integrity of game files").


Windows side (matters as much as the DLL)
-----------------------------------------
Headphones:
  - Sound settings > your headphones > Spatial sound: Windows Sonic for
    Headphones (free), or Dolby Atmos for Headphones / DTS Headphone:X.
  - Keep SpeakerLayout=7.1 in the ini. The virtualiser turns the 8 channels
    into binaural audio, so sounds behind you are actually heard as behind you.
  - Without spatial sound, a "Headphones" device makes Miles pick its
    2-channel headphone mode (it maps DSSPEAKER_HEADPHONE -> MSS_MC_HEADPHONES),
    so front/back cues are lost.
Speakers / AVR / soundbar:
  - Configure the device as 7.1 or 5.1 in Sound Control Panel > Configure.
  - Community report: Halo 2 MCC only produced surround for some users after
    switching 5.1 from "side" to "rear" speakers; forcing the layout here
    sidesteps that detection.
  - Over optical (S/PDIF) only 2 ch PCM gets through. Use HDMI/analog.


Reading the log
---------------
  "ERROR: ...mss64_orig.dll is missing"     -> step 2 above wasn't done
  "!!!! EXCEPTION ... at <module>+0x..."     -> crash location (send it over)
  "game request ... channels=0x2 [stereo]"  -> Halo 2 asked for stereo
  "driver ready: physical=8 ... (7.1)"       -> your override took
  AIL_set_sample_3D_position count > 0       -> Miles does the 3D panning,
                                                so Falloff/Rolloff/Spread apply
  AIL_set_sample_volume_pan / 51_volume_*    -> the game pans by itself,
                                                so PanWidth is the knob
  AIL_set_digital_master_reverb*             -> Reverb section applies
  "FAILED - out of voices"                   -> raise MixerChannels (128)
  AIL_enable_limiter(..., 1)                 -> game uses the -10 dB limiter;
                                                try Limiter=off


Suggested starting points
-------------------------
Spacious + still directional (default ini):
  SpeakerLayout=7.1, RolloffScale=0.85, MasterWetScale=1.15
More "big room":
  SpeakerFalloffPower=2.0, MinSpread=0.1, MasterWetScale=1.3, DecayScale=1.15
Max positional clarity (competitive):
  SpeakerFalloffPower=4.0, RolloffScale=0.75, MinSpread=0, MasterWetScale=0.9


Source
------
src/mss64_proxy.c and src/mss64.def. Build:
  x86_64-w64-mingw32-gcc -O2 -s -shared -o mss64.dll mss64_proxy.c mss64.def -static-libgcc

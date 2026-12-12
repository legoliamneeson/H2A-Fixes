H2A Stutter Fix 1.4.1 - Halo 2 judder, frame pacing, performance, shader + traversal stutter fix for Halo: The Master Chief Collection (PC)
=======================================================================================================================================

WHAT IT FIXES
  1.0: Halo 2 with Anniversary graphics judders whenever it isn't sitting on its own in-game frame cap.
  1.1: removes the per-frame CPU<->GPU stall behind that judder, so the CPU and GPU can overlap again.
  1.2: frame pacing - removes the remaining fine judder with VSync / VRR / external frame caps.
  1.3: shader cache warm-up - pre-compiles all of Halo 2's shaders in the background so the GPU driver
       doesn't have to compile them mid-game the first time an effect appears.
  1.4: shader precache - removes the hitches when new areas, enemies or effects appear (see below).
  1.4.1: leaving a level and starting another could leave Halo 2 unpatched (judder and uneven frame
       pacing back): MCC can swap halo2.dll for a fresh copy at the same address within milliseconds,
       which 1.4 missed. Loads / unloads now come straight from the Windows loader.

INSTALL
  1. Copy version.dll and H2AStutterFix.ini into  <MCC install>\MCC\Binaries\Win64\
     (an older H2AStutterFix.ini is upgraded automatically; your settings are kept).
  2. Launch MCC with Easy Anti-Cheat disabled (required for any MCC mod).
  3. Play Halo 2.
       F10 - fix on/off (stock behaviour when off)
       F9  - switch between Mode 3 (default) and Mode 1
       F8  - cycle Pacing 1 (default) -> 2 -> 0 (off)
       F7  - record 10 s of frame-pacing data to H2AStutterFix_pacing_*.csv
  Uninstall: delete version.dll (and the .ini/.log/.txt/.csv files it made).
  Supports halo2.dll build 2025.08.16.178512.1 only; on any other build it patches nothing and says so in
  H2AStutterFix.log.

SHADER PRECACHE (1.4)
  - What the hitches were: Halo 2 creates many shaders on demand, the first time a material or effect is
    drawn. All of its worker threads ask one shader cache for them, and that cache creates one shader at
    a time under a single lock (unpack it, then create it on the game's device: ReShade, its add-ons and
    the driver). When an area or encounter appears that needs 30-80 new shaders, every worker queues
    behind that lock and the frame waits 30-170 ms.
  - 1.4 remembers every shader the game had to create while you were playing, in
    H2AStutterFix_shaderlist.txt (kept between sessions). While the next level loads it creates those
    shaders ahead of time - on the same device and one at a time under the game's own lock, so ReShade
    and its add-ons see exactly what they would have seen - and hands them to the game instantly when it
    asks for them later.
  - It learns as you play: the first time you meet something new it can still hitch; the next time a
    level loads it is ready. The log shows "shader precache: N shaders ready" during loading and
    "precache: N handed out ready-made, M new ones learned" while you play.
  - ShaderPrecache=1 (default), 0 = off. Delete H2AStutterFix_shaderlist.txt to start learning again.

SHADER WARM-UP (1.3)
  - The first time you start MCC with this version (and again after each GPU driver update), a pass starts
    in the MCC main menu about 20 s after launch (or when you load a Halo 2 level, if that comes first).
    It unpacks the ~25,700 shaders in halo2\prebuild\shaders_2_cache\prebuild\*.sdc, creates each one once
    on the game's own GPU device and throws it away again, so the driver compiles it and keeps the result
    in its shader cache.
  - It runs at full speed while you are in menus, on a loading screen or in the pause menu, and drops to
    two lowest-priority threads while you are playing. Waiting in the main menu until the log says
    "shader warm-up: done" means it never runs during gameplay.
  - When it finishes it writes H2AStutterFix_shaders.txt (GPU + driver version + shader file sizes) and
    skips the pass on later launches until one of those changes. Delete that file to force a new pass.
  - Set the NVIDIA driver's shader cache big enough to hold it: NVIDIA Control Panel -> Manage 3D settings
    -> Shader Cache Size -> 10 GB or Unlimited.
  - WarmShaders=1 (default) once per driver, 2 = every launch, 0 = off.

SETTINGS
  Mode 3 (default) - no mid-frame GPU wait. Halo 2's occlusion queries are read back one frame later.
  Mode 1 - the 1.0 approach: keep the same-frame wait, but release the engine lock while waiting.
  Pacing 1 (default) - the game is given the display (present-to-present) frame time instead of its own
         uneven measurement. Pacing 2 (experimental) additionally starts each frame a fixed time after
         the previous present. Pacing 0 - off.
  HitchTrace=1 (not in the .ini by default) - diagnostic hitch tracer: writes H2AStutterFix_hitches.csv,
         _events.csv and _jobs.csv with what every Halo 2 thread was doing during each hitch. Costs some
         CPU; leave it off for normal play.

CAUSES (technical)
  Judder (1.0 / 1.1): the Anniversary renderer (halo2.dll+0x2DF190) busy-waits mid-frame for the GPU to
  finish its occlusion queries (halo2.dll+0x2E0233) while holding Halo 2's engine lock (halo2.dll+0x1AB18A8),
  which the game thread needs to start its next frame (halo2.dll+0x51BEB). 1.0 released the lock during the
  wait; 1.1 Mode 3 reads the queries a frame later so there is nothing to wait for.

  Fine judder (1.2): Halo 2 measures the frame time at the start of each frame (halo2.dll+0x6BF940). With
  VSync / VRR / an external cap the waiting happens inside Present, after a variable amount of work, so the
  time samples land unevenly while frames are shown evenly. 1.2 hands the game the measured
  present-to-present interval instead (smoothed, locked to real time).

  Shader compile stutter (1.3): Halo 2 ships its shaders precompiled (DXBC) and creates them on demand; the
  GPU driver has to translate each one the first time. 1.3 does that ahead of time on the game's own device.

  Traversal hitches (1.4): each frame Halo 2's game thread waits for render-prep jobs on its worker pool
  (jobs halo2.dll+0x2DCEB0 and +0x5DE9C0). Those ask the shader cache (halo2.dll+0x116130) for the shaders
  of every material they draw; a missing shader is unpacked and created under one lock
  (halo2.dll+0x118CDD, shader manager halo2.dll+0x1E8D510 + 0x1106EC), so with a burst of new shaders all
  workers queue there. Measured with the hitch tracer: the lock holder spent its time creating the shader
  (driver ~25%, ReShade add-on work ~70% on the tested setup, unpacking ~4%) while every other worker
  waited. 1.4 hooks the shader-create methods of the device the game holds (renderer halo2.dll+0x1E8D4E8,
  +0x7510), learns the shaders created during gameplay and creates them during the next load.

  Every patched location is byte-verified. The GPU wait call is redirected with an atomic 16-byte write,
  the occlusion hooks are aligned pointer swaps in the renderer's vtable, and the frame-time function's
  first 7 bytes are swapped atomically with other threads briefly suspended (Detours-style).

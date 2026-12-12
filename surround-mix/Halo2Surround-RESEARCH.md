# Halo 2 MCC surround-mix research

## Findings from the original audio design

Microsoft's Halo 2 audio design document distinguishes positioned effects from stereo/surround environment beds. It describes music, dialogue, obstruction, occlusion and reverb as separate parts of the mix. This supports preserving direct positions and shaping the room response separately. It is original Halo 2 design documentation, not a precise description of every MCC implementation detail. [Microsoft: Halo 2 Audio](https://learn.microsoft.com/en-us/halo-master-chief-collection/h2/audio/audiohome).

The Anniversary soundtrack was deliberately produced in multichannel surround. Copying every front channel into the rear speakers would alter that existing presentation. [Xbox: Rebuilding Halo 2's Soundtrack](https://news.xbox.com/en-us/2014/11/12/games-rebuilding-the-halo-2-soundtrack-from-the-ground-up/).

## Lessons from game mixing

IO Interactive and Intel's Hitman 2 paper explains how reverb communicates the source's surroundings, and why applying the listener's room indiscriminately can give misleading spatial cues. It also discusses controlling reverb direction and spread separately. This mod preserves Halo's room selection and decay rather than substituting Hitman's system or adding one uniform echo. [IO Interactive / Intel: Enhancing Reverb on Modern CPUs](https://www.intel.com/content/www/us/en/developer/articles/case-study/hitman-2-enhancing-reverb-on-modern-cpus.html).

CRI Middleware's surround-upmixing guide treats 3D sounds separately from remaining stereo ambience/music. It describes phase and downmix risks from stereo upmixing. The implemented change avoids phase manipulation and blanket stereo-to-rear duplication. [CRI Middleware: Upmixing with the Surrounder](https://blog.criware.com/index.php/2022/10/11/upmixing-with-the-surrounder/).

Dolby recommends testing different rendered endpoints and cautions against duplicating ambience into height channels. This project changes existing horizontal surround balance; it does not invent height metadata or claim Atmos output. [Dolby: Best Practices for Using Spatial Sound](https://professional.dolby.com/en-in/gaming/tutorial/best-practices-for-using-spatial-sound/).

## What was inspected locally

The provided mss64.dll and the installed game copy match SHA-256 **cd133a07cf8f804b373b76cbef02652e7fb71d75f603d4923c090dc2aed33142**, Miles 9.3f, x64. Halo 2's shared Miles initialization opens two drivers and configures their speaker reverb responses. The installed halo2.dll has PE timestamp **0x68a0f0f2**, image size **0x2a38000**, and reported build **2025.08.16.178512.1**.

The game uses speaker IDs 0,1,2,3,4,5 and, in 7.1, 9,10. Its reverb-control arrays are distinct from dry speaker gains. Local inspection found the wet array consumed by the reverb return and the dry array by source mixing. The proxy changes the wet array at that API boundary, preserving the dry array and existing central-channel values. Both audio modes are intended to use this common interface; listening tests of both modes are still required.

## Chosen adjustment

Default **SurroundReverbDb=2.0** increases the existing rear/side-to-front-left/right wet ratio by 2 dB. The affected gain vector is power-normalized; this preserves its sum of squared gains, not guaranteed acoustic loudness at the seat. Silent sends stay silent. Both central speaker entries, every direct level, positional panner, occlusion, room selection and decay setting are passed through.

This is a custom, deliberately modest tuning choice. None of the sources establishes that 2 dB is the correct value for Halo 2 or the AX5140Q. Reverb may become more enveloping, but preference, clipping, dialogue masking and compatibility must be assessed during gameplay. Lower values are available in the INI; 0 bypasses tuning.

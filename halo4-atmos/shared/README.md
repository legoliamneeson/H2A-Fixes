# MCC spatial renderer prototype

Run test.cmd for offline checks or test.cmd --device for an additional short silent Windows Spatial Sound test on the default console output. Requires clang-cl and the Windows SDK. No game files are loaded or modified.

Use stream.h from an MTA audio thread. Create one mcc::Stream per endpoint and call render repeatedly. The provider receives storage for 128 Voice entries and a frame count. Return the number populated. Supply unique nonzero IDs stable across blocks, finite 48 kHz mono float samples valid through the render call, and current listener-relative coordinates in metres (+X right, +Y up, -Z forward). Apply source attenuation upstream. Mark center dialogue explicitly. Do not infer dialogue from proximity. Keep the provider nonblocking. Recreate the stream on device loss or stream errors and retain the original mix as fallback.

The mixer ranks by peak, distance, elevation and movement with a retention bonus. Each selected voice fades between the object and bed over 20 ms. Slots are held through demotion. Bed gains are smoothed, center dialogue stays on the center channel, and no LFE is synthesized. The caller must preserve music, LFE and other untouched buses separately and avoid duplicating extracted voices. Peak control applies before OS rendering. A native 7.1.4 bed is required. The 128-object case is tested offline only.

## Halo 4 session ending 15:58:03

249 ready snapshots, 531 position rows, 300 distinct playing IDs and 62 events. Playback position succeeded three times. Candidate media links exist for 59 events, with 16 single candidates. The latest session did not start output capture. The older WAV contains the combined 7.1 mix.

Assuming listener forward, up and origin are consecutive triples, the maximum absolute forward/up dot product was below 0.0001. Projecting emitter minus origin onto up gave 100 rows above +1 and 77 below -1 in game units. These are sampled rows, not distinct audible voices. Verify handedness, scale and timing with controlled movement. Median listener log interval was 547 ms.

Integration still needs synchronized isolated PCM, a reliable voice-to-emitter mapping, dialogue classification and a way to remove only routed voices from the original output. Verify one isolated voice against the original mix before attempting replacement. No game adapter is enabled.

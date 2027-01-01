# HALO 0.9.82-K | Development sign-off

31 December 2026 | Accepted as the first RigX native DSP reference.
Public distribution is deferred until the family and integration reviews.
This sign-off preserves the Phase J audio implementation and 0.9.82 version.

## Decision and evidence

The project owner listened to the optimized Uni-Vibe clips and confirmed
that they retained the fullness and organic character of the earlier model.
This approval covers the Uni-Vibe listening comparison. It does not claim
blind preference, hardware equivalence or approval of every possible rig.

- [Source audit](RESEARCH.md), [bridge](CIRCUITS.md), [lamp and cells](OPTICS.md) and [Uni-Vibe implementation](IMPLEMENTATION.md) document the original evidence. Phase J supersedes earlier processing rates and gain settings.
- [Optical](TREMOLO.md), [Bias](BIAS.md), [Harmonic](HARMONIC.md) and [Pan and clock](PAN.md) document the other modes.
- [Phase I](QUALIFICATION.md) is the historical comparison. [Phase J](OPTIMIZATION.md) is the accepted reference. The new [standard](../STANDARD.md) governs future work.
- The [manifest](BASELINE_0.9.82.sha256) covers 37 numerical records and five LTspice decks. CTest reads normalized text hashes and compares fresh measurements separately. Raw simulation folders, private DI files and local audition copies stay outside Git.

## Verification

Windows x64 Release, Visual Studio 2022, MSVC 19.44.35230.0, Intel family 6
model 183. Full CTest passed 106 of 106 in 57.38 seconds. The regression
suite checked 7,983 rows. The 200 static buffer/rate/mode comparisons
were sample-identical. The monitored calls made zero C++ allocations.
HALO reports zero added latency and a four-second tail. Phase K rebuilt
the test target only. The Phase J standalone and VST3 remain current.

Compared with 6bc3fbf (0.9.81), the control declarations, host parameter
registration, MIDI Learn engine and serializer are unchanged. RigXNativeState
checks the five effect selections, the 15 slot-one host IDs and non-default
values through both a temporary .rigx file and plug-in state. It removes the
CC11 binding before each recall and verifies MIDI control after restoration.
These are in-process checks. A third-party DAW session was not exercised.

Run from the configured RigX root with Python 3.10 or newer available to CMake.

~~~powershell
cmake --build build-release --config Release --target RigXTests
ctest --test-dir build-release -C Release -j2 --output-on-failure
python -B tools/dsp/halo/verify_baseline.py
~~~

## Open engineering register

| Item | Current disposition | Recheck before public release |
|---|---|---|
| Existing presets | Chorus and Vibrato wet trims are -5.19 and -8.52 dB. Raw DI peaks were -1.20 and -1.44 dBTP respectively. | Listen at actual preset levels and check downstream drive in full rigs. |
| Stereo and output headroom | Mono-safe preserves the sum. Raw DI reached +3.89 dBTP there, +0.50 in Power and +0.20 in Optical. Reserve 6.1 dB plus intersample margin for hard pans. | Check final true peaks and fixed-point output at system level. |
| Callback budget | At 192 kHz / 32 frames, five of ten isolated Chorus runs had an over-budget callback. Use 128 frames while investigating. | Repeat in a DAW with driver dropout counters. Record hardware and background load. |
| Model scope | Circuit references are reduced behavioral models. High-frequency folding improved on the measured probes. | Retain the limitations in release notes. Require hardware measurements for claims of physical equivalence and broader sweeps for broadband alias claims. |

Next family is FORGE 0.9.83. Begin with a source audit and a frozen
pre-change operating-point and reactive-load baseline.

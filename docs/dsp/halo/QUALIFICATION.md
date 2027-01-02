# HALO 0.9.82-I | Qualification record

This is the archived Phase I record. The [Phase J update](OPTIMIZATION.md) describes the current DSP, regression targets and render folder. The Phase I report and CSVs remain unchanged.

Open [HALO-0.9.82-I.html](qualification/HALO-0.9.82-I.html) locally. Each voice expands to show frozen gain, phase, group delay, harmonics and modulation sidebands. This phase changes measurement code only. Phases F through H remain part of the local production source.

## Decision

Keep this build as the measured reference for future changes. Review three items before release.

1. The near-full-scale DI reached +6.68 dBTP on Vibrato, +3.26 dBTP on Chorus and +3.89 dBTP on Mono-safe. A floating-point over is a headroom warning. It does not establish clipping inside HALO. Compare input padding with output trim at matched loudness before changing presets. The private listening copies target -27 LUFS.
2. With a 0.9 peak, 9,001 Hz sine, the 20,997 Hz bin reached -37.90 dBc on Vibrato, -40.37 on Chorus and -49.90 on Bias. At 96 kHz the same bin fell below -100 dBc for these voices. This is consistent with third-harmonic folding. Inspect the nonlinear stages before deciding whether to oversample further. This single tone does not measure total alias energy or establish audibility.
3. Six of ten isolated 192 kHz / 32-frame Chorus runs exceeded 166.67 microseconds at least once. The maximum was 419.9 microseconds. No repeat exceeded budget at p99. Wall-clock timing includes scheduler interference. Test in the target DAW with driver dropout counters before assigning cause. Prefer a larger buffer during evaluation at 192 kHz.

## Reproduce

From the RigX root in a configured MSVC environment with Python enabled, build the Release targets, then run the full suite.

~~~powershell
cmake --build build-release --config Release -- /m:1 /nr:false
ctest --test-dir build-release -C Release -j2 --output-on-failure
ctest --test-dir build-release -C Release -R "RigXHalo(Qualification|Regression)" --output-on-failure
~~~

CTest fixtures create fresh candidate CSVs in the build directory. No user DI, LTspice installation or network access is needed. The comparison reads AUDIO_0.9.82-H.csv and five files in qualification. Each row key, schema and ordering must match. Absolute limits include 0.05 dB for carrier/RMS, 0.1 dB for frozen gain, 0.5 degrees for phase with wraparound, 0.1 sample for local group delay, and 1 dB for harmonic, sideband, IMD, fold and DC probes above -110 dB. See tools/dsp/halo/regression.py for all thresholds. These are regression tolerances chosen for this build, not hardware accuracy claims. Never automatically overwrite reference files from test output. Inspect and explain intentional deviations before accepting a replacement.

The 200-case buffer test compares the complete output for one static setting per mode across eight block sizes and five sample rates. Clock, stereo, changing controls and simultaneous instances have separate tests. The reported silence value is the last second of a digital impulse tail. It cannot characterize the noise of analog hardware. Frozen frequency response uses zero rate internally for analysis only. The 240 unique bins per snapshot are logarithmically spaced and rounded to FFT bins. At 650 Hz the two Harmonic branches are designed to match in magnitude after compensation.

## Offline diagnostics

Use the Visual Studio x64 developer terminal. Keep the timing benchmark separate from heavy builds. The DI scripts require FFmpeg, Git revision 6bc3fbf and the private 48 kHz mono RigX-DI-1.wav. Raw and matched recordings remain under build-release/halo-I-di. Only derived statistics belong in source control.

~~~powershell
cl.exe /nologo /O2 /EHsc /std:c++20 /Isource/dsp tools/dsp/HaloTiming.cpp /Fobuild-release/HaloTiming.obj /Febuild-release/HaloTiming.exe
./build-release/HaloTiming.exe
1..10 | ForEach-Object { ./build-release/HaloTiming.exe isolate }
python tools/dsp/halo/qualify_di.py
python tools/dsp/halo/di_windows.py
python tools/dsp/halo/report.py
~~~

The report generator renders this milestone's saved CSVs and review notes. New diagnostics need review before updating tables and narrative. The timing sample includes both channels of one HALO instance. The eight-instance stress pass checks numerical safety and allocation only. The LTspice comparisons reuse the original circuit-specific fixtures documented in CIRCUITS.md, OPTICS.md, TREMOLO.md, BIAS.md and HARMONIC.md. No hardware recordings were used as ground truth.

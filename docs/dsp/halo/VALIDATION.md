# HALO baseline | 2026-12-31

[Engineering standard](../ENGINEERING_STANDARD.md) / [Source audit](RESEARCH.md) / [Equations](EQUATIONS.md) / [Frozen 355-row CSV](BASELINE_0.9.81.csv)

## Reproduction

Production reference is commit 6bc3fbf757b96723585f55e152a85213ac199d7e and Halo.h Git blob 3e78b2b3a8a6b4b7fb755314177d28467dfcbfed. Use the Phase A bench with that header. The baseline is a record of prior behavior, not a reference pedal. Windows x64, Visual Studio 2022, MSVC 19.44.35230.0, C++20 Release. No audio interface or wall-clock timing involved.

From the configured checkout in a VS developer PowerShell with CMake and Python 3 available, run

~~~powershell
cmake -S . -B build-release -DRIGX_BUILD_TESTS=ON
cmake --build build-release --config Release --target RigXHaloBench RigXHaloTests -- /m:1 /nr:false
ctest --test-dir build-release -C Release -R RigXHalo --output-on-failure
python tools/dsp/compare_response.py docs/dsp/halo/BASELINE_0.9.81.csv build-release/halo-Release.csv --exact
~~~

After an intentional change, omit --exact and review the deltas. Do not overwrite the prior CSV. Build the other existing test targets before running the full suite on a new checkout.

## Conditions

- Direct stereo Halo.process, identical 0.25 peak cosine inputs, full Mix, free sine at 4 Hz, 650 Hz crossover, no expression, reset before every case. Settle 0.5 s, then measure 1 s. No amp, cab, graph or limiter.
- At each of 44.1, 48, 88.2, 96 and 192 kHz, run seven voices or switch positions at 65% depth and 1 kHz with blocks 16, 64, 127, 256, 512, 1024 and 2048. Include a final short block when required.
- For both Uni-Vibe settings, freeze the sweep at zero depth and run eleven frequencies from 40 Hz to 16 kHz at block 256. Zero depth is not bypass.
- Left carrier is the complex projection onto the input tone, normalized by input amplitude. Phase is its argument in degrees. RMS and peak are dB relative to sample value 1, DC is the signed mean. A moving carrier is not the full transfer function. Blank pan errors mean not applicable.

## Results and disposition

The Release suite passed 93/93. Two independently generated CSVs were byte-identical. All outputs were finite. Per voice and sample rate, complex carrier and RMS differences versus block 256 stayed within 1e-6. Peak dual-mono average error was 3.73e-8. Peak Power squared-sum error was 9.26e-9. These last checks are limited to the test stimulus.

| Frozen setting | Frequency | 44.1 kHz | 48 kHz | 192 kHz |
|---|---:|---:|---:|---:|
| Chorus carrier gain | 1 kHz | -16.437 dB | -16.447 dB | -16.499 dB |
| Vibrato carrier gain | 1 kHz | -1.624 dB | -1.624 dB | -1.623 dB |
| Vibrato phase | 16 kHz | 7.29 deg | 8.40 deg | 13.57 deg |

The 6.28 degree high-frequency phase spread is a regression comparison point for prewarping work. It is not an error relative to a measured pedal. The 1 kHz Chorus attenuation illustrates static cancellation at zero depth. No change to the zero-depth behavior was authorized here. No listening, CPU comparison, distortion fit, full sweep or hardware validation performed in A.

## Offline simulator gate

Run from the repository root in PowerShell with the installed Analog Devices LTspice. The existing script copies [the divider](../../../tools/ltspice/divider.cir) to a fresh working directory and checks for a nonempty raw file and log plus an average of 5 V within 10 microvolts.

~~~powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File tools/ltspice/Test-LTspice.ps1 -TimeoutSeconds 60
~~~

LTspice 26.2.1.3 on this Windows host timed out without a divider log or raw file. Retries included a workspace-local directory, an isolated INI, explicit batch run and alternate solver. The same symptom is recorded in the earlier FORGE review. The exact cause of the runner timeout remains unconfirmed.

**Interactive Windows batch check passed, 2026-12-31 17:39:46 local.** The user ran LTspice.exe -b divider.cir from Windows PowerShell 5.1. The deck matched the repository fixture by SHA-256. The LTspice 26.2.1 log reported normal solver, trapezoidal integration, 27 C, successful operating point and 5 V average from 0 to 1 ms in 0.063 s. The transient raw file was 29,272 bytes. This verifies desktop batch operation only. Automated execution in the restricted runner remains open. Before accepting reference fixtures, compare a frozen RC stage against an analytic transfer function. No self-generated DSP output may be used in place of a circuit reference.

Phase B completed the [desktop frozen-stage comparison](CIRCUITS.md).

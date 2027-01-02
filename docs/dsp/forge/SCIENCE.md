# FORGE 0.9.83-I measurement record

Historical protocol. [Phase J](REFINEMENT.md) supersedes the tone drain and regression reference.

The baseline records Phase H at bf73aec6afa27bf09531e21ea9d0c4eb0f4fde00
with the Phase I bench, Windows x64 MSVC Release, Core i7-14700F.
[Production scope](REALTIME.md) is 6L6GC, pentode, long-tailed pair.
No DSP changes. Regression reproducibility and circuit agreement are
separate decisions. **Hold technical sign-off for Phase J.**

## Findings

| Quantity | Result | Decision |
|---|---|---|
| G1 magnitude | All 75 closed-loop points within 0.5 dB. All 15 open-loop points outside. | Review driver and return transfer |
| G1 phase | 72 of 90 outside 5 degrees. Worst absolute error 49.51 degrees. | Trace time constants and polarity before fitting |
| Default sweep vs 192 kHz | 15 of 144 exceed 0.25 dB. Worst 1.854 dB at 16 kHz, 48 kHz Flat | Investigate high-frequency response |
| DC | Worst -95.89 dBFS across 80 drive cases | Within -90 dBFS limit |
| Overload | Worst final-window sample below 0.000010 across 40 cases | Settled in tested cases |
| Fold probe | At 44.1 kHz, 19.31 kHz input, -51.01 and -26.51 dBc at 0.125 and 0.75 peak | Investigate oversampling and filtering |
| FIR latency | 16 samples per active block | Retain PDC |

At 48 kHz open-loop 4 kHz error is -2.28 dB and -46.99 degrees.
Closed flat feedback at 4 kHz gives +0.03 dB and -11.59 degrees.
The archived G1 approximation and production model differ in topology.
No hardware agreement is implied. The default reactive 1010 Hz gain
falls from 3.41 dB at 0.01 peak to 3.04 at 0.5 and -0.98 at 1.
The first 1 dB compression crossing is bracketed between 0.5 and 1.
At 0.5 peak H2 and H3 are -39.92 and -33.67 dBc.

At 48 kHz the 200 Hz burst produces 17.24 V plate and 19.46 V screen
drop at 200 ms. At 300 ms the plate drop is 0.048 V and screen drop
is -0.36 V. The 96 Hz overload coupling state falls from 39.39 V
at cutoff to 0.47 V 100 ms later. The largest sampled flux magnitude
across rates is 1.853 against a model knee scale of 5. These probes
do not establish strong transformer saturation or hardware blocking accuracy.

## Reproduction

~~~powershell
cmake --build build-release --config Release --target RigXForgeScience RigXTests
ctest --test-dir build-release -C Release -R "RigXForge|RigXPower" --output-on-failure
python -B tools/dsp/forge/science.py build-release/forge-science-Release.csv
python -B tools/dsp/forge/check_baseline.py --phase-h
~~~

The Python 3.10+ test consumes the CTest fixture and writes a sibling
.g1.csv report. [Baseline](SCIENCE_0.9.83-I.csv) has 5,737 unique rows.
Missing, extra, duplicate and nonfinite values fail. Change thresholds
are 0.05 dB gain, 0.5 degrees wrapped phase, 1 dB spectra and levels
with a -110 dB floor, or 1% of max(0.01, absolute reference) otherwise.
These detect changes to this build. The stricter engineering decision
above uses the [validation standard](../VALIDATION_STANDARD.md).
Keep the archive immutable and review future candidates separately.
Timing and personal recordings are excluded from numerical regression.

## Protocol

- Host rates 44100, 48000, 88200, 96000 and 192000 Hz. Defaults are
  reactive, +6 dB drive, -3 dB output, bias 50, sag 35, NFB 45,
  presence 40 and depth 35 percent. Full scale is 1. Measure left
  after Output with right silent and checked for leakage. Reset between
  runs. Process 113 frames per call plus remainder. Discard 16 samples
  of fixed delay and retain the matching end via zero extension.
- Stationary probes warm up 200 ms then analyze 100 ms using coherent
  rectangular sine projections. Stepped 40 Hz to 16 kHz sweep at 0.01
  peak, load 0 reactive or 1 flat. Drive setting is input peak. H2
  through H10 use the 1010 Hz fundamental. Even, odd and total are
  root sums of squared amplitudes. Two-tone 700 and 1130 Hz use the
  listed peak per tone and reference 700 Hz. DC is absolute mean.
- G1 repeats the simultaneous 96, 1000 and 4000 Hz 10 mV tones and
  200 to 450 ms window. Drive and output 0 dB, full sag, reactive.
  Compare opposite secondary polarity at 20 V per output unit, 1.89 V
  per input unit. Open disables feedback, flat uses full feedback
  with both shaping controls off. The named shaping controls are full
  except edge uses 7.5% presence with full depth. Score the six 4 us
  references. Report the 2 us duplicate separately. No excluded bins.
- Fold tests use eight coherent HF tones, one at a time. Project
  harmonics 2 through 32 folded into 40 Hz to 20 kHz, excluding integer
  multiples of the stimulus. Sum squared magnitudes relative to the
  carrier. The same physical bins in a 384 kHz render are a control
  with no decimator or delay ambiguity. Worst-case controls were
  -131.33 and -121.43 dBc. This uses the same algorithm. Independent
  broadband alias validation and isolated harmonic reference checks
  remain open. Spur sums do not bound total alias energy.
- Bursts from reset use single-frame calls, full sag, drive, output
  and feedback at zero, 2.2 V peak at 40 and 200 Hz or 12 V at 96 Hz.
  Cut at 200 ms. Sample internal states every 10 ms through 600 ms.
  Coupling voltage includes normal high-pass motion. Stress uses
  37-frame steps, +30 dB drive, left 4 peak at 96 Hz, right -8 impulse,
  full depth, alternating sag and presence and periodic split changes.
  At 100 ms switch to silence, LTP, full sag and 7.5% presence.
  Key = 4 times load + 2 times high bias flag + full NFB flag.
  Tail peak spans the last 100 ms. Step is maximum left adjacent delta.
- [Timing](TIMING_0.9.83-I.csv) uses identical stereo 1010 Hz at
  0.5 peak for 250 ms per block size. Exclude first and partial calls.
  Check exact partition invariance, both outputs and C++ new including
  aligned allocation. For 48 kHz / 64, mean 46.86 us, p99 51.1 us,
  max 53.7 us against 1333 us. A preliminary 192 kHz / 16 run reached
  210 us against 83.33 us. Repeat peak 83.2 us. Investigate scheduling
  under sustained DAW load. Short wall-clock runs cannot guarantee deadlines.
- RigXPowerGraph covers serial through nested, state recall, 64-frame
  bypass and reactivation at all five rates. Bypass tolerance 1e-6.
  At 192 kHz only serial and cascade wet peaks shift one sample later.
  Standalone playing, live DAW sessions and hardware comparison remain open.

## Private DI check

Decode channel one of RigX-DI-1.wav to mono little-endian float32 at
48 kHz. Pass the file as the optional third argument after two fresh
output paths to RigXForgeScience. Repeat with a 0.125 input multiplier.
Each pass tests unity and 4 times its input for all 5,899,440 frames.
Default FORGE alone, no cab, normalizer or clipping. The original
input peaks near 0 dBFS. Output above unity requires downstream headroom.

| Input factor | Peak dBFS | RMS dBFS |
|---|---:|---:|
| 0.125 | -4.44 | -33.13 |
| 0.5 | -0.41 | -21.40 |
| 1 | +1.28 | -16.60 |
| 4 | +2.22 | -9.76 |

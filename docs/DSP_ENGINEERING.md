# RigX 0.9.8-A | Offline DSP validation

For each substantial DSP change, append a dated entry here before accepting it.
Keep the previous CSV with the review. Update the reference only after reviewing
the differences and recording the decision.

## Change record template

- Reference — link the paper, standard, engineering note or measured prior behavior and identify the relevant section.
- Hypothesis — describe the audible or numerical problem, expected direction and acceptance limits before editing.
- Measurement method — record source revision or hashes, settings, input levels, routing, sample rates, block sizes, build and reference machine. Include matched listening conditions when relevant.
- Outcome — link before and after reports, list measured deltas, CPU and latency costs, listening results, limitations and decision to keep, revise or revert.

## Reproduce from the configured RigX checkout

Run in a Visual Studio developer shell with CMake and Python 3.

~~~powershell
cmake --build build-release --config Release --target RigXDspBench RigXPowerTests
ctest --test-dir build-release -C Release -R "RigXDspMeasurements|RigXPowerCore" --output-on-failure
python tests/compare_dsp.py docs/DSP_BASELINE.csv build-release/dsp-Release.csv
~~~

Only compare successful runs. CTest replaces the build CSV. For separate runs,
pass a new output filename to build-release/Release/RigXDspBench.exe.
The comparator flags absolute changes above 0.01 in reported units, or 1e-7
for linear DC and block error. Phase wraps at 180 degrees. Levels below
−130 dBc or dBFS are grouped at that floor. These are review triggers,
not audibility thresholds. Timing varies with scheduling and is excluded.

## Protocol

- Default stereo PowerAmp and Ceiling, identical channels, fresh state per stimulus.
  Five rates from 44.1 to 192 kHz. Block 0 cycles 1, 37, 511, 13, 64 and 127.
  Compare every output sample of a 0.25 peak 1010 Hz sine with 64-frame rendering.
  Require error ≤1e-6, matching channels, finite outputs and zero intercepted
  C++ new calls during processing. The probe covers the rendering thread only,
  excluding direct malloc, locks, deallocation and driver behavior.
- Use a 0.01 impulse over 100 ms. Require peak position equal to declared delay.
  Project the response onto individual DFT bins, normalized to impulse amplitude.
  Phase includes latency. Group delay uses adjacent bins at ±10 Hz.
  For nonlinear processors this characterizes only the specified stimulus.
- Analyze the last 100 ms of 600 ms coherent tones. THD uses harmonics 2–10.
  THD+N uses full-band residual RMS after subtracting DC and the fitted carrier.
  IMD3 compares combined 5/8 kHz products with 6/7 kHz carriers at 0.125 peak each.
  Folded H3 checks one possible alias bin at Fs − 3f for f near 0.29 Fs,
  0.25 peak. It cannot quantify total aliasing. Silence is fresh-state RMS.
  Display floor is −240 dB. A full-scale sine measures −3.01 dBFS RMS.
- Independent 8×, 48-tap windowed sinc peak estimate on periodic segments.
  Ceiling stress uses a quarter-rate sine with samples ±0.8 and default −1 dB
  ceiling. Require −1.20 to −0.95 dBFS reconstructed. This is a diagnostic,
  without BS.1770 conformance claims.
- Callback timings cover only each node, after 100 ms warmup. Read the callback
  count before interpreting p99. For fewer than 100 samples it equals the maximum.
  Repeat longer runs on the same machine for performance decisions.

## 2026-12-31 | Establish measurement baseline

**Reference** — [ITU-R BS.1770](https://www.itu.int/rec/R-REC-BS.1770/en)
for reconstructed peaks, [DAFx 2016 on waveshaping alias reduction](https://dafx.de/paper-archive/2016/dafxpapers/20-DAFx-16_paper_41-PN.pdf)
for motivation, and the latency declarations in PowerAmp.h and spatial/Performance.h.

**Hypothesis** — Default processors preserve the declared impulse delay and produce
equivalent samples across block partitions. The comparator should detect a
one-sample regression.

**Measurement method** — Protocol above, Windows x64 MSVC Release on the development
machine. Working tree with pending changes. SHA-256 of PowerAmp.h
A6D820627E953E4378B54C81AE2802C486300C4D8C6129F2EAF7709C705D631C
and Ceiling.cpp E6B27E557759910B434F99B7F4E2A24C4AFB8D05ED23D87DD7D2CEA77ECD5919.

**Outcome** — [Baseline](PRE_G_DSP_BASELINE.csv) contains 815 rows. Repeat run had
zero flagged differences. All 90 partition comparisons had zero error.
Impulse peaks were 16 and 128 frames respectively at all rates. Ceiling measured
−1.036 to −1.029 dBFS on the stress signal. A synthetic edit from 16 to 17
frames at 48 kHz triggered exactly one flag. Retain as the first reference.
No production change or listening comparison. Full graph, NAM, IR, automation,
tail behavior and device deadline testing remain outside this baseline.

## 2026-12-31 | 0.9.8-B | Fully wet slot history and callback costs

**Reference** — The prior SlotProcessor::processBlock in source/core/GraphEngine.cpp
read and wrote the dry delay for every frame even though the stable wet path
returned before mixing it. See also ModelNode::process and collect in
source/core/ModelNode.cpp, JUCE AudioProcessorGraph::updateAudioThreadState
and the convolution engine handoff in juce_Convolution.cpp in the local JUCE checkout.

**Hypothesis** — Only the most recent latency frames can affect a future bypass.
Copying those frames directly into the ring should reduce memory traffic without
changing the delayed signal. For a 16-frame delay in a 64-frame callback,
stereo history writes fall from 128 to 32 floats and 128 dry scratch writes
are eliminated. Require delayed stereo samples within 1e-6, finite output,
no observed callback new/delete and no flagged A baseline changes.
Timing target is p99 below half the block period with zero over-budget calls.

**Measurement method** — Windows MSVC Release on the same development PC.
Build and run from RigX in a VS developer shell.

~~~powershell
cmake --build build-release --config Release --target RigXTests RigXDspBench
ctest --test-dir build-release -C Release -R "^RigXRealtime$" -V
~~~

RigXRealtime invokes the processor offline. Serial chain uses NAM Core A2,
PowerAmp, two synthetic 2048-frame IRs in Dual IR, Blue Chorus, Bucket Delay,
Ambient FDN and master Ceiling. Each configuration checks all 1300 callbacks
and times the last 1000. MIDI CC11 every 11 blocks exercises MIDI dispatch,
without a mapped automation sweep. Reload A2 at block 600, bypass and resume
power amp at 800 and 840, exchange IRs at 950, feed zero from 1100.
Loads complete between callbacks. Timing includes processing the handoff,
excluding file loading and setup. Test bypass separately with a stereo ramp,
one-frame transition and preceding writes of 1, 7, 15, 16, 17, 63 and 128 frames.
Release counters intercept ordinary, array and aligned C++ new/delete on the
calling thread. Direct C heap calls and third-party module heaps can escape them.

**Outcome** — [Three alternating before/after runs](REALTIME_BASELINE.csv)
cover 54,000 timed callbacks. RealtimeBefore is the saved pre-change test
executable. RigXTests includes the history optimization and extra diagnostics.
No observed allocations or frees. Maximum after-change p99 was 39.6% of budget.
At 48 kHz/64 the median of run medians was 139.9 µs before and 141.0 µs after.
No demonstrated whole-chain speedup. Keep the change for bounded history writes
and verified bypass behavior. All 28 targeted Release tests passed and the
815-row A comparison flagged no differences. That CSV tests nodes in isolation.
The ramp test directly covers the graph change.

The paired runs had four over-budget calls before and zero after. A separate
post-change CTest run exceeded budget at 96 kHz/32 on block 1168 during the
tail (408.9 µs vs 333.3 µs). The zero-overrun target remains open. Timing is
reported rather than used as a machine-dependent pass condition.

**Callback audit** — RigX state locks are in session handling. The reviewed
JUCE graph sequence and convolution engine handoffs use try-locks. NAM retires
captures for collection outside processing. GraphEngine scopes denormal suppression
around graph rendering. This inspection cannot exclude every wait in dependencies.
Next isolate 96 kHz/32 jitter with longer driver-backed runs and scheduling
traces. Concurrent editor changes, arbitrary hosted plugins, sustained parameter
automation and device dropouts remain unvalidated.

## 2026-12-31 | 0.9.8-C | Oversampling and latency

**Reference** — Kahles, Esqueda and Välimäki,
[Oversampling for Nonlinear Waveshaping: Choosing the Right Filters](https://aes.org/publications/elibrary-page/?id=20485).
The local JUCE juce_Oversampling.cpp initProcessing calls updateDelayLine.
GraphEngine.cpp queries slot latency at construction and again after preparation.
Ember.h already primes its oversamplers before that first query.

**Hypothesis** — Initializing the drive high-quality FIR path for one frame at
construction should stabilize reported latency without changing prepared output.
Higher oversampling should reduce in-band nonharmonic energy under strong drive.
Require stable latency, calibrated spectra, finite matching stereo, no intercepted
new/delete and at least 3 dB reduction from 2× to 4× where the 2× residual
exceeds −60 dBc. The latter is a local regression guard based on the first
measurements, not a perceptual standard.

**Method** — MSVC Release, development PC. From the configured checkout run

~~~powershell
cmake --build build-release --config Release --target RigXTests
ctest --test-dir build-release -C Release -R "^RigXAliasing$" -V
~~~

Compare build-release/aliasing-Release.csv with [original aliasing baseline](PRE_G_ALIASING_BASELINE.csv).
Each row is one stereo node, 64 frames per call at 44.1, 48 or 96 kHz.
Verdant, Yellow Drive, Velvet, Riot and Chainsaw use normalized drive 0.45
and 0.85 at 2×, 4× and experimental 8×. Ember uses 2× and 4× with hard clip,
silicon and foldback, the same normalized drives, global wet 100%, auto match
off and default band mixes. PowerAmp uses its default settings at fixed 4×
(−1 in the drive column means default). No cab or downstream filtering.

Generate a 0.25 peak sine at an odd FFT bin near 480, 2110 or 5170 Hz.
Warm up for at least 1/3 second, time 192 calls and analyze the last coherent
4096 samples with a rectangular window. The median time includes node processing
only. Reference the root sum of squared bin magnitudes in 20 Hz–20 kHz to
the fundamental. Report harmonic bins separately from the remaining bins.
Calibration uses known −20 dBc harmonic and −40 dBc unrelated components.
The residual can include modulation, settling and numerical noise, and misses
aliases coinciding with harmonics. This is neither an audibility metric nor a
pure alias measurement. Compare quality modes at the same host rate and bin.

**Outcome** — Before priming, the five pedals reported 60 frames before prepare
and 61 after, or 64 and 65 in the experimental path. All 270 pedal cases now
agree before and after prepare. Ember and PowerAmp remained at 61 and 16.
Across 315 rows all carrier, harmonic and residual values matched the pre-fix
CSV at recorded precision. All 55 qualifying 2×/4× pairs improved by at least
4.17 dB. All 22 targeted tests passed. The 815-row A report had no flags.

For 4× residual above −80 dBc, median paired reductions at 8× were 36.23 dB
for Verdant (2 cases), 27.08 for Yellow Drive (3), 16.38 for Velvet (8),
11.55 for Riot (13) and 9.12 for Chainsaw (17). Per-pedal median cost ratios
for these subsets ranged from 1.83 to 1.89. The experimental path adds four
samples. Keep the latency fix and existing production factors and presets.
Retain 8× for tests only. No listening comparison, NAM model characterization
or feedback-effect sweep was performed. Prioritize matched DI tests through
a cabinet on Chainsaw and Riot before proposing a new quality mode.

## 2026-12-31 | 0.9.8-D | Filter sweeps, modulation and event timing

**Reference** — [Measured before and after](AUTOMATION_BASELINE.csv).
In source/core/NativeEffects.cpp, BucketDelay::process previously checked the
tap crossfade only once per call. In source/core/MidiLearnEngine.cpp, process
previously consumed all events before applying the final mute state to the
whole chunk. JUCE SmoothedValue::applyGain advances one gain value per stereo
frame. RigX uses a 20 ms delay crossfade and a 5 ms mute ramp.

**Hypothesis** — Given identical input and control timestamps, output should
match within 1e-6 per channel regardless of partitioning. Check that each
render remains finite, produces signal, stays below a loose 2.0 peak guard for
this test input, and incurs no intercepted C++ heap activity. Preserve existing
fade durations. Start a queued delay change on the first sample after the
previous fade ends. Apply the previous mute envelope up to each MIDI edge.

**Method** — Windows MSVC Release. From a Visual Studio developer shell run

~~~powershell
cmake --build build-release --config Release --target RigXTests
ctest --test-dir build-release -C Release -R "^RigXAutomation$" -V
~~~

The test writes build-release/automation-Release.csv. The saved report adds
three before columns to the same rows. At 44.1, 48, 88.2, 96 and 192 kHz,
render one second of 233 and 1531 Hz tones with a silent final quarter.
Use unequal opposite-polarity channels. Compare a 16-frame reference with
64, 1024 and irregular (block 0) partitions. Split all renders at the same
control edges from 200 ms until about 667 ms, spaced floor(Fs/137)+3 frames
apart. Test fixed and moving controls. Sweep Contour Mid 1 across 20 Hz to
20 kHz, Q 0.3 to 8, ±18 dB and toggle cuts. Exercise chorus stereo, Dimension
mode, flanger travel and feedback, phaser resonance and delay time/range.
Max step includes the input stopping and is descriptive, not a click detector.

Separately compare MIDI mute on 0.125 constant stereo input in 16 and 64
frames against single-frame processing, using momentary CC20 edges at samples
37, 57, 109 and 1147. The first two edges share a 64-frame chunk. Check onset
at 37, full mute and recovery. Other learned knobs retain their existing
chunk-based control rate. This is an offline node and MIDI envelope test,
not validation of a specific DAW's automation delivery.

**Outcome** — All 15 moving Bucket Delay and 10 mute comparisons failed before
the fix. Peak absolute differences were 0.171754807 and 0.0335227922 respectively.
Afterward all 190 comparisons had zero peak and RMS error. The other 165 rows
retained their recorded metrics. Keep both timing changes. No filter redesign,
new delay buffers or graph subdivisions. The delay adds one per-frame target
check and mute checks state after MIDI events. No latency was added.
No listening test or isolated CPU delta measurement was performed.
The repeated CSV was byte-identical. All 42 targeted tests passed and the
815-row DSP comparison raised no flags. The informational whole-rig timing
probe recorded 440.1 µs against 333.3 µs at 96 kHz/32, block 600 (A2 reload).
This single observation does not establish causation. The B timing issue remains open.

## 2026-12-31 | 0.9.8-E | Gain staging and numerical integrity

### Fault containment

**Reference** — The original Contour recurrence in source/core/NativeEffects.cpp
and the low-band accumulator in source/core/ModelNode.cpp retain previous state.
A non-finite sample can persist after subsequent inputs become valid.
See tests/GainTests.cpp for the reproducer.

**Hypothesis** — Replacing only NaN and positive or negative infinity at signal
boundaries should preserve finite neighbors and floating-point headroom. Require
zero invalid output samples, return to 0.125 within 1e-6, no intercepted C++
heap activity, and unchanged baseline levels for finite stimuli.

**Method** — Windows MSVC Release, 48 kHz, 64 frames. Inject three faults at
frame offsets 7, 13 and 29 of block 24 in 96 blocks, separately at the processor
input, direct graph input and an injected slot output before Contour and the
master limiter. Also inject an invalid sample from a synthetic unity capture
before its tone filter. Check exact neighbor preservation with +2 and −3.
Check default serial, 2–8 parallel, cascade and nested paths at +2. Set eight
parallel blends to unity and verify a coherent sum of +16 with master off.
Invert four paths and check cancellation within 1e-6.

**Outcome** — The three graph runs each produced 8,940 non-finite samples
before the fix and zero after. The unity capture recovered after the injected
fault. Keep guards before input metering and tuning, at direct graph input,
after wet slots, before the capture tone filter and after graph/backing sums.
These scans add work but no lookahead. They isolate invalid output without
repairing defective third-party internal state. Very large finite signals can
still overload individual nonlinear stages. The 33 targeted tests passed and
all 815 A rows matched within tolerance. The separate nine-configuration
whole-rig test saw no intercepted allocations, frees or late callbacks.
At 48 kHz/64 median was 142.2 µs and p99 233.7 µs. At 96 kHz/32 maximum was
324.1 µs against 333.3 µs. One offline pass does not close the B timing issue.

### Calibration and factory levels

**Reference** — [ITU-R BS.1770](https://www.itu.int/rec/R-REC-BS.1770/en),
FFmpeg 8.1.2 ebur128 with true-peak measurement, local interface_profiles.json,
NAM metadata and RigSerializer interface bounds. ModelNode applies input trim
plus interface minus capture dBu for ordinary amp settings within gain limits.
Each gain conversion is separately clamped to ±24 dB. Test an 18 dBu unity
capture with 12, 14, 18 and 24 dBu interface settings. All passed. The 27 amp
slots in 25 presets use 12 dBu interface settings and five 15 dBu models.
RigX's AXE I/O instrument profile specifies 14 dBu at minimum gain without
pad or boost. Its modeled offset is −1 dB vs the presets' −3 dB before trim.
These are saved settings, not physical measurements of a connected interface.

**Hypothesis** — The finite-sample safeguards should preserve measured factory
levels. Compare preset spread at multiple levels before considering trims.

**Method** — Run in the configured checkout with FFmpeg and Python on PATH.

~~~powershell
cmake --build build-release --config Release --target RigXTests
ctest --test-dir build-release -C Release -R "RigXGainIntegrity|RigXCalibration|RigXFactory" -V
python tests/factory_levels.py build-release/Release/RigXTests.exe build-release/factory-levels.csv
~~~

Render each preset from fresh state with its saved master limiter enabled.
After 46 silent blocks, use four seconds of identical stereo 110 Hz bursts
with second and fifth harmonics repeated every 500 ms. Normalize input peaks
to −24, −12 and −6 dBFS. Measure 48 kHz stereo float output, 256 frames per
block. Scan the same four seconds for every preset, excluding any later tail.
FFmpeg reads temporary raw files. The report contains integrated LUFS, true
peak in dBTP and signed deviation from each level's median.

**Outcome** — [Factory measurements](FACTORY_LEVELS.csv) were byte-identical
before and after the fix at reported precision. No waveform identity claim.

| Input peak | Median LUFS | Range LUFS | Within ±1 LU | Highest dBTP |
|---|---:|---:|---:|---:|
| −24 | −25.5 | −34.6 to −18.3 | 3/25 | −11.0 |
| −12 | −18.4 | −23.4 to −15.7 | 16/25 | −1.0 |
| −6 | −17.0 | −18.6 to −12.7 | 14/25 | −1.0 |

Keep existing gain and master defaults. At −12 dBFS, Cathedral of Dust was
5.0 LU below the median and Copper Bloom 2.7 LU above. The quietest and
loudest presets changed at −6 dBFS. Before trimming, repeat with matched
real DI takes grouped by intended preset role, including sustained and
percussive playing. The synthetic test alone cannot establish musical balance.

## 2026-12-31 | 0.9.8-F | Phase, path alignment and cabinet bypass

**Reference** — RoutingPlan::make defines branch order. SlotProcessor bypass
continues dry history and calls resetTail once wet gain reaches zero.
IRLoaderNode previously inherited the empty resetTail and stopped processing
when Baked cab reached dry. See source/core/BuiltInNodes.cpp and
tests/PhaseTests.cpp. The frequency references below follow from summing
two impulses and the local JUCE LinkwitzRileyFilter implementation.

**Hypothesis** — PDC should align each stereo channel to the longest route,
including the optional 128-frame master delay. A completed cabinet bypass
should discard old convolution and filter memory. Preserve IR onset, polarity
and active frequency response. Require exact integer arrival and less than
1e-6 peak absolute error for delayed unity, null and cabinet comparisons.

**Method** — Use the configured Windows MSVC Release checkout.

~~~powershell
cmake --build build-release --config Release --target RigXTests
ctest --test-dir build-release -C Release -R "^RigXPhase$" -V
~~~

The report is build-release/phase-Release.csv. Compare against
[PHASE_BASELINE.csv](PHASE_BASELINE.csv). Layout 1 is serial, 2–8 parallel,
9 cascaded dual and 10 nested dual. Test 44.1, 48, 88.2, 96 and 192 kHz,
master off and on, blocks of 16, 64, 512 and an irregular cycle of
1/7/37/127/511/13/63 frames (block 0). Place independent fixed delays at
section starts. Use a separate longest-path formula, channel-specific impulses
and deterministic stereo samples, bypass at 1024 and resume at 2048. Check
the graph and host-facing processor delay before rendering and after removal.

At 44.1 kHz, combine a 7-frame VST3 probe and 1024-frame unshifted Transpose
at 50% mix on one branch with the dry leg of the rate-converting NAM A2 pedal
on the other. Check the constructive sum before reversing polarity on the
second branch. Arrival −1 means no detectable pulse in the null.

Project an 8192-frame impulse response onto 12 frequencies for the summed
1 kHz crossover outputs before mixer gain. Require magnitude within 0.0001
of unity and complex response within 0.0001 of −1 at crossover. At 48 kHz
blend two half-amplitude synthetic cabinet impulses equally, spaced eight
samples apart. Compare with 0.25 times (1 + exp(−j 2π f 8 / 48000)).
Repeat with coincident impulses and one polarity inverted. Blank phase denotes
magnitude at or below 1e-6. The magnitude display floor is −180 dB.

**Outcome** — All 400 routing cases arrived on the predicted frame. Peak
reference error was 1.49e-8. The mixed sum arrived at 1031 frames and the
inverted result was below 1e-6. The crossover sum was flat in magnitude at
the measured points, with 180 degrees of phase rotation at 1 kHz. Mixing
that sum equally with an unfiltered parallel copy can cancel that frequency.
The offset cabinet pair produced predicted nulls at 3, 9 and 15 kHz.
Keep intentional filter phase and file offsets intact.

With a 2048-frame cabinet IR containing a single 0.5 tap at frame 1792, inject
a pulse in block 1, bypass in block 2, resume in block 64 and inject a second
pulse in block 112. Before the fix the old pulse returned at 0.5 peak after
slot bypass and 0.400520 after Baked cab. Both now measure zero. Fresh pulses
still arrive at frame 1792 relative to input. Keep the one-time reset of both
convolvers and four filter histories on full bypass. No added latency or
intercepted C++ heap activity in the routing and bypass checks. Reset work
scales with IR length. Very long files and physical DAW round trips were
not benchmarked. The NAM dry alignment test does not characterize the phase
of a nonlinear wet model.
All 44 targeted Release tests passed. The A comparator flagged no differences
among 815 rows. All 482 shared routing and frequency rows matched the
pre-fix report exactly. The F report also contains the two mixed-path rows
and the two corrected cabinet recovery rows.

## 2026-12-31 | 0.9.8-G | FORGE model response and overload recovery

**Reference** — [FORGE model specification](POWER_AMP_TSM.md), the normalized
surfaces in source/dsp/PowerAmpTables.h and the [passive AC deck](../tools/ltspice/forge-load.cir).
[Measured comparisons](FORGE_RESPONSE.csv) include original, coil-only and
final results. LTspice 26.2.1 batch runs timed out without a simulation log
or raw response, including the divider smoke test. No calibrated tube circuit
or hardware secondary waveform was available. Results below measure internal
consistency against a design target. They do not establish physical tube,
transformer, speaker or amplifier accuracy.

**Reproduce** — In a configured Windows MSVC developer shell run

~~~powershell
cmake --build build-release --config Release --target RigXForgeBench RigXPowerTests RigXTests
ctest --test-dir build-release -C Release -R "RigXForgeResponse|RigXPower" -V
~~~

The offline C++20 benchmark writes build-release/forge-Release.csv. Its value
column corresponds to after in the comparison report. Tube IDs 0–3 are EL34,
6L6, EL84 and KT88. Wiring 0/1 selects pentode/triode, split 0/1 selects
long-tailed pair/cathodyne, load 0/1 selects reactive/flat. Drive is in dB,
output is fixed at −3 dB. Bias, sag, NFB, presence and depth use percent.
Supply states are normalized model values. Measurements use single-channel
excitation and require a silent opposite channel, finite bounded output and
no intercepted C++ allocation. No real-time telemetry or simulator dependency.

### Reactive load

**Hypothesis** — The sampled one-pole coil shelf loses gain at lower host rates.
A trapezoidal integrator prewarped at 4.2 kHz should keep the isolated load
within 0.01 dB and 0.12 degrees of the continuous target at the probe points.

**Method** — Excite the actual 4× load section with an impulse and evaluate
the complex response over 100 ms at 17 frequencies from 40 Hz to 20 kHz.
Scale the normalized output by 8 ohms. Independently solve the series sum
of an 8 ohm resistor, a parallel RLC resonator (92 Hz, Q = 1/0.6, resistance
8 × 0.25 / 0.6 ohms) and an inductor shunted by 1.76 ohms (4.2 kHz corner).
The nominal 8 ohms is a normalization choice. This test excludes tube, NFB
and oversampling filters. Component values are listed in the AC deck.

**Outcome** — Maximum absolute errors by host rate across the sampled points.

| Hz | Original dB | Revised dB | Original degrees | Revised degrees |
|---|---:|---:|---:|---:|
| 44100 | 0.109461 | 0.004716 | 0.38643 | 0.07750 |
| 48000 | 0.100875 | 0.003985 | 0.35518 | 0.06526 |
| 88200 | 0.055785 | 0.001185 | 0.19367 | 0.01915 |
| 96000 | 0.051334 | 0.001001 | 0.17796 | 0.01616 |
| 192000 | 0.025899 | 0.000572 | 0.08905 | 0.00403 |

### Triode feedback stability

**Hypothesis** — A two-sample alternating component in the oversampled return
can sustain itself through plate and screen coupling even as decimation hides
it. The mean of the last two internal returns has a zero at internal Nyquist.
Apply it before both the feedback shelves and plate calculation, blended by
the existing wiring ramp. Preserve the pentode return and 16-sample latency.

**Method** — At 48 kHz cross four voices, both wirings, both splitters,
both loads, both bias endpoints and both sag endpoints. At the other four
rates target EL34/EL84 triode, long-tailed, reactive, maximum bias and both
sag endpoints. All 144 tests use +30 dB drive, 100% NFB and zero presence
and depth. Apply ±2 pulses changing sign every 37 frames for 100 ms, then
1.4 s silence. Require every output magnitude from 350 ms after release
below 1e-4, and the final 128 samples of the internal 4× return below 1e-4.
Record their alternating projection and peak relative to numerical unity.
The reported internal units are normalized, not an audible output level.

**Outcome** — The coil-only build failed the initial output gate at −76.87 dBFS.
Extending observation exposed persistent internal activity. A separate build
using the original equations replicated all 3,830 original common rows.
Internal failures were 22/144 original, 23/144 coil-only and 0/144 final.
Worst final internal peak was −118.33 dB relative to unity. Keep both
changes together. This stress matrix does not constitute a formal stability
proof over all interpolated settings.

### Drive, attack and recovery

**Method** — For drive use a 0.125 peak 1 kHz tone, seven settings from −12 to
+30 dB, 200 ms settling and a 100 ms analysis window. THD uses harmonics 2–10
relative to the carrier. At 48 kHz compare bias 0/50/100 at two peak levels
(0.05 and 0.001) for both wirings, splitters and loads. Test 90 Hz, 1 kHz and
6 kHz feedback responses at 0.025 peak. Require presence and depth to have no
effect at zero NFB. Pluck is a 100 Hz decaying harmonic burst after 200 ms
idle. Measure latency-aligned 10 ms windows. For recovery, a 1 kHz probe
steps from 0.025 to 0.65 for 200 ms then back to 0.025. Negative time denotes
loud windows in dBFS. Nonnegative windows are relative to the pre-burst probe.

**Outcome** — At 48 kHz with default 6L6, 35% sag, the probe was 0.662 dB
below its original level in the first 10 ms, 0.182 dB down at 100 ms and
0.048 dB down at 200 ms. At maximum sag these deficits were 2.300, 0.453
and 0.111 dB. Maximum measured pre-release pluck peak change was 0.00057 dB.
The largest small-signal THD shift was from −103.33 to −96.21 dBc at 0.001
input. No perceptual conclusion follows from these figures. Real preamp
recordings, matched listening and held-out circuit or hardware fixtures remain open.

**Regression decision** — Rebuilt all Release test targets and passed 91/91
CTest cases with the original 350 ms output gate and the additional internal
gate. Preserve [prior A](PRE_G_DSP_BASELINE.csv) and [prior C](PRE_G_ALIASING_BASELINE.csv)
alongside the updated current baselines. The original A comparator flagged
105/815 rows, all in PowerAmp. Maximum impulse magnitude change was 0.1011 dB
and phase change 0.339 degrees. The 1010 Hz THD change was at most 0.038 dB.
The C probe showed up to 0.148 dB more residual in a PowerAmp test (−80.45
to −80.31 dBc). All 306 non-PowerAmp C cases matched excluding timing.
No added latency, allocation or changed parameter IDs. Accept these changes
for improved load agreement and elimination of observed period-two behavior.
The 48 kHz/64 isolated median was 31.2 µs vs 29.9 µs in A, an indicative
comparison across runs. The separate whole-rig probe recorded 452.5 µs at
96 kHz/32, over 333.3 µs at the block 600 NAM reload. Keep the B issue open.

## 2026-12-31 | 0.9.82-A HALO source audit and baseline

Adopt the [analog engineering standard](dsp/ENGINEERING_STANDARD.md) and
[measurement protocol](dsp/VALIDATION_STANDARD.md). The [source audit](dsp/halo/RESEARCH.md)
identifies a 1000-fold discrepancy in the third phasing capacitor.
The [baseline and procedure](dsp/halo/VALIDATION.md) preserve the prior
carrier, phase and gain behavior for review before any model change.
Production DSP and latency are unchanged. LTspice passed the desktop divider check. Restricted runner execution remains open.

## 2026-12-31 | 0.9.82-B Uni-Vibe reconstruction

The [fixed-light bridge and simulation record](dsp/halo/CIRCUITS.md) covers
four phase stages, two capacitor interpretations and independent resistance
test cases. Desktop LTspice agreed with the equations at all 4,025 complex
response points. Retain the 470 pF DAFx reference. No production changes.
The optical trajectories and physical pedal response remain unvalidated.

## 2026-12-31 | 0.9.82-C HALO optical dynamics

[Model, estimates and transient comparison](dsp/halo/OPTICS.md). The offline
C++ bank agrees with a behavioral LTspice reference within 0.038% resistance
error across five rates. The Phase B bridge passed 1,920 snapshots. Release
CTest passed 96/96. Dynamic hardware calibration and production integration
remain open. Production DSP, CPU and latency are unchanged.

## 2026-12-31 | 0.9.82-D Uni-Vibe integration

[Implementation, measurements and open risks](dsp/halo/IMPLEMENTATION.md).
The live HALO node uses the Phase B bridge and Phase C optical model.
98/98 Release tests passed. Fixed delay remains zero. HALO tail allowance
is four seconds. Keep high-rate CPU optimization and listening review open.


## 2026-12-31 - HALO 0.9.82-E

[Optical Tremolo](dsp/halo/TREMOLO.md) passed the behavioral LTspice comparison across five sample rates and all 99 Release tests passed. Hardware calibration remains open.

## 2026-12-31 - HALO 0.9.82-F

[Tube Bias Tremolo](dsp/halo/BIAS.md) uses an analytical push-pull transfer
and a common grid lag. A 501-point LTspice fixture checks three drive
levels at five sample rates. The tube parameters are extrapolated from
a lower-voltage data sheet operating point. Hardware calibration remains open.

## 2026-12-31 - HALO 0.9.82-G

[Harmonic Tremolo](dsp/halo/HARMONIC.md) models the loaded 6G4-A
frequency split. LTspice checks both branches and their sum and
difference. HALO applies its own carrier compensation and depth law.

## 2026-12-31 - HALO 0.9.82-H

[Stereo Auto-Pan and shared modulation](dsp/halo/PAN.md) covers unequal
stereo, partial Mix, transport changes, tap boundaries and expression.
The new equations supersede the Phase A pan analysis for this build.

## 2026-12-31 - HALO 0.9.82-I

[Qualification procedure](dsp/halo/QUALIFICATION.md) and
[measurement report](dsp/halo/qualification/HALO-0.9.82-I.html).
The regression baseline preserves Phase H voicing. Review true peak,
high-frequency foldback and short-buffer timing before release.

## 2026-12-31 - HALO 0.9.82-J

[Optimization record](dsp/halo/OPTIMIZATION.md). The Phase I data remain
available as an independent reference. Regression now checks the current
outputs and requires fold reduction, normalized response and harmonic
continuity against the Phase I measurements.

## 2026-12-31 - HALO 0.9.82-K

Accepted the Phase J voicing for development after the owner's Uni-Vibe
listening review. All 106 Release tests passed. The [sign-off](dsp/halo/SIGNOFF.md)
records compatibility, the frozen reference set and unresolved risks.
Use the [family standard](dsp/STANDARD.md) for FORGE and later families.
Public release remains deferred.

## 2027-01-01 - FORGE 0.9.83-A

[Source audit and review](dsp/forge/AUDIT.md) against 1c7a292. All 5,318
historical response rows matched. The new idle test checked 72 normalized
operating points. All 107 Release tests passed. Preserve the current
runtime while selecting a 6L6GC model against published AB1 data.
The normalized table has no established physical current calibration.

## 2027-01-01 | FORGE 0.9.83-K

[Development sign-off](dsp/forge/SIGNOFF.md) accepted the Phase J 6L6GC
pentode / long-tailed pair path with both loads. Six owner listening
approvals and 120/120 Release tests passed. The next family is FOUNDRY.

## 0.9.831-A | FOUNDRY source audit

[Source audit and native-rate baseline](dsp/foundry/AUDIT.md). Windows
x64 Release passed 121/121 tests. Seven tagged fixtures matched the
pinned core at 48 kHz. Two legacy examples lack a usable rate. No
production audio or preset changes in this phase.

## 0.9.831-B | FOUNDRY neural inference and channel isolation

[Inference measurements and routing contract](dsp/foundry/INFERENCE.md).
Both A2 widths passed synthetic and guitar DI comparisons. Legacy Mono Sum
and three additional channel modes passed graph tests. Restoring the
equal-latency AIDA-X/NAM crossfade resolved a model swap regression.
Windows x64 Release passed 124/124 tests. Calibration is next.

## 0.9.831-C | FOUNDRY metadata and output fidelity

[Gain contract and tests](dsp/foundry/CALIBRATION.md). Windows x64
Release passed 124/124 including the extended RigXCalibration test.
New slots use Metadata and Raw. Existing rigs recall Legacy and Raw.
Check Linear IR conversion separately during sample-rate qualification.

## 0.9.831-D | FOUNDRY sample rate conversion and latency

[Measurement protocol and results](dsp/foundry/RATES.md). All 125
Windows x64 Release tests passed. Nine converted rate pairs met the
probe limits. Graph latency and bypass alignment passed six pairs.
A one-tap Linear model matched upstream Core at five rates.

## 0.9.831-E | FOUNDRY signal integrity

[Signal path, DC management and measurements](dsp/foundry/INTEGRITY.md).
Windows x64 Release passed 126/126 tests. Neutral A2 graph output
matched the independent capture render on both channels of the DI
comparison. The optional 5 Hz DC blocker defaults off.

## 0.9.831-F | FOUNDRY real-time safety and recall

[Lifecycle and timing results](dsp/foundry/LIFECYCLE.md). Release
passed 127/127. Tested concurrent model replacement, load supersession,
rate recovery and missing-asset delay preservation. DAW recall waits
for worker preparation on the message thread.

## 0.9.831-G | FOUNDRY routing and regression

[Routing matrix and timing](dsp/foundry/ROUTING.md). Windows x64
Release passed 129/129. All 60 routing probes passed. Isolated FOUNDRY
met all measured deadlines. Eight full-chain misses at 96 kHz remain
open for live-host investigation.

## 0.9.831-H | FOUNDRY development sign-off

[Listening review and technical decision](dsp/foundry/SIGNOFF.md).
Seven owner approvals and 130/130 Release tests passed. Carry the
full-chain 96 kHz timing investigation into 0.9.833. BAFFLE is next.

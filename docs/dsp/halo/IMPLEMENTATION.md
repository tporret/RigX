# HALO 0.9.82-D | Uni-Vibe audio implementation

Development build 0.9.82, Windows x64, MSVC Release. [Phase B](CIRCUITS.md) supplies the fixed-light reference. [Phase C](OPTICS.md) supplies the optical model. The current pedal is circuit derived with simulation checks on those two subsystems. No physical unit was matched or auditioned during this work.

## Signal path

[Halo.h](../../../source/dsp/Halo.h) retains its 15 parameters, preset keys, modulation clock, expression and routing. When Uni-Vibe is audible, the normalized, smoothed bipolar waveform drives one shared [optical bank](../../../source/dsp/halo/Optics.h) at 0.54 + 0.46 times depth times waveform. The four resistances update at the host sample rate. The first active sample initializes thermal states to the current drive. The hidden engine sleeps after the effect fade and starts with cleared audio history on re-entry.

[UniVibe.h](../../../source/dsp/halo/UniVibe.h) implements independent left and right bridge states. Each stage uses the Phase B polarity and the 15 nF, 220 nF, 470 pF, 4.7 nF sequence. Given pole wp and low-frequency gain G from Phase B, compute

    k = tan(min(0.45 pi, wp / (2 Fs_internal)))
    g = k / (1 + k)
    delta = (input - state) g
    low = state + delta
    state = state + 2 delta
    output = (G + beta) low - beta input

The state update clamps g strictly inside (0,1), flushes tiny and invalid state and uses double precision. Internal rate is four times host rate. The saturation curve preceding each bridge approximates a biased tanh with zero offset and unit slope at zero. Drive 0.32 and bias 0.075 are estimates, not measured transistor parameters. The [paper](https://www.dafx.de/paper-archive/2019/DAFx2019_paper_31.pdf) section 3.2.1 motivates asymmetric saturation. Our implementation uses one shaper per bridge and one final 1.5 Hz DC blocker per wet channel, rather than independent leg nonlinearities. The DC removal frequency is an engineering choice.

Three causal ten-tap fractional delays interpolate the preceding sample interval. The fourth point is the current input. [Kernel generator](../../../tools/dsp/halo/interpolation.py) enforces constant, ramp and quadratic constraints. The first bank targets 44.1 kHz, the second rates above 46 kHz. Large peaks blend toward linear interpolation to prevent excessive reconstructed excursions. Two four-point running averages filter the nonlinear correction alone before each bridge. This zero-lookahead design introduces frequency-dependent phase and does not promise alias-free conversion. No fixed processing delay is added. HALO now reports a conservative four-second tail in every mode because the dark second stage has an approximately 0.47 s time constant.

Chorus averages dry and wet. Vibrato selects wet at full Mix. The existing 16 ms smoothing controls sine/cosine weights normalized by their sum because both endpoints share the wet signal. This avoids boosting identical endpoints. It is not a strict constant-power crossfade for uncorrelated sources. Depth zero freezes the optical drive at its midpoint. Mix zero passes the dry signal.

## Numerical checks

[Bridge tests](../../../tests/UniVibeTests.cpp) reconstruct each digital stage transfer from its impulse samples and pole, then compare cumulative responses with 1,664 archived points per rate across four fixed resistance cases. These checks exclude saturation, sample conversion and final DC removal. The alternate 470 nF case is intentionally excluded.

| Sample rate | Maximum magnitude error | Maximum phase error |
|---|---:|---:|
| 44.1 kHz | 0.02421 dB | 2.8702 degrees |
| 48 kHz | 0.02027 dB | 2.4022 degrees |
| 88.2 kHz | 0.00583 dB | 0.6894 degrees |
| 96 kHz | 0.00491 dB | 0.5808 degrees |
| 192 kHz | 0.00122 dB | 0.1441 degrees |

The separate [complete-path rate test](../../../tools/dsp/halo/check_rates.py) uses the [Phase A conditions](VALIDATION.md) and compares the 11 stationary frequencies at zero depth against 192 kHz. Linear interpolation initially produced 0.489 dB and 14.68 degrees of Vibrato drift at 16 kHz. The final design gives maxima of 0.1492 dB and 2.051 degrees in Chorus, 0.2409 dB and 3.311 degrees in Vibrato. These are sampled comparisons, not a continuous passband guarantee.

At 48 kHz with a 13 kHz, 0.7 peak sine at fixed illumination the folded second harmonic changed from -40.71 to -49.23 dBFS and the third from -39.80 to -57.04 dBFS versus a native-rate nonlinear bridge at the same resistances. This is a diagnostic for two bins. The native-rate comparator is not the previous 0.9.81 implementation. A complete alias map and physical listening comparison remain open.

The moving 1 kHz, 65% depth test at 48 kHz increased left RMS by about 3.03 dB in Chorus and 3.19 dB in Vibrato compared with 0.9.81. This is stimulus-dependent. Allow headroom and match perceived loudness when auditioning. The preset format and control meanings have not changed. No hidden gain compensation was applied to match a single tone.
## Release measurements and remaining risk

All 98 CTest cases passed. [Audio sweep](AUDIO_0.9.82-D.csv) reproduced twice. The 175 non-Uni-Vibe rows matched the 0.9.81 baseline exactly. The native node test checks allocations with silence and a live impulse. Rapid switching, dry pass-through, channel isolation and DC decay have dedicated tests. These are offline checks. No audition or DAW session was performed.

[Timing harness](../../../tools/dsp/HaloTiming.cpp) compiled with MSVC /O2 /std:c++20 against each revision's Halo.h. Recompile using /I followed by that revision's DSP directory. On this Windows x64 development machine, each stereo configuration runs 200 warm-up and 2,000 timed blocks. Mode 3 is moving Chorus, mode 0 Optical. Times exclude graph and host overhead. Compare [0.9.81](TIMING_baseline.csv) and [0.9.82-D](TIMING_candidate.csv). Percentages are fractions of the single callback deadline, not system CPU usage.

| Rate and block | Previous median | New median | New p95 | New median budget |
|---|---:|---:|---:|---:|
| 48 kHz / 32 | 2.7 us | 27.6 us | 30.8 us | 4.14% |
| 96 kHz / 32 | 2.7 us | 27.6 us | 28.2 us | 8.28% |
| 192 kHz / 32 | 2.7 us | 27.5 us | 28.2 us | 16.50% |

The maximum 192 kHz / 32 block took 186.4 us against 166.7 us available. Scheduling jitter is included. This run cannot establish the cause or certify deadline compliance. Before release, evaluate adaptive internal rates, whole-graph headroom and multi-instance load under a real audio driver. Keep the cross-rate and alias tests when optimizing.

## Listening check

Use the same clean DI, amp and cab in both builds. Compare Midnight Swirl with both Vibe Mode positions, level-match by ear or meter, try before and after the amp, then check the slowest Rate and fastest pedal sweep. Record harshness, low-end throb, volume changes and transient breakup. Preserve 0.9.81 as the previous reference.

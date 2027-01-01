# HALO 0.9.82-J | Headroom, foldback and callback cost

## Listening and gain staging

The four optical phase shelves, component ratios, LDR curves and clock
are unchanged. The final wet blend now multiplies Chorus by 0.55
(-5.19 dB) and Vibrato by 0.375 (-8.52 dB). The smoothed mode control
interpolates those trims. Existing presets will sound quieter, and partial
Mix settings give more relative weight to the unprocessed signal. Mix zero
remains dry. There is no limiter, added latency or automatic makeup gain.

Raw true peaks in dBTP on the local 122.905 second DI, measured by FFmpeg
before matching. The original input measured +0.27 dBTP.

| Voice | Phase I | Phase J |
|---|---:|---:|
| Chorus | +3.26 | -1.20 |
| Vibrato | +6.68 | -1.44 |
| Tube Bias | -0.03 | -0.02 |
| Optical | +0.20 | +0.20 |
| Harmonic | -0.16 | -0.16 |
| Mono-safe | +3.89 | +3.89 |
| Power | +0.50 | +0.50 |

This is input-dependent. For identical stereo signals Mono-safe can
place the entire sum on one channel. Reserve at least 6.1 dB plus
intersample margin when using it. A fixed trim there would break the
existing unity fold-down. Power preserves its original squared gain law.

Use the same voice in build-release/halo-I-di (0.9.82) and
build-release/halo-J-di (0.9.82-J) for matched comparisons at -27 LUFS.
The J render script also produces legacy 0.9.81 files. The windows.csv
statistics compare each milestone with that legacy revision.

## Nonlinear paths

Uni-Vibe uses two exponential smoothers at 7.6 kHz on the saturation
drive, followed by 12 kHz smoothing of the nonlinear difference. The
coefficient is 1 - exp(-2 pi f / internalRate). Direct feedthrough stays
full-band. This replaces the two moving averages on the residual.
Tube Bias applies two 6.1 kHz bilinear low passes to the grid drive
used to estimate gain. It multiplies the original sample by that gain.
The static transfer and the shared grid lag still use the Phase F model.
These cutoff choices are DSP voicing decisions.

The 9,001 Hz sine at 0.9 peak produces a 20,997 Hz third-harmonic fold
at 48 kHz. Levels are relative to the carrier, so wet trim alone cannot
improve this measurement.

| Voice | I dBc | J dBc | Reduction |
|---|---:|---:|---:|
| Tube Bias | -49.90 | -74.47 | 24.57 dB |
| Chorus | -40.37 | -60.83 | 20.46 dB |
| Vibrato | -37.90 | -58.30 | 20.40 dB |

This test samples one high-frequency product. The independent 13 kHz
test also compares folded second and third harmonics against a native
bridge. Neither establishes audibility or total broadband alias energy.
After removing the output trims, maximum frozen gain and phase differences
were below 0.008 dB and 0.047 degrees. This does not imply identical
transient behavior, especially near deep Chorus notches.

## Regression and reproduction

[Phase I](QUALIFICATION.md) remains the historical record. The current
fixtures live in optimization. The waveform fixture remains shared.
CTest checks the new rows at the original tolerances, then independently
compares the three changed voices with Phase I. It requires at least
18 dB fold reduction on the hot probe, less than or equal to 1 dB
change in hot 997 Hz THD, gain-normalized frozen response within
0.02 dB and 0.1 degree, and carrier change within 0.1 dB after trim.

Use the build commands in the Phase I record. In an x64 developer shell,
qualify_di.py and di_windows.py now write to build-release/halo-J-di.
The Phase I HTML report remains a snapshot. Timing CSVs below use the
same benchmark as Phase I, with no concurrent builds or CTest runs.

## Performance

The bridge uses four substeps at 44.1/48 kHz, two at 88.2/96 kHz and
one at 192 kHz. For two steps only the half-sample kernel is needed.
At 192 kHz no fractional reconstruction is needed. The internal rates
of 176.4 and 192 kHz keep the circuit comparison within its original
limits. Each benchmark row measures 2,000 callbacks after 200 warmups.

| 32-frame Chorus | Phase I median | Phase J median |
|---|---:|---:|
| 48 kHz | 28.2 us | 27.2 us |
| 96 kHz | 27.9 us | 16.8 us |
| 192 kHz | 27.5 us | 11.4 us |

In ten additional 192 kHz / 32-frame runs, five had at least one call
above 166.67 us, down from six. The largest call was 234.3 us versus
419.9 us. The highest repeat p99 was 17.4 us. Scheduling is included in
these numbers. This remains an open deadline risk. Use 128 frames at
192 kHz pending live DAW verification.

All 105 Release tests passed, including 200 block/rate/mode combinations
and 7,983 regression rows. Both Release formats were rebuilt locally.

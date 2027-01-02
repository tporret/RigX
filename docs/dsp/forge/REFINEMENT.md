# FORGE 0.9.83-J | Real-time model refinement

Engineering candidate for listening. Applies to 6L6GC, pentode, long-tailed
pair and either load. Built against bf73aec6afa27bf09531e21ea9d0c4eb0f4fde00
with the I and J working changes, MSVC x64 Release. The [I report](SCIENCE.md)
records the earlier model. No parameter IDs, defaults or preset fields changed.

## Changes to the Phase H reduction

Keep the C3 valve table and calculate idle currents only on a bias change.
The 10 ohm coil shunt in the table suppressed the inductive rise. Subtract
that branch's contribution and add a Tustin 0.7 mH shelf bounded at 85 ohms
at the secondary, including its feedback tap. The additional voltage has an
18 V soft shoulder. Flat compensates 9.05 ohms of the delayed current term.
The 85 ohm bound, rate correction, effective leakage, input pole and supply
coefficient are model fits. They are not physical component measurements.
The 60.6 us presence time follows (820 || 100) ohms times 680 nF. A weighted
two-sample return damps the explicit loop. Apply a smooth output shoulder
above 0.82 before DC removal, decimation and Output gain.

Use 8x below 88.2 kHz and 4x from 88.2 kHz up for this core. The other
configurations retain the original 4x path. Each FIR pair has symmetric
16F+1 taps per filter at internal factor F, giving 16 host samples total.
The tapered polynomial section controls bandwidth in physical Hz, combined
with a Hamming-windowed sinc. Through 96 kHz both sections precede the
nonlinear stage. Above this rate they split across up and down filters.
Independent histories let the existing smoothed selector crossfade aligned
outputs. Wet impulse maxima vary with rate, drive and layout. The tests
check those separately from the FIR delay and bypass residual.

## Measurement decisions

Use the [Phase I protocol](SCIENCE.md) with one correction. Continue
stationary tones for the 16 samples needed to flush the filter delay.
Zero extension had inserted an end transient into coherent analysis.
Retain zero extension for finite recordings. The original I files are
unchanged. [Fold comparisons](FOLDS_0.9.83-J.csv) use H and J rebuilt
with the corrected tone protocol and no change to input amplitude.
The 384 kHz comparison uses the same core and is not independent hardware
or circuit evidence. The [J baseline](SCIENCE_0.9.83-J.csv) is now the
regression target. The checker also enforces G1 gain and phase, rate drift
and DC limits independently of the baseline.

| Test | Result |
|---|---|
| G1 gain and phase | 90/90 within 0.5 dB and 5 degrees, maxima 0.3363 dB and 4.581 degrees |
| Open loop at 48 kHz, 4 kHz | -0.326 dB and -0.855 degrees |
| Rate drift against 192 kHz | 144/144 within 0.25 dB, maximum 0.1641 dB |
| DC | 80/80 below -90 dBFS, worst -92.42 dBFS |
| 48 kHz F1 plate, screen, driver drops | 17.58, 20.30, 20.55 V with 0.428 dB fundamental compression |
| Worst 0.125 peak fold sum | -50.98 to -65.83 dBc |
| Worst 0.75 peak fold sum | -26.49 to -45.62 dBc |
| 48 kHz 9 kHz probe at 0.2 peak | 3 kHz product -94.9 dBc |

The circuit comparisons use points that informed the fit. They do not
establish arbitrary-frequency phase accuracy. In the default reactive sweep
at 48 kHz, 4 kHz gain changed from 9.41 to 9.30 dB and 16 kHz from 13.35
to 19.44 dB. Check treble and pick attack with a cabinet during review.

Worst-case improvements do not apply to every bin. 9/38 light and 12/38
hot fold sums decreased, while the rest increased. Median hot fold sum
moved from -67.07 to -75.40 dBc. Light median moved from -97.51 to
-97.43 dBc. Sixteen hot cases remain above -60 dBc. Continue independent
broadband validation. A synthetic flux seed tests the magnetizing knee
and sign. Natural bursts reached 1.883 against a knee of 5. Hardware
saturation and blocking accuracy remain unverified.

## Cost and listening

[Timing](TIMING_0.9.83-J.csv) follows the i7-14700F protocol in I. Mean
48 kHz stereo time at 64 samples rose from 46.86 to 82.24 us (6.17% of
the callback), while 192 kHz fell from 47.23 to 41.26 us. A 192 kHz,
32-frame maximum was 170.9 us against 166.7 us. Short runs include OS
scheduling and do not establish DAW deadline safety.

The private 48 kHz DI at 0.125, 0.5, 1 and 4 times recorded level yielded
-4.05, -0.57, +0.62 and +1.70 dBFS peaks. Allow downstream headroom.
The full 122.905 s preamp-only render using defaults measured -23.099
dBFS RMS, -1.180 dBFS peak. The comparison copy adds -0.7205 dB to
match H raw. Both are 24-bit dual mono with no cab. The [Phase K review](SIGNOFF.md) records playing approval. DAW qualification remains open.

~~~powershell
ctest --test-dir build-release -C Release --output-on-failure
python -B tools/dsp/forge/science.py build-release/forge-science-Release.csv
python -B tools/dsp/forge/check_baseline.py --phase-h
~~~

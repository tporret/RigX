# HALO 0.9.82-F | Tube Bias Tremolo

## Source audit

The [Fender 6G3 Deluxe drawing, sheet 1](https://www.thetubestore.com/lib/thetubestore/schematics/Fender/Fender-Deluxe-6G3-Schematic.pdf)
shows two 6V6GTs, a -26 V supply at the 250k intensity control, two
220k grid returns and 0.1 uF coupling capacitors. The marked plate and
screen voltages are about 365 V. Treat the phase inverter outputs as AC
grounds for common-mode motion. The resulting 22 ms grid lag has a
7.23 Hz corner. HALO replaces the oscillator and pot with its synced or
free LFO at the wiper. The original source impedance, wiper bypass,
feedback loop, transformer dynamics and supply sag are omitted.

The [6V6 push-pull AB1 data, page 2](https://www.r-type.org/pdfs/6v6g.pdf#page=2)
give 70 mA idle per pair, gm 3.6 mS, rp 65k and 8k plate-to-plate at
285 V plate and screen, -19 V grid. We translate that local slope and
35 mA per tube to -26 V. This is an extrapolation. Neither the idle
current at 365 V nor the bias swing has been measured on a Deluxe.

## Reduced model

Assume a 3/2 power law. Matching the slope at idle gives U = 1.5 I0/gm
= 14.5833 V. Set full wiper excursion to U, just reaching the extrapolated
cutoff at DC. Each tube draws I0 max(0, 1 + (grid + 26 +/- drive)/U)^1.5.
For a balanced ideal transformer the half-primary voltage is current
difference times (8k/4 || 65k || 65k). Idle small-signal gain is 13.5652.
The deck probes three frozen differential inputs over two 4 Hz cycles.
The identical common-mode branches need only one state in C++.

Divide by idle small-signal response and normalize by sqrt(1 + depth),
guarding residual voltage during depth reductions. Positive HALO wave
moves toward cutoff to preserve the old pulse polarity. The positive sine
in the deck is measured at the wiper. Drive is 6 V per unit peak times
depth, capped at 9 V for the gain calculation. These are effect voicing
choices. Depth zero settles to dry. The gain is bounded by unity. No
added audio latency, solver or audio-thread allocation. This model does
not simulate grid current, loudspeaker loading or a complete amplifier.

## Reproduction

Run from the project root and substitute the printed run folder.
Extraction requires a new destination file.

~~~powershell
./tools/dsp/halo/Run-Reference.ps1 -Deck bias
python -B tools/dsp/halo/extract_bias.py <run-folder> build-release/bias-check.csv
ctest --test-dir build-release -C Release -R RigXBiasTremolo --output-on-failure
./tools/dsp/halo/RenderDI.ps1 -Bias
Push-Location build-release/halo-di-bias
python ../../tools/dsp/halo/match_di.py
Pop-Location
~~~

BIAS_TRANSIENT.csv holds 501 samples spaced 1 ms apart. The fixture test
uses the nearest audio sample, midpoint integration and full depth. Peak
grid error was 3.65 mV or less, peak normalized gain error below 0.000195
over 7,515 probes at 44.1, 48, 88.2, 96 and 192 kHz. This checks the
implementation against the same behavioral assumptions in LTspice.
Hardware calibration remains open.

Compile tools/dsp/BiasSweep.cpp as C++20 to reproduce BIAS_HARMONICS.csv.
With the bias frozen at the cold 4 Hz extremum, 9 V peak drive produced
3.47% THD versus 0.12% at the warm extremum. The symmetric model cancels
even harmonics. This is a static transfer test, excluding LFO sidebands.

On the local mono DI, sine at 4 Hz, 65% depth and 100% mix, integrated
level went from -20.56 to -19.92 LUFS. The 440 Hz band active-window
10th to 90th percentile gain span fell from 7.79 to 4.87 dB. The pulse
is gentler at this setting. The two local audition files target -23 LUFS.

All 100 Release tests passed. AUDIO_0.9.82-F.csv differs from Phase E
only on the 35 bias rows. The remaining 320 rows matched exactly.
TIMING_0.9.82-F.csv reports wall time on the development machine.
At 48 kHz and 32 samples, bias mode took 2.8 us median and 2.9 us p95.
Unrelated mode 3 showed a 2.23 ms outlier in that run. These measurements
include scheduling delays and do not guarantee worst-case deadlines.

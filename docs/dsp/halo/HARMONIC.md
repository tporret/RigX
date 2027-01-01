# HALO 0.9.82-G | Harmonic Tremolo

## Reference and scope

Compare the [Super 6G4-A, sheets 1 and 2](https://el34world.com/charts/Schematics/files/Fender/Fender_super_6g4a.pdf)
and [Bandmaster 6G7-A, sheet 1](https://schematicheaven.net/fenderamps/bandmaster_6g7a_schem.pdf).
Both drawings route two different frequency bands into a pair of 7025
sections with opposing modulation. Use the Super for all component values.
The [6G4A redraw, page 12](https://el34world.com/charts/Schematics/Files/Sluckey/Amp_Scrapbook.pdf)
helps disambiguate the 0.005 uF bass coupling capacitor.

The model starts at the junction after the 50 nF audio coupler. Treat
the source as stiff, the grids as high impedance, and both control feeds
as AC grounds for audio. Each 1 M grid leak in parallel with a 1 M
control feed gives 500 k. The two equal 470 k mixer resistors motivate
equal weighting. Ignore the common inversion. The oscillator, splitter
impedances, valve nonlinearity, cathode interaction and following stages
are outside this reference. This is a linear audio network with HALO
modulation, without a hardware calibration claim.

## Branches and recombination

Treble uses 250 pF into 500 k. Bass passes through 220 k to a node
shunted by 10 nF, then through 5 nF to the other 500 k grid.
Solving the loaded network with s in radians per second gives

- H = 0.000125 s / (1 + 0.000125 s)
- B = 0.0025 s / (1 + 0.0058 s + 0.0000055 s^2)

Factor the bass denominator into two first-order sections with time
constants 4.605872 and 1.194128 ms. A high-pass followed by a low-pass
with gain 2.5/4.605872 implements the numerator. Keep independent
trapezoidal states per channel, driven even during mode changes.

HALO compensates bass insertion loss with L = 2.32 B. The magnitudes
of L and H then match at 467.227 Hz. A shared prewarped bilinear
mapping places that point at the existing 150 to 1500 Hz Crossover
control (default 650 Hz). The 16 ms smoother acts on tan(pi f / fs).
The raw analog frequency axis maps to the digital axis by
omega = 2 atan(tan(pi crossover / fs) f / 467.227).

The following choices belong to HALO. For dry input X, retain 75% of
the original half-amplitude carrier to limit cancellation in the mids.
Keep phase-opposed modulation with wave v in [-1,1].

- Center = 0.375 X + 0.125 (L + H)
- Wet = 0.96 [Center - 0.5 v (L - H)]
- Output = X + Depth (Wet - X), followed by HALO mode and Mix fades

The 0.96 trim leaves room for transients. It is not a peak limiter.
Zero depth is dry. No new controls, lookahead, runtime files or heap use.

## Verification

Run from the RigX root. Use an unused output path for extraction.

~~~powershell
./tools/dsp/halo/Run-Reference.ps1 -Deck harmonic
python -B tools/dsp/halo/extract_harmonic.py <run-folder> build-release/harmonic-check.csv
ctest --test-dir build-release -C Release -R RigXHarmonicTremolo --output-on-failure
./tools/dsp/halo/RenderDI.ps1 -Harmonic
Push-Location build-release/halo-di-harmonic
python ../../tools/dsp/halo/match_di.py
Pop-Location
~~~

The extraction script checks the deck and log, then compares 161 complex
AC points per probe against an independent impedance calculation.
HARMONIC_AC.csv stores both raw branches and their sum and difference.
The C++ test transforms measured impulse responses at the mapped
frequencies. At 150, 650 and 1500 Hz across 44.1, 48, 88.2, 96 and
192 kHz, the maximum complex error was below 0.000001 over 9,660
comparisons. Separate checks cover zero depth, opposing band motion,
the carrier floor and equal magnitude at crossover. The AC reference
validates the filters. It does not independently validate the voicing.

On the 48 kHz guitar DI at 4 Hz sine, 65% depth, 650 Hz crossover
and 100% mix, original and revised integrated levels were -20.65 and
-21.34 LUFS. True peak on the revised render was -0.16 dBTP. Local
listening copies target -24 LUFS. The 10th to 90th percentile gain
span in active 50 ms windows went from 7.04 to 7.21 dB at 110 Hz
and from 3.40 to 2.47 dB at 440 Hz.

All 101 Release tests passed. Only the 35 Harmonic rows changed from
AUDIO_0.9.82-F.csv to AUDIO_0.9.82-G.csv. The 320 other rows matched.
TIMING_0.9.82-G.csv records local wall times. Harmonic is mode 2.

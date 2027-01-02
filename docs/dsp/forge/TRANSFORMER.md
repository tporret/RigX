# FORGE 0.9.83-E | Output transformer and reactive load

1 January 2027 | [Loaded driver](INVERTER.md) | [Netlist generator](../../../tools/dsp/forge/transformer.py) | [Checks](../../../tools/dsp/forge/check_transformer.py)

## Scope and sources

Use a differential, primary-referred transformer with the D2 long-tailed
pair and C3 fixed-rail 6L6GC model. The new nominal load is 6600 ohms
instead of D2's 5600. Both E1 load comparisons use the same ratio.
This is a composite offline reference. It does not identify the original
Bassman transformer or the user's cabinet. No acoustic filtering, feedback,
sag, winding imbalance, common-mode DC losses or production edits.

[Hammond 1650P](https://www.hammfg.com/files/parts/pdf/1650P.pdf),
pp. 1-3. Use 6600 ohms full primary, 8 ohm nominal secondary, 60 W,
160.5 ohms full primary resistance. Turns ratio n = sqrt(825) = 28.723.
The two secondary DCR figures 0.230 and 0.370 ohms describe individual
windings. Use 0.30 ohm as an effective estimate for the combined tap.
Brown-red is half the primary. Use turns-squared scaling for 305 H open
circuit and provisionally for 11.8 mH short circuit, yielding 1220 H
magnetizing and 47.2 mH leakage. Leakage scaling depends on winding
geometry. The sheet also lists 145 kOhm open circuit while 305 H at
60 Hz gives 115 kOhm reactance. Use the stated inductance and flag the
discrepancy. No winding capacitance or measured core-loss branch.

[Eminence Legend 1258](https://eminence.com/products/legend_1258),
Thiele & Small parameters. Use Re 7.44 ohms, Le 0.7 mH, fs 94 Hz,
Qms 6.15 and Qes 1.18. Treat the driver as a linear free-air electrical
one-port. An enclosure, additional speakers, excursion limits, heating
and frequency-dependent inductance will change a real cabinet response.

## Equations and boundary conditions

The primary receives half the plate-current difference. The plates
swing oppositely by half the primary voltage around 450 V. Reflect
secondary resistances and inductances by n squared, divide capacitances
by n squared and divide load voltage by n for the secondary. The driver
stimulus is a 1 V peak sine at 94 Hz. Use actual mean v*i for watts.

Series Re and Le feed a parallel motional RLC. With w0 = 2 pi fs,
Rm = Re Qms/Qes, Lm = Rm/(w0 Qms), Cm = Qms/(w0 Rm).
The independent frequency solution uses the equivalent impedance

~~~text
Z(f) = Re + j 2 pi f Le + (Re/Qes)/(1/Qms + j(f/fs - fs/f))
~~~

With the secondary terminated in 8 ohms and a 6600 ohm source, the
linear model gives -0.20 dB and -12.3 degrees at 10 kHz, -0.75 dB and
-23.5 degrees at 20 kHz, relative magnitude referenced to 1 kHz.
Hammond p. 3 suggests roughly -0.3 dB and -20 degrees at 20 kHz.
The sampled small-signal response stays within a 2 dB envelope from
30 Hz to 30 kHz. This does not certify full-power bandwidth.

The core state is flux linkage lambda in volt-seconds. A 100 s leak
removes the ideal integrator's DC singularity. At 60 W into 6600 ohms
a 30 Hz sine implies about 4.72 V s peak. Round to 5 V s for a stress
scale only. The eighth-power term is an engineering choice.

~~~text
d lambda/dt = Vcore - lambda/100
Imag = lambda/1220 * (1 + (abs(lambda)/5)^8)
~~~

The stress test isolates the transformer from the valves. A simulated
1400 V peak source behind 6600 ohms drives 20 Hz into an 8 ohm load.
The control removes only the eighth-power term. This is an extrapolation
below the specified passband. There is no measured saturation curve,
remanence or hysteresis. The separate RK4 solver integrates series
current and flux at 5 us using the same law.

## Independent results

| Hz | Speaker magnitude, ohms | Primary magnitude, ohms |
|---|---:|---:|
| 82 | 24.69 | 20213 |
| 94 | 46.22 | 38467 |
| 400 | 7.51 | 6604 |
| 1000 | 8.36 | 7395 |
| 4000 | 18.97 | 16890 |

[Level sweep](../../../tools/dsp/forge/report_load.py) uses the linearized
D2 phasors, nonlinear C3 plates and trapezoidal companions for the
transformer and load, with linear magnetization. At 94 Hz the last
250 ms of 500 ms produce the following RMS estimates. Halving the step
from 50 to 25 us changes each by less than 0.0001 V.

| Input peak V | Resistor V | Speaker V | Ratio |
|---|---:|---:|---:|
| 0.1 | 0.784 | 3.187 | 4.07 |
| 1 | 7.836 | 22.696 | 2.90 |

The ratio falls even with linear magnetization. Do not attribute this
to core saturation. The separate RK4 core stress calculation predicts
5.598 V s peak, -0.009 dB fundamental change and 1.79% third harmonic.
This trial mainly changes the waveform, with little fundamental compression.
No loudness or acoustic output conclusion follows from terminal voltage.

## E1 desktop comparison and decision

Accept E1 as an offline regression reference for this fixed-rail,
open-loop circuit. The saturation law remains illustrative. Production
FORGE and existing presets are unchanged. The original eight LTspice
runs remain under build-release/forge-spice-69f8c177d67e441694e615ca8c19005c.
Each CSV stores the final four cycles at 500 samples per cycle, with
time in us, differential primary and core voltage, flux linkage in V s,
secondary voltage and current in A.

| 10 us run | Total RMS V | Fundamental RMS V | Real W | H2-H10 / H1 % |
|---|---:|---:|---:|---:|
| [94 Hz speaker](E1_speaker_10u.csv) | 22.6954 | 22.6611 | 11.3116 | 5.496 |
| [94 Hz resistor](E1_resistor_10u.csv) | 7.8355 | 7.8351 | 7.6743 | 1.006 |
| [20 Hz nonlinear](E1_stress_10u.csv) | 16.6924 | 16.6892 | 34.8293 | 1.958 |
| [20 Hz linear](E1_linear_10u.csv) | 16.7073 | 16.7064 | 34.8916 | 0.024 |

At 94 Hz the measured load is 46.216 + j0.412 ohms. Voltage rose
2.90 times but real power rose only 1.47 times. The two load RMS values
agree with the independent level sweep to within 0.004% (1% regression
limit). Peak differential primary voltage of 861.8 V keeps the two
plates inside the 0-900 V numerical domain. The unused raa parameter
inherited from D2 does not set the primary load in these decks.

The separate 20 Hz test gives -0.009 dB fundamental change and 1.791%
third harmonic with the nonlinear branch. The 500 ms run still includes
startup drift, especially in the linear control. Harmonic estimates
describe this finite window. They do not establish steady-state THD.

All four 20 versus 10 us comparisons passed. The largest change
normalized to each probe peak was 0.0243% (limit 0.5%). The initial
periodic Fourier flux check failed for the linear control because flux
changed by about 1.04 V s over the final four cycles. The corrected
test compares the finite difference of flux to the interval mean of
Vcore - lambda/100, without wrapping endpoints. Worst residual was
0.708 V (limit 1 V). Independently, both 10 us core traces agree with
5 us RK4 within 0.0000022 V s (limit 0.01 V s). The load impedance
and linear transfer checks each allow 0.5% relative complex error.

## Reproduction

The first command checks all archived traces without LTspice. The
third reads the preserved raw folder. For another desktop comparison
use the final command and substitute its new folder in the third.

~~~powershell
python -B tools/dsp/forge/check_transformer.py
python -B tools/dsp/forge/report_load.py
python -B tools/dsp/forge/check_transformer.py build-release/forge-spice-69f8c177d67e441694e615ca8c19005c
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/dsp/forge/Run-Reference.ps1 -Model E1 -TimeoutSeconds 120
~~~

[Phase F dynamic power supply](SUPPLY.md)

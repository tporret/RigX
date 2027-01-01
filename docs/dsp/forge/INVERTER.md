# FORGE 0.9.83-D | Long-tailed-pair phase inverter

1 January 2027 | [Previous stage](SCREEN.md) | [Generator](../../../tools/dsp/forge/inverter.py) | [Linear solver](../../../tools/dsp/forge/inverter_linear.py) | [Transient checks](../../../tools/dsp/forge/check_inverter.py)

## Reference boundaries

The [Fender Bassman AA864 drawing](https://el34world.com/charts/Schematics/Files/Fender/Fender_bassman_aa864.pdf)
provides the 12AT7 topology. The driven leg has an 82 kOhm plate load,
the other 100 kOhm. Retain the 470 ohm shared cathode resistor, 22 kOhm
tail, two 1 MOhm grid returns, 500 pF input, 100 nF reference bypass,
100 nF output capacitors, 220 kOhm bias returns and 1.5 kOhm stoppers.
Use 410 V at the plate feed. Ground the speaker end of the 820 ohm
feedback path in parallel with 100 ohms to break the loop while retaining
the return impedance. Drive the input capacitor from zero source impedance.

The downstream stage is the [C3 reference](SCREEN.md) at fixed 450 V plate,
400 V screen, -37 V bias and 5600 ohms plate-to-plate. These deliberately
replace the AA864 operating conditions. Positive-grid conduction is uncalibrated. We use two
explicit engineering approximations. Positive grid-to-cathode voltage
sees 10 kOhm in the driver and 5 kOhm at the power grids. The control
opens only the latter paths. C3 plate current saturates at its zero-grid
curve for positive excursions. The secondary is therefore a comparative
indicator during overload. No AB2, parasitic capacitance, closed-loop
feedback, output transformer loss or dynamic rail claim is made.

## Valve and independent checks

[Philips ECC81, sheet 2](https://www.r-type.org/pdfs/ecc81.pdf) supplies
typical per-section currents. The reduced empirical law uses volts relative
to cathode and returns amperes.

~~~text
I = 0.00228 max(0, Vgk + max(0,Vak)/65 + 0.65)^1.5
~~~

| Vak V | Vgk V | Typical mA | Model mA |
|---|---|---|---|
| 100 | -1 | 3.0 | 2.95 |
| 170 | -1 | 8.5 | 7.77 |
| 200 | -1 | 11.5 | 10.27 |
| 250 | -2 | 10.0 | 8.99 |

The 12% regression window covers these calibration points. The fit is
coarse near cutoff. An independent current-balance calculation with
capacitors open predicts plates at 232.79 and 226.34 V, cathodes at
90.19 V and grid returns at 88.31 V. A seven-node complex solve uses
the incremental derivatives and eliminates the two capacitor loads
analytically. Compare DC within 20 mV and 1 kHz complex gains within
2% against simulation. Those are equation checks, not hardware tolerances.

## Stimulus and first run

A continuous 1 kHz sine starts at 0.2 V peak, rises to 6 V peak from
10 to 30 ms and returns to 0.2 V. The probe stays on to measure recovery.
The driver sees roughly 30 times the initial amplitude during overload.
The 6-10 ms window measures linear gain and 25-30 ms measures overload.
Each grid's 31-32 ms mean relative to -37 V measures residual bias.
The two 100 nF capacitors each see a nominal 22 ms time constant from
the return alone. Source impedance, the second grid bypass and conduction
prevent a single exponential from describing both outputs.

D1 is retained in build-release/forge-spice-66038e0cc0de4f2bb0d761fda4aed0eb.
The 4 versus 2 us comparisons missed the 0.5 V bound on both grids
(0.511 and 0.502 V). The second leg still differed from bias by 0.796 V
near 180 ms. D2 changes only maximum step and duration, keeping both
limits and the circuit fixed.

## D2 results and decision

Accept the loaded long-tailed pair as an offline comparison fixture.
Keep hardware calibration open. The measured response depends strongly
on the assumed positive-grid law and source impedance. Neither the
product DSP nor its presets changed. Cathodyne reconstruction is separate.

LTspice 26.2.1, normal solver, 350 ms duration. D2 remains in
build-release/forge-spice-aae52454767147d79d5811abc4859057. The CSVs
sample raw voltage probes every 20 us. The first column is time in us.
The grid probes are after the stoppers. Compare [loaded 1 us](D2_loaded_1u.csv),
[loaded 2 us](D2_loaded_2u.csv) and [control 1 us](D2_control_1u.csv).

| Measurement | Driven leg | Other leg |
|---|---:|---:|
| Small-signal gain magnitude V/V | 23.441 | 25.448 |
| Phase relative to source, degrees | -170.488 | 9.505 |
| Loaded overload fundamental gain V/V | 17.711 | 17.793 |
| Control overload fundamental gain V/V | 20.867 | 22.371 |
| Loaded grid min / max V, final five burst cycles | -182.87 / 4.40 | -178.76 / 5.39 |
| Loaded grid shift V at 31-32 ms | -52.12 | +14.44 |
| Control grid shift V at 31-32 ms | -17.79 | +25.30 |
| Loaded final two-cycle shift V | +0.123 | -0.447 |

The 0.71 dB small-signal imbalance accompanies 179.99 degrees of phase
separation. At 31-32 ms the additional shift from grid conduction is
-34.33 V and -10.86 V respectively. Compare each leg with its own
control because driver bias also moves during overload.

The loaded secondary fundamental fell from 4.079 V peak to 2.648 V
at 44-45 ms, about 65% of its initial level. With the grid conduction
paths open the minimum was 99.1%. One-cycle Fourier amplitudes stayed
within 1% of the initial 8-9 ms window from 242 ms after the burst
onward, versus 72 ms for the control. This is a modeled overload
recovery time, not RigX latency or a measured amplifier specification.

The maximum 2 versus 1 us differences on the comparison grid were
0.193 and 0.209 V at the grids and 0.153 V at the secondary. Integrating
each return and stopper current independently reproduced coupling
capacitor voltage changes within 0.028 V. The checker also solves
the C3 load line at sampled grid voltages by bisection. These checks
cover bias, gain, phase, charge, output polarity and recovery. They
do not independently solve the entire nonlinear transient.

## Reproduce from RigX

The first command runs offline with archived fixtures. The second
compares the raw desktop run. The last generates a new run for comparison.
Keep the original folders and pass the new path to the second command.

~~~powershell
python -B tools/dsp/forge/check_inverter.py
python -B tools/dsp/forge/check_inverter.py build-release/forge-spice-aae52454767147d79d5811abc4859057
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/dsp/forge/Run-Reference.ps1 -Model D2 -TimeoutSeconds 120
~~~

[Phase E transformer and reactive load](TRANSFORMER.md)

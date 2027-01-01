# FORGE 0.9.83-F | Power supply sag and dynamic rails

1 January 2027 | [E1 load](TRANSFORMER.md) | [Generator](../../../tools/dsp/forge/supply.py) | [Checks](../../../tools/dsp/forge/check_supply.py)

**Decision.** Keep F1 as an offline sensitivity and regression fixture for
the composite push-pull circuit. Do not infer measured AA864 recovery or
a production sag control setting. No production DSP or preset changes.

## Circuit and assumptions

[Fender Bassman AA864 drawing](https://el34world.com/charts/Schematics/Files/Fender/Fender_bassman_aa864.pdf)
guides the 305 V per side secondary, full-wave silicon rectification,
two series 70 uF sections (35 uF equivalent), choke, 20 uF screen and
driver nodes, 1 kOhm dropper and individual 470 ohm screen resistors.
Use the [Hammond replacement family](https://www.hammfg.com/electronics/transformers/classic/194)
and [194B drawing](https://www.hammfg.com/files/parts/pdf/194B.pdf) for
a 4 H, 108 ohm choke proxy. Ignore tolerance, core saturation and heating.

Use 60 Hz and an estimated 2.1 V conducting path drop. Source resistance
includes transformer regulation and diode slope. Compare 85 ohms with
45 ohms. Neither value was measured. Model the bleeders as 440 kOhm
and downstream preamp as a constant 5 mA. A phase offset of -0.43 rad
sets startup near the conducting voltage. Use the DC operating point
and discard 200 ms before scoring. This is not a cold-start simulation.

Keep D2 bias at -37 V, the E1 primary and speaker, and C3's plate and
screen laws. Each valve sees its own screen node after the stopper.
Compute plate draw as the sum and primary drive as half the difference.
E1's differential model omits common-mode transformer copper drop.
The fixed comparator holds three feed voltages close to their light-drive
means. Screen stoppers still act locally. The lower resistance variant
also changes resting voltage, so compare sag relative to each baseline.

~~~text
Ir = max(0, 305 sqrt(2) |cos(2 pi 60 t - 0.43)| - 2.1 - B) / Rs
35 uF dB/dt = Ir - B/440000 - Ip1 - Ip2 - Ih
4 H dIh/dt = B - S - 108 Ih
20 uF dS/dt = Ih - Ig2a - Ig2b - (S-D)/1000
20 uF dD/dt = (S-D)/1000 - Idriver
~~~

## Results

A 200 Hz probe rises from 0.1 to 2.2 V peak at 250 ms and returns at
450 ms, with 1 ms ramps. Three 25 ms bursts begin at 550, 600 and
650 ms. These deterministic signals test modeled response rather than
a guitar performance. Average rails over 200-250 and 400-450 ms, each
covering ten audio cycles and six rectifier cycles.

| Feed | Light V | Sustained V | Drop V | Final 850-900 ms V |
|---|---:|---:|---:|---:|
| Plate B+ | 382.56 | 364.86 | 17.70 | 381.94 |
| Screen S | 381.12 | 361.12 | 20.00 | 380.49 |
| Driver D | 372.46 | 352.79 | 19.67 | 371.67 |

Plate current increased from 92.30 to 137.27 mA and total screen current
from 4.72 to 25.96 mA. Reservoir peak-to-peak ripple rose from 18.43 to
29.36 V. The 120 Hz component increased from 7.49 to 11.66 V peak.
Rectifier conduction occupied 29.9% and 35.1% of those windows.

Loaded secondary RMS was 17.044 V versus 18.233 V fixed (-0.59 dB).
Mean real power fell from 37.54 to 32.78 W. Reducing source resistance
to 45 ohms reduced the plate drop to 11.83 V. At 500-550 ms plate
voltage was still 5.03 V below baseline. The three bursts averaged
17.36, 17.53 and 17.54 V respectively over their cycle RMS values.
They do not show cumulative level collapse. The final three rail means
are within 0.80 V of baseline, though the probe remains slightly elevated.

## Validation and limitations

All four raw runs remain in build-release/forge-spice-36b66cb9b378442ab78253fb7e2af915.
The archived files contain 5 ms summaries from 25 us interpolation.
The fixed run has zero rectifier and choke probes by construction.

- [85 ohms, 5 us](F1_dynamic_5u.csv) and [10 us](F1_dynamic_10u.csv).
  Largest cycle-mean rail difference 0.00031 V. Output RMS differed
  by at most 0.00022 V per cycle.
- [Fixed feeds](F1_fixed_5u.csv) and [45 ohms](F1_stiff_5u.csv).
  Independent Heun integration using the recorded demand currents
  reproduced dynamic rails within 0.00371 V and choke current within
  3.76 uA. This checks the supply equations conditional on the loads.
- The first range check flagged grids below -75 V. Extend cutoff testing
  through -100 V over 200-400 V screen and 0-900 V plate. Both currents
  remain zero. The lowest observed grid was -90.05 V. Positive peaks
  reached +0.99 V. D2 grid conduction remains empirical and C3 caps
  current at the zero-grid curve. No AB2 accuracy claim. Recomputed
  currents differed by less than 0.059 mA at sampled points.
- The source and grid assumptions, single-ended C3 discrepancies and
  absence of measured supply data limit generalization. The CTest freezes
  these observations with regression ranges. Recheck raw data for current
  balance, which the cycle summaries alone cannot establish.

## Reproduce

~~~powershell
python -B tools/dsp/forge/check_supply.py
python -B tools/dsp/forge/check_supply.py build-release/forge-spice-36b66cb9b378442ab78253fb7e2af915
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/dsp/forge/Run-Reference.ps1 -Model F1 -TimeoutSeconds 120
~~~

[Phase G feedback and damping](FEEDBACK.md)

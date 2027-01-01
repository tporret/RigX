# FORGE 0.9.83-C | 6L6GC plate and screen currents

1 January 2027 | [B1 reference](PAIR.md) | [C1 law](../../../tools/dsp/forge/valve.py) | [Checks](../../../tools/dsp/forge/check_valve.py)

**Decision.** Keep C1 as an offline candidate. It improves screen-current
prediction under drive at every tested load. The 6600 ohm result loses
distortion and the incremental plate resistance is high. Resolve these
before using C1 to predict reactive loading. Production FORGE is unchanged.

## Evidence and model

[ET-T1515A, March 1959](https://www.r-type.org/pdfs/6l6gc.pdf) supplies
the page 2 operating points. Page 6 shows a shared low-voltage plate
current limit across screen settings and increasing screen current as
plate voltage falls. Page 8 guides the shape of the transfer at 400 V.
The coefficients in valve.py are empirical. This is a reduced model
without a manufacturer device model or bench measurements.

C1 keeps the B1 driver, rails, winding ratio, load and measurement
conventions. Both 360 V points informed candidate selection, so the
holdout names only describe their former B1 role. Three separate
single-device A1 points below were reserved for a static check.

- With B1 normalized drive d, emission gains a logarithmic dependence
  on plate voltage. Its slope varies with d. A quadratic correction
  adjusts mid-drive curvature while retaining the zero-grid endpoint.
- For plate voltage p in volts, a current ceiling of 0.31 (p/75)^1.35 A
  approximates the steep region near 75 V. An inverse eighth-power blend
  with emission rounds the transition. At zero plate voltage Ip is zero.
- Screen current uses the cubic drive law with a bias correction and
  exponential terms with voltage scales 0.18 times screen voltage and
  60 V. These describe a static rise near the knee. Screen and plate
  currents are fitted separately without an explicit cathode-current
  constraint. A fixed screen supply prevents dynamic coupling.
- The model has no memory or frequency dependence. No positive-grid,
  AB2, capacitance, bias drift or supply recovery claim is made.
  The test sweeps 82,536 combinations of grid (-75 to 0 V), plate
  (0 to 900 V) and six screen voltages (200 to 400 V), checking bounds,
  cutoff, monotonic plate current and decreasing or flat screen current
  with increasing plate voltage. This is a numerical stress domain.

## Full-drive LTspice results

Each cell lists B1 / C1 / published. Currents are pair means in mA.

| Raa ohms | Fundamental W | Plate mA | Screen mA | THD % |
|---|---|---|---|---|
| [5600](calibration_C1.csv) | 55.47 / 54.50 / 55 | 201.88 / 199.75 / 210 | 19.63 / 22.82 / 22 | 3.817 / 1.808 / 1.8 |
| [6600](holdout6600_C1.csv) | 28.82 / 27.60 / 26.5 | 138.27 / 135.86 / 132 | 11.65 / 13.48 / 15 | 1.659 / 0.475 / 2 |
| [3800](holdout3800_C1.csv) | 18.54 / 18.13 / 18 | 144.15 / 142.97 / 140 | 10.03 / 10.51 / 11 | 1.237 / 1.984 / 2 |

Idle plate/screen pairs are 116.40/5.935 mA at 450 V and 87.50/4.528
mA at 360 V. All pass the A limits (5% idle plate, 15% idle screen,
10% power). Worst driven screen error fell from 22.3% to 10.2%.
At 450 V the driven plate error worsened from -3.9% to -4.9%.
H3/H5 are 1.175/1.069%, 0.315/0.159% and 1.975/0.194% respectively.
Matching total THD alone cannot establish the harmonic distribution.

At 25%, 50%, 75% and 100% grid amplitude the independent solver gives
3.50/13.94/31.40/54.50 W, 1.70/6.79/15.35/27.60 W and
1.03/4.17/9.67/18.13 W in table order. At full drive the worst
probe-normalized error versus 1 us LTspice was 0.00175%. The worst
1 versus 2 us difference was 0.00538%, within the 0.1% numerical limit.

## Independent static checks

C1 / sheet, per tube. Central differences use +/-0.01 V on grid for gm
and plate for reciprocal output conductance, holding other voltages fixed.

| Plate/screen/grid V | Plate mA | Screen mA | gm mS | Plate resistance kOhm |
|---|---|---|---|---|
| 250/250/-14 | 70.75 / 72 | 4.48 / 5 | 5.78 / 6 | 27.15 / 22.5 |
| 300/200/-12.5 | 47.29 / 48 | 2.68 / 2.5 | 5.05 / 5.3 | 49.26 / 35 |
| 350/250/-18 | 52.21 / 54 | 2.87 / 2.5 | 4.88 / 5.2 | 49.81 / 33 |

All three current pairs meet the same percentage limits. Plate resistance
is 21-51% high. Next, constrain the local plate slope with multiple
nonzero-bias plate curves and reserve new load lines for validation.
A processed FORGE recording can support later listening comparisons.
It cannot independently establish valve currents.

## Repeat

The desktop run remains in build-release/forge-spice-92c90f591781455a90ef04e0f022988a.
Use the last command with the new folder to repeat a desktop run.

~~~powershell
python -B tools/dsp/forge/check_valve.py
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/dsp/forge/Run-Reference.ps1 -Model C1
python -B tools/dsp/forge/check_valve.py build-release/forge-spice-92c90f591781455a90ef04e0f022988a
~~~

[C2 plate resistance and load-dependent harmonics](RESISTANCE.md)

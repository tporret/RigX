# FORGE 0.9.83-C3 | Screen current and valve validation

1 January 2027 | [C2](RESISTANCE.md) | [C3](../../../tools/dsp/forge/valve_c3.py) | [Checks](../../../tools/dsp/forge/check_valve.py)

**Decision.** Accept the fixed-rail 6L6GC push-pull model as an offline
reference for the five conditions below. Withhold approval for general
single-ended use, dynamic supply loading and hardware-equivalence claims.
No production audio, version, latency, controls or presets changed.

## Evidence and fit

[ET-T1515A](https://www.r-type.org/pdfs/6l6gc.pdf) page 2 supplies typical
pair totals and single-tube targets. The lower page 5 plot guides the
mid-bias screen transfer at 250 V plate. The tabulated pair values are
rounded typical figures. The same grid region on the plot suggests
roughly 4 mA per valve at -16 V, versus 5 mA implied by the pair table.
Fit the pair within tolerance and report the mismatch.

C3 reuses C2's plate function exactly. With plate p, screen s and grid g
in volts, multiply the C2 screen prediction by

~~~text
d = max(0, 1 + 400g/(69s))
w = exp(-((d-0.57)/0.17)^2)
factor = 1 + (1-s/400) w [1.03/(1+exp(12(p/s-1.15))) - 0.07]
~~~

The empirical bias weight focuses the correction near moderate conduction.
The voltage ratio reduces it when plate voltage exceeds screen voltage.
It vanishes at 400 V screen. There is no selector for class, load or
case. This is an empirical current estimate, with no grid conduction,
screen dissipation limit, thermal memory or rail feedback. Restrict to
C2's domain. Both former A1 diagnostic settings informed this fit.

## Push-pull results

Each link retains the finer LTspice trace sampled as in [B1](PAIR.md).
Screen currents are pair mA. Power and THD are the C3 predictions.
The AB1 labels inherited from B1 no longer denote independent holdouts.

| Class, plate V, primary ohms | Idle C2 / C3 / sheet | Driven C3 / sheet | W | THD % |
|---|---|---|---:|---:|
| [A1 250 5000](pair250_C3.csv) | 7.35 / 9.34 / 10 | 15.50 / 16 | 13.46 | 2.57 |
| [A1 270 5000](pair270_C3.csv) | 8.02 / 9.93 / 11 | 17.08 / 17 | 16.64 | 2.90 |
| [AB1 450 5600](calibration_C3.csv) | 5.93 / 5.93 / 5.6 | 22.79 / 22 | 54.17 | 1.67 |
| [AB1 360 6600](holdout6600_C3.csv) | 4.53 / 4.58 / 5 | 14.01 / 15 | 25.37 | 2.00 |
| [AB1 360 3800](holdout3800_C3.csv) | 4.53 / 4.58 / 5 | 10.91 / 11 | 17.81 | 1.89 |

All five meet the C3 regression limits of 10% each for idle and driven
screen current, 5% idle plate and 10% fundamental power. Worst screen
errors are 9.72% idle and 6.57% driven. C2 plate resistance checks and
AB1 THD limits still pass. A1 THD remains above the approximate 2% sheet
values at both settings and would fail the AB1 0.2 percentage point
criterion. Only the AB1 cases carry that criterion. Screen current is
a separate output under fixed rails, so changing it cannot fix A1 THD.

The Python solver checks identical C2/C3 grids, plate voltages, plate
currents and secondary samples across each full-drive cycle. LTspice
runs at 1 and 2 us maximum step differed by at most 0.00546% of probe
peak. The 1 us runs agreed with bisection to 0.00177% of peak. These
check the implementation of the same equations. Neither measures hardware.

## Independent driven checks

The single-tube A1 idle points were already used for C2. Reserve their
full-drive results as separate diagnostics. [Single-ended solver](../../../tools/dsp/forge/report_single.py)
assumes an ideal transformer and solves p = B - R (Ip - mean(Ip)),
iterating mean current until mean plate voltage is B. Peak grid drive
equals bias magnitude. Doubling 128 phase samples to 256 changed the
current means by less than 0.001 mA.

| Plate / screen V, load ohms | Driven plate C3 / sheet mA | Driven screen C2 / C3 / sheet mA |
|---|---|---|
| 250 / 250, 2500 | 78.87 / 79 | 8.05 / 8.22 / 7.3 |
| 300 / 200, 4500 | 54.76 / 55 | 5.75 / 5.79 / 4.7 |
| 350 / 250, 4200 | 63.62 / 66 | 7.77 / 7.86 / 7 |

All three screen estimates worsen slightly and exceed the 10% pair
criterion. The worst is +23.1% at 200 V screen. Before predicting sag,
verify low-screen, high-drive current against separate measured curves.
Keep the fixed-rail reference frozen for subsequent comparisons.

## Reproduce from RigX

The last command creates a new desktop folder. Substitute that folder
in the second command to compare without overwriting prior traces.

~~~powershell
python -B tools/dsp/forge/check_valve.py --model C3
python -B tools/dsp/forge/check_valve.py --model C3 build-release/forge-spice-5ffa5307991f488c8e410071160a54e5
python -B tools/dsp/forge/report_single.py
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/dsp/forge/Run-Reference.ps1 -Model C3
~~~

[Phase D loaded long-tailed pair](INVERTER.md)

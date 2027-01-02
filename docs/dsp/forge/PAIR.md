# FORGE 0.9.83-B | Fixed-bias 6L6GC pair

1 January 2027 | [Phase A limits](AUDIT.md) | [Generator](../../../tools/dsp/forge/reference.py)

**Decision.** Accept B1 as an offline load-line reference for component
investigation. Hold production changes, supply sag and feedback work.
The reduced valve law passes the three numerical gates on each case.
It overstates distortion at 450 V and understates screen demand under
load. Agreement between solvers verifies the equations only.

## Source and boundaries

[ET-T1515A, March 1959](https://www.r-type.org/pdfs/6l6gc.pdf), p. 2,
push-pull AB1, supplies all operating conditions and comparison targets.
Pages 5, 6 and 8 guide the transfer, knee and screen trends. B1 is an
original approximation. Its coefficients below are engineering estimates
from curve shapes and the 450 V calibration, without a least-squares fit
or measured device. The two 360 V cases were withheld from parameter
selection. Keep these results frozen and obtain fresh validation data if
using these errors for tuning.

Fixed ideal supplies, grounded cathodes and ideal zero-impedance sine
drivers at 1 kHz. The bias plus and minus 35 V peak at 450 V gives
70 V peak differential. Both 360 V cases use 22.5 V peak per grid.
No positive grid excursion, grid current, capacitance, thermal memory,
inverter, rail impedance, winding losses, speaker reactance or feedback.
One normalized peak drive unit equals the stated per-leg peak only in
this bench. No RigX dBFS mapping or production waveform score is implied.

With plate p, screen s and grid g in volts, currents in amperes, use

~~~text
d = max(0, 1 + 400g/(69s))
Ip = 0.362 (s/400)^1.43 d^2.4 [1-exp(-(max(p,0)/(0.133s))^2)] [1+0.0003(p-s)]
Is = 0.028 (s/400)^1.5 d^3 [1+1.6 exp(-max(p,0)/(0.15s))]
~~~

The ideal full primary sees twice the half swing u and half the plate
current difference. Thus u = Raa (Ip+ - Ip-)/4 with plates B-u and B+u.
The secondary voltage is 2u/sqrt(Raa/8) for an assumed 8 ohm termination.
At 5600 ohms, 55 W implies 20.976 V RMS. Matched idle cancels, positive
drive lowers the first plate and produces positive secondary voltage.
The independent Python bisection checks these limits, half-cycle symmetry
and instantaneous load power against u times differential current.

## Results

LTspice 26.2.1 Windows, normal solver, trap, 27 C, relative tolerance
1e-7. Entries show simulation / sheet. Currents are pair totals in mA.
Idle uses the zero-drive crossing of this memoryless model. Driven
currents are cycle means. The sheet gives output power and approximate
THD without specifying this bench's Fourier convention.

| Plate/screen/grid V, Raa ohms | Idle plate | Idle screen | Driven plate | Driven screen | Fundamental W | THD % |
|---|---:|---:|---:|---:|---:|---:|
| [450/400/-37, 5600](calibration_B1.csv) | 116.23 / 116 | 5.591 / 5.6 | 201.88 / 210 | 19.63 / 22 | 55.47 / 55 | 3.817 / 1.8 |
| [360/270/-22.5, 6600](holdout6600_B1.csv) | 86.98 / 88 | 4.290 / 5 | 138.27 / 132 | 11.65 / 15 | 28.82 / 26.5 | 1.659 / 2 |
| [360/270/-22.5, 3800](holdout3800_B1.csv) | 86.98 / 88 | 4.290 / 5 | 144.15 / 140 | 10.03 / 11 | 18.54 / 18 | 1.237 / 2 |

Worst idle plate error 1.17% (limit 5%), idle screen 14.20% (15%),
fundamental power 8.77% (10%). Driven currents and THD remain diagnostic.
At 6600 ohms screen current is 22.3% low under drive. At 450 V H3 alone
exceeds the published total. Inspect plate curvature near the knee and
screen current diversion with independent static curves in phase C.
Do not infer an accurate supply load from acceptable output watts.

| Raa | Grid V | Plate V | Secondary RMS V | H3, H5, H7, H9 as % of H1 |
|---|---|---|---:|---|
| 5600 | -72 to -2 | 76.75 to 823.25 | 21.080 | 3.243, 1.951, 0.450, 0.208 |
| 6600 | -45 to 0 | 60.22 to 659.78 | 15.187 | 1.052, 1.132, 0.580, 0.164 |
| 3800 | -45 to 0 | 169.91 to 550.09 | 12.181 | 1.237, 0.027, 0.003, 0.0004 |

Simulate 4 ms, linearly sample [2,4) ms every microsecond. Use coherent
DFT peak amplitudes, H1 squared / 16 for watts and RSS H2-H10 / H1 for
THD. Even harmonics below 0.0001% reflect symmetry. Halving maximum
step from 2 to 1 us changed power by under 0.0001 W and THD by under
0.0002 percentage points. Worst probe difference divided by that probe's
peak was 0.00335% across steps and 0.00099% against bisection, below
the 0.1% numerical limit. CSVs retain every tenth sample of the first
analyzed cycle at the finer step, time in us, grid/plate/secondary in
volts and plate/screen probes in amperes, p and n indicating legs.

## Reproduction

Preserved desktop folder under build-release is
forge-spice-b4ec84606ea342f1bf1b6dcd26a3e703. Run from RigX.
The first command checks archived traces without LTspice. The last
command reads a fresh run without replacing the archives.

~~~powershell
python -B tools/dsp/forge/check_pair.py
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/dsp/forge/Run-Reference.ps1
python -B tools/dsp/forge/check_pair.py <run-folder>
~~~

[Phase C nonlinearities and screen current](VALVE.md)

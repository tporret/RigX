# FORGE 0.9.83-C2 | Plate resistance and loaded harmonics

1 January 2027 | [C1](VALVE.md) | [C2 model](../../../tools/dsp/forge/valve_c2.py) | [Regression](../../../tools/dsp/forge/check_valve.py)

**Decision.** Retain C2 for offline AB1 work. It improves the worst
resistance and harmonic errors. Do not extrapolate to general screen
supply behavior or claim measured hardware equivalence. No production
DSP, preset, latency or build version change.

## Model and scope

[6L6GC ET-T1515A](https://www.r-type.org/pdfs/6l6gc.pdf) page 2 provides
the numerical targets. Page 7, especially the lower plot at 400 V screen,
shows how the slope and knee vary with grid bias. The following terms
are empirical choices, fitted using all three AB1 loads and three A1
single-device points. No coefficient is a datasheet constant.

With the [B1 test circuit](PAIR.md) unchanged, C2 adds
0.26 (1-d)^2 (p-s)/s to the normalized emission factor before multiplication
by 0.362 (s/400)^1.43 d^2.4. It raises incremental conductance away from
zero grid voltage and vanishes at equal plate and screen voltages.
The soft minimum between emission and the low-plate current ceiling now
uses order 2 + 6 (s/400)^8. This retains the order-eight knee at 400 V
and broadens it at 270 V. The screen bracket gains
2.6 (1-s/400) exp(-p/55) to account for additional low-plate screen
demand. There is no load selector inside the device law. Valid numerical
domain remains 200-400 V screen, nonpositive grid and 0-900 V plate.

## Measured results

Resistance in kOhm by central plate difference +/-0.01 V, fixed bias and screen.

| Plate/screen/grid V | Sheet | C1 | C2 | C2 error |
|---|---:|---:|---:|---:|
| 250/250/-14 | 22.5 | 27.15 | 22.15 | -1.56% |
| 300/200/-12.5 | 35 | 49.26 | 35.49 | +1.39% |
| 350/250/-18 | 33 | 49.81 | 34.15 | +3.50% |

LTspice, 1 us maximum step, 1 kHz, same two-cycle analysis as B1.
THD uses H2 through H10. The sheet gives approximate THD only.

| Primary ohms | THD sheet / C1 / C2 % | C2 H3 / H5 % | C2 / sheet W | Driven screen C2 / sheet mA |
|---|---|---|---|---|
| [5600](calibration_C2.csv) | 1.8 / 1.808 / 1.667 | 0.730 / 1.233 | 54.17 / 55 | 22.79 / 22 |
| [6600](holdout6600_C2.csv) | 2 / 0.475 / 2.001 | 1.599 / 1.172 | 25.37 / 26.5 | 13.72 / 15 |
| [3800](holdout3800_C2.csv) | 2 / 1.984 / 1.891 | 1.890 / 0.013 | 17.81 / 18 | 10.70 / 11 |

The 5600 and 3800 ohm THD errors increased. At 6600 ohms the power
error changed sign and screen current remains 8.56% low. File names
preserve B1 labels only. All three are development points. The new
regression limits (5% resistance, 0.2 percentage point THD deviation,
10% driven screen) freeze this fit, alongside the existing idle and
power gates. The worst normalized waveform differences are 0.00177%
versus bisection and 0.00546% across 1 and 2 us runs.

## Additional load lines outside the fit

The page 2 push-pull A1 examples use equal plate and screen rails,
5 kOhm primary, and drive per leg equal to the magnitude of bias.
Using the independent solver after freezing C2 gives the following
predictions versus the sheet. These diagnostics are outside the AB1 gates.

| Rails / bias V | Idle screen mA | Driven screen mA | W | THD % |
|---|---|---|---|---|
| 250 / -16 | 7.35 / 10 | 15.04 / 16 | 13.46 / 14.5 | 2.57 / 2 |
| 270 / -17.5 | 8.02 / 11 | 16.64 / 17 | 16.64 / 17.5 | 2.90 / 2 |

Idle screen demand falls short by 26-27%. Characterize that bias region
before connecting the model to dynamic rails. These points cannot serve
as fresh validation if used for the next fit.

## Existing 0.9.82 listening baseline

Both local files contain 5,899,440 stereo frames at 48 kHz, signed
24-bit PCM, with identical channels and zero samples at the integer
limits. Whole-file sample peak and RMS use full-scale amplitude 1.

| Recording | Peak dBFS | RMS dBFS |
|---|---:|---:|
| FOUNDRY-0.9.82-Preamp-only.wav | -13.08 | -28.44 |
| FOUNDRY_and_Fordge-0.9.82.wav | -8.73 | -23.52 |

For an initial listening comparison attenuate the second copy by 4.92 dB.
Keep originals at recorded gain for measurements. Normalized dot products
on one-second windows starting at 10, 40, 70 and 100 seconds (every tenth
sample, lag search +/-128 samples) peaked at -11, -1, 0 and -1 samples
respectively, shifting the second read index. These are local estimates,
not a latency measurement. No sample null, valve fit or isolation of
amp settings is inferred. Recordings remain local and untouched.

## Repeat

The C2 desktop folder and previous runs are preserved. To compare a
fresh run, pass its new folder in the last command.

~~~powershell
python -B tools/dsp/forge/report_a1.py
python -B tools/dsp/forge/check_valve.py --model C2
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/dsp/forge/Run-Reference.ps1 -Model C2
python -B tools/dsp/forge/check_valve.py --model C2 build-release/forge-spice-c32193e5400a48c68292baf89bcf3dfa
~~~

[C3 screen current and valve validation](SCREEN.md)

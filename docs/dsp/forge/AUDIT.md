# FORGE 0.9.83-A | Source audit and engineering review

1 January 2027 | Development baseline 1c7a29201d75cb7a6e061ed06b6fc2430d7f9bd9
| [RigX standard](../STANDARD.md) | [Original design](../../POWER_AMP_TSM.md)

**Decision.** Preserve the 0.9.82 audio path as the comparison. Start
reconstruction offline with a 6L6GC class AB1 pair. Its published operating
points give independent plate, screen and output targets and FORGE defaults
to the 6L6 voice. The product label covers a family. This choice establishes
one future reference and does not identify the present voice as a calibrated
6L6GC. No production source, release number or preset changed in Phase A.

## Evidence ledger

| Source and location | Evidence to use | Boundary |
|---|---|---|
| [6L6-GC ET-T1515A, March 1959, pp. 2-3](https://www.r-type.org/pdfs/6l6gc.pdf) | AB1 pair conditions on p. 2, triode curves on p. 3 | Keep AB2 data separate. Use the two 360 V AB1 load cases as holdouts. |
| [EL34 preliminary sheet, p. 1](https://www.r-type.org/pdfs/el34.pdf) | Plate and screen 250 V, grid -13.5 V, plate 100 mA, screen 14.9 mA, gm 11 mA/V | Single-device characteristic. No inferred pair load. |
| [Mullard EL84, January 1964, D1](https://www.r-type.org/pdfs/el84.pdf) | At 250 V plate and screen, grid -7.3 V, plate 48 mA, screen 5.5 mA and gm 11.3 mA/V | Compare separately with its triode column. |
| [GEC KT88 Issue 5, December 1974, p. 2](https://keith-snook.info/valve-data/KT88%20GEC%20Data.pdf) | Tetrode characteristic at 250 V plate and screen, about -15 V grid, 140 mA plate and gm 11.5 mA/V | Use the distinct 9 kOhm cathode-biased AB1 example separately. Do not substitute a maximum rating for an operating point. |
| [Reefman, Spice models for vacuum tubes using the uTracer, sections 3 and 4.4](https://www.dos4ever.com/uTracer3/Theory.pdf) | Compare model families and separate anode and screen current predictions | A model structure supplies no fitted parameters for this project. |
| [DAFx-11, Simulation of a Vacuum-Tube Push-Pull Guitar Power Amplifier](https://dafx.de/paper-archive/2011/Papers/05_e.pdf) and [Paiva et al., 2011](https://link.springer.com/article/10.1155/2011/347645) | Compare coupled and reduced stages, including the load reflected through the transformer | Research leads for topology. No published implementation or transformer constants imported. |
| Valve Wizard [long-tailed pair](https://www.valvewizard.co.uk/acltp.html), [cathodyne](https://www.valvewizard.co.uk/cathodyne.html) and [push-pull](https://www.valvewizard.co.uk/pp.html) | Topology and loading checks | Secondary explanations. Select a specific schematic before fitting the inverter. |

These are offline modeling references. No third-party model files, drawings
or recordings are bundled. Before importing a SPICE model, establish its
revision, pin order, screen-current support and redistribution terms.

## What is implemented

Review [PowerAmp.h](../../../source/dsp/PowerAmp.h) and
[PowerAmpTables.h](../../../source/dsp/PowerAmpTables.h) alongside the
design plan. The latter describes several goals beyond the current code.

| Subsystem | Current behavior | Next independent check |
|---|---|---|
| Input and splitter | Drive, then feedback subtraction and saturating leg gains. LTP uses +1 and -0.97. Cathodyne uses +0.83 and -0.68. | Measure differential gain, imbalance and clipping with loaded grid returns. No phase-inverter device model is present. |
| Valve | Four 129 by 49 tables on normalized grid [-1.5,1.5] and plate [0,2]. Bilinear interpolation, softened conduction raised to 1.5 and empirical knee, slope and screen factors. | Fit actual plate and screen surfaces. The variable named mu is a shaping coefficient. It is not measured amplification factor. |
| Screen and wiring | Grid offset includes 0.36 times screen deviation. Triode forces screen to 0.96 times plate and adds screen current once to the branch draw. | No independent screen axis or screen resistor solution. Check current division, grid conduction and table boundary hits. |
| Supply | Two independent channel states. Plate and screen envelopes include idle draw. Plate drop factor 0.43, screen 0.52. Attack and release poles 16 and 2 Hz, about 9.95 and 79.58 ms. | Measure recovery at multiple levels. These are normalized envelopes, without rectifier, reservoir or shared stereo rail calibration. |
| Transformer | Saturating differential current, 52 Hz leaky flux, bounded play memory and 12 Hz DC rejection. | Identify ratio, winding losses, leakage and magnetizing behavior before claiming transformer equivalence. |
| Load | Reactive or flat. A 92 Hz resonator and 4.2 kHz inductive shelf feed the returned voltage. Neither mode supplies microphone or cabinet filtering. | Test against a measured complex impedance independently of the synthetic circuit. Never infer impedance from a mic IR alone. |
| Feedback | Prior internal sample feeds both legs and the shelves. Triode averages two returns to suppress period-two behavior. NFB scales by 0.23. Depth and presence act around 135 Hz and 3.2 kHz. | Test incremental loop gain and phase, including triode averaging. Passing overload decay does not prove loop margin. |
| Runtime | Four internal steps, two 65-tap linear-phase FIRs, 4 ms smoothing, shared immutable tables built during prepare. | Nominal delay (32+32)/4 = 16 host samples. Retain graph compensation. Measure foldback against a higher-rate reference before changing resampling. |

**Integration contract.** Keep the 11 slot-scoped powerAmp suffixes in order. The suffixes are
tube, wiring, split, drive, bias, sag, nfb, presence, depth, load, output.
Defaults are 6L6, Pentode, Long-tailed pair, +6 dB, 50%, 35%, 45%, 40%,
35%, Reactive and -3 dB. Preserve [the control definitions](../../../source/core/SpatialControls.h)
and the [capture advisory](../../../source/ui/ForgeNotice.h). Use preamp-only
capture into FORGE and then Baffle. Test duplicate power-stage and full-rig
warnings, bypass and downstream latency separately. The 0.5 second tail
declaration is distinct from 16 samples of fixed delay.

## Frozen pre-change evidence

Release x64, Windows, MSVC 19.44, Intel family 6 model 183. All 107 CTest
cases passed. No calibrated RIGX_POWER_FIXTURE was configured. No new
LTspice run or physical measurement is claimed.

- The 5,318 rows from RigXForgeResponse exactly reproduce the after column of
  [the earlier report](../../FORGE_RESPONSE.csv), including every key. Use that
  column as the reference. Its before and coil_only columns are historical.
- [Idle probe](../../../tests/ForgeIdle.cpp) records [72 operating points](IDLE_0.9.83-A.csv)
  after one second of silence at 48 kHz with 128-frame blocks. Four tubes,
  two wirings, 0/50/100% bias and 0/35/100% sag. With zero differential
  feedback, compare actual envelope states to the summed LUT currents capped
  at unity. Pentode screen target is ten times one leg. Triode screen target
  is zero and its plate target includes both currents. Maximum absolute state
  residual 0.00002848 against a 0.001 limit. The test reuses the LUT, so it
  validates equilibrium only. It cannot establish physical currents.
- For default 6L6 the normalized plate rail is 0.982250, screen 0.990183,
  and per-leg plate and screen terms 0.058974 and 0.005394. Do not read these
  as amperes. At 48 kHz, 1 kHz and 0.125 input peak, fundamental gain was
  +3.365 dB, H2 -45.39 dBc and H3 -27.90 dBc. The separate burst test
  showed -0.662 dB initially and -0.00031 dB after 480 ms.
- The isolated load check uses [this passive network](../../../tools/ltspice/forge-load.cir).
  With s = j 2 pi f, Z = 8 + (1/R + 1/(sL) + sC)^-1 + (1/Rc + 1/(sLc))^-1.
  R = 2/0.6 ohms, L = 2/(2 pi 92) H, C = 1/(2 times 2 pi 92) F,
  Rc = 1.76 ohms and Lc = Rc/(2 pi 4200) H. The 85 frequency/rate pairs
  gave maximum absolute errors 0.004716 dB and 0.07750 degrees, within the
  existing 0.01 dB and 0.12 degree limits. These figures exclude valves,
  feedback, transformer and resampling. They describe one chosen load.
- RigXPowerCore found the impulse peak at 16 samples at 44.1, 48 and
  96 kHz, stable decay and zero intercepted C++ allocations. RigXPowerGraph
  passed separately. RigXForgeResponse exercised five rates through 192 kHz.

## Phase B entry decision

Start with an isolated, fixed-bias 6L6GC pair. Choose the 450 V plate,
400 V screen, -37 V grid, 5.6 kOhm plate-to-plate case on sheet p. 2.
For two valves the published targets are 116 mA plate and 5.6 mA screen
at idle, rising to 210 mA and 22 mA at maximum signal. Use 70 V peak
grid-to-grid (35 V per leg), 55 W and 1.8% THD as separate checks.
An ideal 8 ohm secondary gives a full-primary turns ratio sqrt(5600/8)
= 26.458 and 55 W implies 20.976 V RMS on that secondary. The 8 ohm
choice is a normalization assumption. Do not use 5.6 kOhm per half winding.

The following proposed gates apply before listening adjustments.

1. Start with ideal antiphase grid sources, fixed rails, resistive load and
   no global feedback. Check pair idle plate current within 5%, screen
   current within 15%, and fundamental output power within 10%. Record
   THD and harmonic distribution separately. These are project targets,
   not manufacturer tolerances.
2. Withhold the 360 V plate, 270 V screen, -22.5 V grid AB1 points.
   At 45 V grid-to-grid peak the expected outputs are 26.5 W into
   6.6 kOhm and 18 W into 3.8 kOhm. Require the same power tolerance
   without refitting. Check both currents independently. Do not mix in AB2.
3. Record model identity, stimulus, timestep convergence, grid and plate
   swing, both currents and secondary voltage. Keep calibration and holdout
   files separate. Establish volts per full-scale sample before waveform
   scoring. Stop and review failures before applying the model to the
   inverter, sag, transformer or NFB. Repeat sourcing for each valve family.

## Reproduce the historical check

From the configured RigX checkout with Python 3.10 or newer and MSVC, run the following commands.

~~~powershell
cmake --build build-release --config Release --target RigXForgeIdle RigXForgeBench RigXPowerTests RigXTests
ctest --test-dir build-release -C Release -R "RigXForge|RigXPower" --output-on-failure
python -B tools/dsp/forge/check_baseline.py
~~~

The [checker](../../../tools/dsp/forge/check_baseline.py) reads the
[manifest](BASELINE_0.9.83-A.sha256) and candidate CSVs without rewriting
either. Exact serialized comparison is a local historical check. Future
voicing changes need a new reviewed candidate and stated tolerances.

[Phase B reconstruction and results](PAIR.md)

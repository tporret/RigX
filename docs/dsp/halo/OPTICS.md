# HALO 0.9.82-C | Incandescent lamp and CdS response

**2026-12-31.** This is a control-rate prototype exercised at audio sample rates. It does not change the 0.9.81 audio path. The C++ implementation agrees with a behavioral LTspice model under the conditions below. Dynamic hardware accuracy is unknown.

![Estimated optical transient](OPTICS.svg)

## Evidence and assumptions

[Darabundit et al., DAFx 2019](https://www.dafx.de/paper-archive/2019/DAFx2019_paper_31.pdf), Table 1 and sections 4.1 to 4.2 describe individually measured resistance curves at 14 frequencies and 11 intensities per cell. The authors recovered per-cell resistance from voltage-divider measurements and built single-cycle tables. Their sampled trajectories were not available for this work. The [Phase A register](RESEARCH.md) records the measured extrema. We use them as modeling bounds, not as datasheet limits or measured steady-state endpoints. No timing constant, exponent, threshold or coupling weight below is a measurement from the paper.

## Model

[Optics.h](../../../source/dsp/halo/Optics.h) accepts one normalized drive sample and returns four resistances in ohms. Prepare once per sample rate. Reset at zero for a cold start or reset at an explicit drive level to initialize at equilibrium. No locks, allocation, files or UI work in the sample update. The bank is shared across channels in the intended application. It has not been connected to the audio processor.

1. Map drive u to normalized power clamp((u-0.08)/0.92,0,1). This is an estimated dead band inherited from HALO, not a physical ignition threshold.
2. Apply a first-order thermal lag with 9 ms heating and 47 ms cooling. This normalized thermal state stands in for illumination. The model does not solve filament temperature, spectral output, supply or lamp current.
3. Feed the midpoint of the previous and current illumination into four fast CdS lags and one common slow exposure history (80 ms rise, 240 ms fall). The common history approximates persistent adaptation. A separate slow state per cell would need additional evidence.
4. For each lag the coefficient is 1 - exp(-1/(sampleRate times timeConstantSeconds)). Advance the state by that fraction of its distance to the target. Use the faster constant on increases. States below 1e-24 are cleared.
5. Define exposure E as 0.9 times the individual fast state plus 0.1 times slow history. Return R_dark times (R_bright/R_dark) raised to the power E^gamma. Clamp the result to the cell bounds. The resistance decreases with increasing exposure.

| Cell | Bright ohm | Dark ohm | Rise ms | Fall ms | Gamma |
|---|---:|---:|---:|---:|---:|
| 1 | 12700 | 2790000 | 6 | 24 | 0.70 |
| 2 | 6860 | 2590000 | 8 | 32 | 0.75 |
| 3 | 7690 | 3320000 | 5 | 28 | 0.65 |
| 4 | 6220 | 4160000 | 7 | 36 | 0.80 |

Cell differences are illustrative engineering estimates within the proposed gamma range. A fit should replace these using measured trajectories with independent speed and depth holdouts. Do not infer physical memory times from the simulated plot.

## Time-domain comparison

The [LTspice deck](../../../tools/dsp/halo/optics.cir) uses behavioral current sources and 1 F state capacitors. The independent continuous-time solver integrates the same assumed equations. Each state has a 1 Tohm numerical return. Output voltages r1 to r4 encode megohms. LTspice 26.2.1, normal solver, trap, 27 C, reltol 1e-6, 10 microsecond maximum step, lossless double output. The stimulus steps to full drive at 50 ms, off at 350 ms, 65% drive at 700 ms and off at 825 ms. Each ramp takes 1 microsecond. C++ uses midpoint sampled steps. The two solvers therefore have slightly different edge timing.

Both original folders remain in build-release. The first run (halo-spice-4f44b7c57dc64bb3961119ff52ff0ee1) reported floating state nodes. Excluded from acceptance. The corrected run (halo-spice-6cf9799753664cec8ad846806d5362cf) completed without errors in 0.607 seconds. Sampled resistance differences between runs were zero on the 1 ms grid. The desktop runner now rejects LTspice error logs.

- Corrected deck SHA-256 9C0EEC637140E5DDDBD4C2E01AF01D70476ECE3C833BF3CA185C3474C4D5014B
- Corrected raw SHA-256 37544B5B927307B9BAAE07414E8B9CB8E0C461414D761D84745685DA30C39155

[Clean reference](OPTICS_TRANSIENT.csv) stores 1,001 linearly interpolated samples per trace. At each sample rate the Release test compares all six traces at the same timestamps. Limits are 0.001 absolute for the normalized filament and slow history, and 0.5% relative for each resistance. These check numerical implementation, not component uncertainty.

| Hz | Worst state error | Worst resistance error |
|---:|---:|---:|
| 44100 | 0.00015203 | 0.037034% |
| 48000 | 0.00005382 | 0.020717% |
| 88200 | 0.00005370 | 0.020780% |
| 96000 | 0.00005382 | 0.021042% |
| 192000 | 0.00005382 | 0.021123% |

## Link to the phase network

The [sweep](OPTICS_SWEEP.csv) uses 48 kHz and drive 0.54 + 0.46 times depth times sine, an estimated operating point. Depth 0 holds the drive constant. Depth 1 spans the active range. After at least two seconds and one complete cycle of settling, 80 phases per cycle are evaluated at eight rates and three depths. Each of 1,920 resistance vectors is substituted into the [Phase B](CIRCUITS.md) mean branch at 1 kHz, keeping the fixed series resistance separate. The independent nodal and analytical outputs agree to within 5.53e-10 absolute complex error.

At full depth, cell 1 spans 14.5 to 283.3 kOhm at 4 Hz and 21.2 to 48.9 kOhm at 15 Hz. Faster modulation gives the model less time to recover. These are frozen 1 kHz transfer snapshots. They do not measure audio sidebands, pitch shift, nonlinear distortion or listening quality. Phase D must address the moving filter state, prewarping, CPU cost and level matching before production adoption.

## Reproduction

From a configured RigX checkout, build target RigXHaloOptics in Release. Run the tests with Python 3.10+ available at CMake configuration. No simulator is needed for regression testing.

~~~powershell
ctest --test-dir build-release -C Release -R RigXHaloOpt --output-on-failure
python tools/dsp/halo/plot_optics.py
~~~

For a new desktop comparison, run the following with a fresh output filename. Preserve the original CSV until the change is reviewed.

~~~powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/dsp/halo/Run-Reference.ps1 -Deck optics
python tools/dsp/halo/extract_optics.py "<run folder>" build-release/optics-check.csv
~~~

A second clean desktop run in halo-spice-dae53b9b02a440cda22ecba7384c9367 reproduced the complete extracted CSV byte for byte. All three desktop run folders are preserved.

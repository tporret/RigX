# HALO | 0.9.82-B frozen-light Uni-Vibe reconstruction

**Decision, 2026-12-31.** Use the 470 pF third-stage branch for the DAFx reference. Keep the 470 nF reading as a sensitivity case. The reduced linear bridge passes its LTspice comparison. No production model, plug-in version, preset or control has changed.

## Evidence and boundaries

- [DAFx 2019, Digital Grey Box Model of the Uni-Vibe Effects Pedal](https://www.dafx.de/paper-archive/2019/DAFx2019_paper_31.pdf), figures 3 to 5, equations 1 to 18 and Table 1 supply the bridge topology, high input impedance assumption and specimen measurements. [Source register](RESEARCH.md) gives the four capacitances, branch gains and LDR ranges. Equations 1 and 2 explicitly give emitter +alpha and collector -beta. This corrects the original Phase A wording.
- [Archived UniVibe drawing, page 1](https://www.prowessamplifiers.com/schematics/effects/univibe.pdf) shows 1 uF coupling and 4.7 kOhm series elements on the LDR paths. Adopt these for the reduced bridge. Its third capacitor reads 470N, a conflict with the measured specimen. The drawing warns that the oscillator is incorrect. Do not use it as a lamp-driver reference or as proof of a particular Shin-ei revision.
- The drawing shows an input amplifier driving both a dry branch and a phasing chain, a lamp illuminating four cells, then a buffered wet output and switch network. The reference begins after the input gain and ends at the fourth bridge. It assumes ideal splitters, no interstage loading and fixed illumination. The dry/wet probe averages two equally weighted signals for comparison with HALO. It does not replicate the hardware volume pot or switch impedances.

## Circuit and nodes

[LTspice netlist](../../../tools/dsp/halo/univibe.cir) uses a unity AC source **src**. Each prefix is one independent circuit with stages 1 through 4. For stage mean1, the previous node is src. For mean2 it is mean1, and so on.

| Element or node | Meaning |
|---|---|
| cmean1 | Ideal inverting collector source, -beta times previous voltage |
| emean1 | Ideal non-inverting emitter source, +alpha times previous voltage |
| Cpmean1 | Phasing capacitor from collector to mean1 |
| Cbmean1 | Blocking capacitor from emitter to bmean1 |
| Rfixedmean1, Rldrmean1 | 4.7 kOhm plus cell resistance in series via rmean1 to mean1 |
| Rdcmean1 | 1e15 ohm numerical return to ground, absent in the ideal derivation |
| mean1 through mean4 | Cumulative stage outputs, with mean4 the wet Vibrato probe |
| wmean | Unity isolation buffer for the mix |
| meanch | Equal-weight Chorus probe through two 100 kOhm resistors |

The DC return prevents a floating operating point. A zero-volt DC solution for these dependent sources is not a transistor bias calculation. The reduced model does not specify transistor currents, physical headroom or distortion. Hardware bias, lamp response, transistor clipping and coupling into the output load remain unverified.

## Derivation

Let s = j 2 pi f and R = R6 + Rldr. At fixed illumination the collector impedance is Zc = 1/(s Cp). The emitter impedance is Ze = R + 1/(s Cb). Current balance at the output gives

    (Vout + beta Vin)/Zc + (Vout - alpha Vin)/Ze = 0
    H = (alpha Zc - beta Ze)/(Zc + Ze)
      = (alpha Cb - beta Cp - beta s R Cp Cb)/(Cb + Cp + s R Cp Cb)

Define ke = Cb/(Cp+Cb), kc = 1-ke, G = alpha ke - beta kc, and wp = (Cp+Cb)/(R Cp Cb). Then

    H(s) = (G wp - beta s)/(wp + s)
    pole = -wp
    zero = G wp / beta
    Hwet = H1 H2 H3 H4
    Hchorus = (1 + Hwet)/2

The low-frequency limit is G and the high-frequency limit is -beta. For these values G is positive, giving a right-half-plane zero. For balanced unity gains and infinite Cb the magnitude becomes unity. Retaining finite Cb is particularly important for stage two. No fitted constant is needed to recover the shelving response. This derivation applies at frozen resistance. A time-varying cascade needs a stateful discretization and separate validation.

## Simulation record

The desktop run used LTspice 26.2.1 for Windows, normal solver, 27 C, 1 V AC, 10 Hz to 100 kHz at 40 points per decade. No time integration is involved in AC analysis. The log reported 0.037 s. The original build folder is **build-release/halo-spice-48ee7d1cba634b648c0e4302c0165f41**. Preserve it locally. The portable record is [LTSPICE_AC.csv](LTSPICE_AC.csv), with the real and imaginary responses from the raw file. Its final column is the absolute complex difference from the ideal equation.

| Case | Resistance selection in stage order | Lowest sampled Chorus gain, 40 Hz to 16 kHz |
|---|---|---|
| bright | Published minima | -27.998 dB at 167.88 Hz |
| mean | Published means | -16.969 dB at 421.70 Hz |
| dark | Published maxima | -13.073 dB at 42.17 Hz |
| hold | Independent test points 48, 92, 135, 67 kOhm | -16.690 dB at 1258.93 Hz |
| alt | Published means with 470 nF at stage three | -17.526 dB at 59.57 Hz |

These are sampled minima, not continuous notch estimates. The deepest notch can switch branches. Simultaneous LDR extrema are stress cases, not measured lamp trajectories. The holdout values are engineering test points, not measurements.

All 25 saved nodes at 161 frequencies passed the 1e-5 absolute complex transfer tolerance. Maximum error was 7.498e-9. A separate Python nodal solver reads the passive components and voltage-source constraints from the deck and agrees with the ideal equations within 1e-8. Unit tests check limiting gains, detect a reversed collector sign and a thousandfold capacitance substitution, check the archived results and reject truncated raw data. Synthetic reader tests are separate from the archived simulation.

### Original SHA-256 digests

- Netlist and run copy 2691E626725CB0D2CB611B34067E173189E09A970AB1D493FA7EF834D8513395
- Raw 8672D4E2EB7E5CA7EBCAEA4E0E00B0EDF0AF96709A0D9FE1D16F236CBD865A7E
- Log 535F9D0D5BB5F5991D8909F7D90B39F9C5EC8D1A3056E5F26AFEBF0B542E5127

## Reproduction

Run from the RigX root with Python 3.10 or newer. No Python packages are required. CMake registers RigXHaloCircuit when a compatible interpreter is found. All checks run offline without LTspice. To repeat the simulator run, use the desktop PowerShell script, then supply its new raw path. Never overwrite the archived CSV with an analytical or synthetic run.

~~~powershell
python -B tools/dsp/halo/test_reference.py
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/dsp/halo/Run-Reference.ps1
python -B tools/dsp/halo/reference.py --raw "<run folder>/univibe.raw" --csv build-release/halo-spice-check.csv
~~~

Phase C can now test four resistance trajectories against this fixed network. Until measured trajectories are available, label the dynamic lamp model as estimated. Keep the 0.9.81 capture as the separate production baseline.

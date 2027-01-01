# HALO source audit | 0.9.82-A

Reviewed 2026-12-31. The production implementation remains [0.9.81](../../../source/dsp/Halo.h). See [equations](EQUATIONS.md) and [measurements](VALIDATION.md). All four analog voices remain circuit inspired. The two Auto-Pan laws have a separate mathematical check for dual mono.

## Uni-Vibe reference decision

Use the specific late-1960s Shin-ei sample characterized in [Digital Grey Box Model of the Uni-Vibe Effects Pedal, DAFx 2019](https://www.dafx.de/paper-archive/2019/DAFx2019_paper_31.pdf), Table 1 and sections 3 and 4. This is a published measurement of one pedal, not a manufacturer specification for every revision. Values below are transcribed in common units. Alpha and beta are dimensionless non-inverting emitter and inverting collector gain magnitudes (equations 1 and 2) in the paper's convention. Do not substitute them directly for the coefficients in HALO's residual high-pass formulation.

| Row in signal order | Cp (nF) | Alpha | Beta | LDR min (kOhm) | Mean (MOhm) | Max (MOhm) |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 15 | 1.01 | 1.11 | 12.7 | 0.405 | 2.79 |
| 2 | 220 | 0.98 | 1.09 | 6.86 | 0.233 | 2.59 |
| 3 | 0.470 | 0.97 | 1.10 | 7.69 | 0.290 | 3.32 |
| 4 | 4.7 | 0.95 | 1.09 | 6.22 | 0.240 | 4.16 |

The indexed table repeats the label 2 on the final row. The row numbers above denote sequence. Confirm physical placement against the selected schematic before wiring the reference deck.

**Decision for the DAFx reference**. Row three is 470 pF (0.470 nF), not the 470 nF supplied in the previous specification and present in 0.9.81. The independent [early unit tracing discussion](https://www.freestompboxes.org/viewtopic.php?p=222249) also places 470 pF third and reports about 5 nF last. A [revision discussion](https://www.diystompboxes.com/smfforum/index.php?topic=102268.0) reports interchanged positions on some units. These are supporting leads, not factory drawings. A [later Dunlop UV-1 trace](https://www.fichier-pdf.fr/2017/10/01/univibe-uv-1/univibe-uv-1.pdf) also lists 470 pF but is a different design. Do not generalize the order across revisions.

For a simple RC at 24 kOhm this changes the nominal corner from 14.11 Hz to 14.11 kHz. This is a sensitivity example, not a predicted hardware notch. A literal capacitor swap in the existing model would ignore loading, the blocking capacitor and the photocell range.

The paper's equations 14 to 21 and section 3.2 describe distinct collector and emitter contributions, blocking capacitance and time-varying prewarping. Section 3.2.1 covers asymmetric nonlinear behavior and DC rejection. Section 4 describes measured optical trajectories. Minima, means and maxima cannot reconstruct those trajectories. The proposed gamma range 0.6 to 0.85 is an unverified fitting hypothesis. No original measured wavetables, transistor calibration or hardware captures are present in this checkout.

## Remaining references

| Voice | Evidence and choice | Outstanding work |
|---|---|---|
| Optical | [AB763 Deluxe Reverb analysis, tremolo section](https://robrobinette.com/How_The_AB763_Deluxe_Reverb_Works.htm) identifies a neon source and photoresistive signal attenuation. | Trace the shunt network and loading. Measure or bound strike, extinction and recovery. No timing constants adopted from this source. |
| Bias | [6G3 Deluxe drawing](https://www.thetubestore.com/lib/thetubestore/schematics/Fender/Fender-Deluxe-6G3-Schematic.pdf) and [Deluxe model comparison, 6G3](https://trull.org/alex/pubmirror/robrobinette.com/Fender_Deluxe_Models.htm) support bias modulation. Use 6G3, exclude 5E3 as a tremolo reference. | Establish output tube operating point, bias swing, load, drive and gain curves before fitting. |
| Harmonic | [6G4 Super analysis and schematic, figure 1](https://homoelectromagneticus.com/projects/harmonic_tremolo.php) supports separate frequency branches with opposing control. [6G4A reference, page 12](https://el34world.com/charts/Schematics/Files/Sluckey/Amp_Scrapbook.pdf) is a separate lead. | Use 6G4 for topology only. Compare the 6G4-A and 6G7-A drawings before choosing a revision. No component values transferred between variants. |
| Auto-Pan | Derived trigonometric identities in [equations](EQUATIONS.md). No hardware reference required. | Test channel imbalance and partial mixes separately from the dual-mono invariants. |

## Entry to Phase B

Freeze the drawing and node names, document loading and bias, and independently derive a single frozen-light stage. Check both polarities and DC and high-frequency limits before cascading four stages. Compare analytic and simulated sweeps at several resistances, retaining one resistance per stage as a holdout. Do not adopt new production coefficients from this audit alone.

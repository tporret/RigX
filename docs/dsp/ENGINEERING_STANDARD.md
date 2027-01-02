# RigX analog DSP engineering standard

Adopted 2026-12-31 for the 0.9.82-A investigation. [HALO](halo/RESEARCH.md) is the first worked example. This extends the [existing change log](../DSP_ENGINEERING.md). No simulation or measurement dependency belongs in the plug-in.

## Evidence and decisions

Use a separate record per engine and circuit revision. State the claim and the limits of the claim. Prefer primary drawings for topology, measured units for behavior, peer-reviewed derivations for equations and manufacturer data for component boundaries. Use independent traces to resolve ambiguities. Record community reports as leads. When values disagree, retain both with units, location, revision and rationale for the choice. Do not average incompatible circuits.

| Parameter origin | Evidence to retain |
|---|---|
| Measured | Unit, node, equipment, loading, stimulus, calibration, uncertainty and raw capture |
| Published | Document, stable URL, page, equation or table and applicable revision |
| Derived | Equation, units, limiting cases and input origins |
| Fitted | Dataset, model, objective, bounds, residuals and held-out cases |
| Estimated | Explicit assumption, plausible range, sensitivity and replacement test |

A value measured by a paper's authors is published evidence for RigX. A plausible estimate does not become a measurement because the output sounds good.

## Review sequence

1. **Scope.** Freeze the prior revision, parameters, routing and baseline. Define the audible hypothesis, reference unit, test signals and limits before tuning.
2. **Circuit.** Trace signal and control paths, supply, loading, bias, tolerances and coupling. Resolve unit conversions and disagreements. Record unknowns.
3. **Equations.** Derive the continuous model, then the discrete state update. Specify time variation, prewarping, stability bounds, nonlinearities, startup, transitions and gain normalization.
4. **Independent reference.** Run an offline deck or analytic standard. Keep netlist, model provenance, tool version, solver, settings, extraction commands and reference outputs. Check convergence at a smaller timestep. Never generate a reference by rerunning the candidate DSP.
5. **Implementation.** Preserve parameter IDs, order, state and MIDI behavior. Prepare memory off the audio thread. No heap work, locks, disk, logging or runtime circuit solving in processing. Flush denormals, contain nonfinite state and report latency to the graph.
6. **Verification.** Run [numerical and regression checks](VALIDATION_STANDARD.md). Keep raw results, deviations and failed cases. Separate calibration and holdout fixtures. Review CPU cost at the smallest buffer.
7. **Listening and release.** Compare level-matched dry reamps against the previous revision and reference, clean and driven, before and after the amp. Record interface, gain, routing, listener, decisions and remaining limitations. Retain the previous baseline and obtain listening approval before promotion.

## Claim boundaries

- **Circuit inspired** permits estimated behavior and identifies it.
- **Circuit derived** requires a traced revision and reproducible derivation.
- **Simulation validated** requires independent simulation data and passing comparisons under named conditions.
- **Hardware validated** requires calibrated physical captures and held-out comparisons on an identified unit.
- **Mathematical validation** applies to digital laws with an independent invariant. Specify the input domain and error bound.

Publish status per engine and operating range. Passing a regression suite, a listening preference or a successful simulator smoke test alone does not establish analog accuracy.

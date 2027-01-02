# Power Amp TSM | Architecture & Reference Plan

See the [0.9.83-K development sign-off](dsp/forge/SIGNOFF.md) for the
accepted 6L6GC path and measured limits. The [Phase A audit](dsp/forge/AUDIT.md)
and prototype plan below describe earlier behavior and design targets.

## FORGE prototype | Windows 11, C++20, JUCE 8.0.6

Open LIBRARY → Amplification → FORGE. Start with 6L6 clean or EL34 crunch and match output loudness. Use a preamp-only recording. Neither preset is calibrated to a specific amp.

The core uses normalized 129 × 49 grid/plate surfaces per tube, screen-dependent drive, approximate screen current and smoothed voice weights. Sag follows total current including idle. Splitters differ in leg gain and clipping headroom. The transformer uses leaky flux and a bounded magnetic play operator followed by a DC blocker. A 92 Hz resonator and inductive shelf approximate the reactive load inside the feedback path. These reduced models omit absolute voltage calibration and a physical screen resistor.

The FIR pair adds 16 samples. The graph uses the existing SlotProcessor and JUCE compensation. Core tests count regular, array and aligned C++ allocations. Graph tests use the existing Release operator new counter. Neither intercepts arbitrary direct Windows heap calls.

### Offline validation

Configure CMake with -DRIGX_POWER_FIXTURE=<absolute-file-path> to register RigXPowerReference or pass a file to RigXPowerTests.exe. Use a numeric header in the order below followed by at least 256 whitespace-separated input and secondary sample pairs.

    sampleRate maxESR tube wiring split driveDb biasPct sagPct nfbPct presencePct depthPct load outputDb

Tube indices 0–3 select EL34, 6L6, EL84 and KT88. Wiring, split and load use 0 for pentode, long-tailed pair and reactive respectively, or 1 for triode, cathodyne and flat. Resample the reference uniformly, preserve a settling preamble, match full-scale calibration and include output trim. The comparator removes 16 samples and divides squared error energy by reference energy. Set an independent tolerance between zero and one.

No LTspice fixtures or hardware measurements are included. Calibration, alias rejection measurements, loop margin analysis and DC curve comparisons remain open. Synthetic comparator checks only exercise the file format and scoring.

## Design and validation targets

## Signal contract and design decision

Use preamp-only NAM → Power Amp → Baffle. Output is the loaded transformer secondary voltage, with no microphone, IR or added cabinet EQ. Leave existing rigs unchanged. Skip this stage for captures that already contain a power amp. Skip Baffle too for full rigs.

Default to a reactive termination. Offer an explicit **Flat load** (resistive termination) for IRs recorded through a colored tube power stage. This removes simulated reactive interaction but cannot undo a baked-in response. A bass peak alone cannot identify speaker impedance from a mic IR. Avoid automatic compensation, downstream graph scanning or IR switching. For our own IRs, record the drive reference with a low-output-impedance amplifier and compare the combined response against the real rig. Revisit a bridge only with paired electrical measurements and known IR provenance.

## A. Core and offline reference

1. Split the input using selectable long-tailed pair or cathodyne approximations with different gain imbalance, headroom and asymmetric soft grid limiting. Apply feedback at the input summing node. Calibrate input voltage per full-scale sample against the fixture.
2. Evaluate two biased push-pull branches. Generate interpolated plate and screen current tables over grid, plate and screen voltage for EL34, 6L6, EL84 and KT88. In triode mode tie screen to plate through the modeled screen resistor and include screen draw in the plate supply. Model crossover via conduction overlap. Clamp table domains and measure boundary hits offline. Share immutable tables across instances.
3. Smooth total plate and screen currents separately around idle. Apply bounded rail drops with faster discharge and slower recovery. Feed the updated rails into the next oversample. Avoid counting triode screen current twice.
4. Drive a reduced transformer model from differential plate current. Track bounded, leaky core flux and a direction-dependent magnetization state for saturation and minor loops. Reflect a passive load through the turns ratio using a resistive baseline, parallel RLC bass resonance and series voice-coil inductance. Use a bilinear state update with finite source impedance. Fit and verify impedance magnitude and phase. Do not apply a second resonance EQ.
5. Use a causal feedback approximation. Subtract the previous 4× secondary sample, filtered by low and high shelves, before the splitter. Presence and Depth reduce feedback in their respective bands. Delay is 1/(4 Fs), inside the loop. Keep resampling filters outside it. Limit loop gain using worst-case incremental stage slopes and load/filter gain, smooth coefficients, check margins around operating points and test decay after overload. Delay alone does not ensure stability. If reference errors or stability fail, evaluate an implicit coupled solve offline before changing the runtime design.

Use native fixed-size C++ states with no new WDF dependency. Compare Werner R-type scattering and nodal DK formulations offline for coupled ports. Reconsider chowdsp_wdf only if it materially improves verified accuracy or stability.

Start with 4× zero insertion and matched linear-phase 65-tap FIR interpolation/decimation, phase zero and compensated interpolation gain. Nominal delay (32 + 32)/4 = 16 host samples. Verify against a linear passthrough fixture. Compare foldback to a higher-rate offline render before freezing filter length or moving to 8×. Internal feedback memory and analog phase shift are not extra transport delay.

Before freezing tables, run LTspice with documented Koren-compatible models, checking explicit screen-current support and redistribution permissions. Archive model version, netlist, component values, bias, B+, transformer ratio, load, timestep and stimulus. Sweep DC plate/grid/screen curves and quiescent current. Export both half cycles, zero crossings, secondary voltage, feedback and rail recovery for sine, burst and two-tone tests. Fit on one subset and hold out other drives, frequencies and loads. No generated self-reference as a substitute for SPICE.

## B. File and build impact

| Files | Planned change |
| --- | --- |
| source/dsp/PowerAmp.h, PowerAmpTables.h | Pure C++20 prepare(rate, block), reset(), getLatencySamples() and noexcept stereo processing. Prepare scratch, histories and table views outside callback. |
| source/core/BuiltInNodes.h, NativeEffects.h/.cpp | Append stable type and Amp / Power Stage entry. Instantiate SpatialNode with explicit tail policy and fixed latency. |
| source/core/SpatialControls.h, PluginProcessor.cpp | Append powerAmp control IDs for drive, splitter, tube, wiring, bias, sag, feedback, presence, depth, load and output. Fix timberStart relative to the old boundary before appending. Preserve existing IDs and host order, audit slot-major registration. |
| source/core/GraphEngine.cpp/.h, RoutingPlan.cpp | Reuse SlotProcessor dry delay, warm-up and fades and JUCE graph compensation. Check longest path at each merge and master latency once. Change only if tests expose gaps. |
| source/core/RigSerializer.cpp, source/ui/MainComponent.cpp | Map stable type key, ranges and defaults. Verify .rigx, host state, undo/redo and A/B via shared state. Exclude DSP histories. |
| source/ui/PresetBrowser.cpp, BlockFaceplateView.cpp, FaceplateArt.h | Verify registry-driven startup list. Add faceplate, selector labels and load guidance. |
| CMakeLists.txt, tests/PowerAmpTests.cpp, GraphEngineTests.cpp, PersistenceTests.cpp, tests/fixtures/power_amp/ | Add standalone Release DSP test and graph/state cases to existing targets. Keep LTspice out of build and runtime. Ship only approved numeric fixtures with provenance. |

Read lock-free targets, ramp scalar changes and crossfade discrete modes using prepared state. No heap, locks, file access, JSON, lazy initialization or dynamic solver in processing. Chunk oversized blocks without resizing.

## C. Acceptance gates

- At 44.1, 48 and 96 kHz instrument callback allocations including aligned new and CRT heap calls in DSP and graph. Exercise first block, variable lengths, automation, switches and bypass. Require zero.
- Stress both channels at extreme controls and load combinations. Check finite bounded output, DC, idle decay, denormals, reset determinism and alias spectra.
- In Serial, Parallel 2 through 8, Dual → Dual and Nested Dual, use linear test paths with unequal delays. Check impulse alignment, bypass nulls and host PDC to the sample, with master on and off. Exercise live bypass fades and sample-rate changes.
- Compare held-out currents, harmonic levels, crossover, sag recovery, time-aligned error-to-signal ratio and multiresolution spectral error. Set versioned tolerances from offline convergence and measurement repeatability before locking fixtures. Mark absent references unvalidated. Run the full rebuilt Release CTest suite.

## Reading and scope

- Kurt Werner, *Virtual Analog Modeling of Audio Circuitry Using Wave Digital Filters* (dissertation), and [chowdsp_wdf](https://github.com/Chowdhury-DSP/chowdsp_wdf) for multiport scattering.
- Mačák thesis and nodal DK methods as circuit comparison leads. See also [Mačák and Schimmel on differential-equation approximation](https://www.fit.vut.cz/research/result/c34687/). Verify the exact thesis and Koren model revisions before fitting.
- [DAFx push-pull simulation](https://dafx.de/paper-archive/details/IV9AdFRgtfFewuNXM7JAfA) for stage coupling and comparison with Koren-style tube models.
- [Paiva et al. (2011)](https://doi.org/10.1155/2011/347645) for transformer modeling. The reduced core above requires independent verification.
- [DDSP Guitar Amp](https://arxiv.org/abs/2408.11405) for interpretable grey-box fitting and validation methodology, not a runtime neural dependency.


## Capture guidance

The PWR badge and POWER AMP panel identify FORGE in Amplification. A nonblocking banner above the chain checks active upstream NAM, NAM Pedal and AIDA-X files. It follows routing edges across splits and merges, excludes bypassed blocks and prioritizes an identified mismatch over an unknown type. It reports one slot at a time. Third-party hosted plugins do not expose their loaded captures here.

The loader reads gear_type, gearType or capture_type from metadata or the root of the file. Recognized types take precedence over filename hints. With no usable type, [PREAMP] and [AMP] are examples of explicit hints. A name like JMP CLEAN alone is inconclusive. An advisory never changes audio, bypass or preset state.

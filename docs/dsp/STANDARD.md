# RigX native DSP engineering standard

Revision 1 | Adopted 2026-12-31 | First application [HALO 0.9.82](halo/SIGNOFF.md)

Use this procedure for native processors. Each family owns its reference signals,
error budgets and listening criteria. Scope the work to the mechanism the effect
actually uses. For a digital algorithm, a specification, mathematical invariant
or independently implemented reference can replace a circuit simulation.

## A through H workflow

| Stage | Required record | Decision |
|---|---|---|
| A. Source audit | Identify the exact revision, drawing, data sheet, paper section, algorithm or measured behavior. Separate sourced constants, derived quantities, fitted values and voicing choices. | Define the claim, test inputs, tolerances and expected change before tuning. |
| B. Reconstruction | Freeze topology, units, operating conditions, boundary impedances or discrete update order. Derive at least one independently checkable quantity. | Verify polarity, normalization and limiting cases. |
| C. Component behavior | Characterize state, nonlinearities, rate dependence, parameter extremes and interaction. Hold out a setting or trajectory from fitting. | Explain discrepancies and define what the model omits. |
| D. Implementation | Keep DSP independent of the UI and offline tools. Preallocate state and sanitize tails. Document reset, bypass, smoothing, latency and tail reporting. | Preserve the parameter contract or test a versioned migration. |
| E. Measurement | Generate deterministic stimuli, compare independent and prior references and record numerical errors. | Mark each criterion pass, fail, open or inapplicable with a reason. |
| F. Optimization | Repeat matched before/after probes for true peak, aliases, CPU and latency. Include the cost of oversampling and reconstruction. | Reject improvements that break accepted limits or record an explicit, reviewed change. |
| G. Listening | Keep raw renders for measurement and use fixed-gain matched copies for listening. Record signal chain, controls, matching target, actual loudness, listener and scope. | Limit listening approval to the settings and material actually reviewed. |
| H. Sign-off | Link sources, implementation, tests, measurements, listening decisions, known limitations and the baseline manifest. | Accept for development, revise or defer. Record public release approval separately. |

HALO used a longer A-K sequence. These letters describe work for subsequent
families. HALO's historical phase names remain unchanged.

## Common checks

- Use Release builds. Record revision, OS, compiler, hardware, precision and relevant options. Keep offline simulations and private recordings out of the production runtime.
- Exercise supported rates including 44.1, 48, 88.2, 96 and 192 kHz where applicable. Check blocks from 16 to 2,048 in powers of two plus irregular and partial chunks. Compare against an equivalent continuous stream with identical event times. Account explicitly for lookahead, randomness or intentional block updates.
- Check finite stereo output, silence, impulse, low-level decay, sustained tones, hot transients, rapid automation, bypass, reset and multiple instances. Identify allocation probes and their blind spots. Review the audio path for locks, logging, file access and unbounded work.
- Measure reported and actual latency, tail and parallel-path alignment. Distinguish filter phase from fixed processing delay. Verify the relevant serial, parallel and nested routing paths when latency changes.
- Check stable host IDs, units, ranges, defaults, selector ordering, legacy state, preset and host round trips, MIDI learn and expression recall. Document audible changes to existing presets even when the schema stays compatible.
- State peak units, channel convention, input level, warmup, analysis window, bin selection and noise floor. Compare raw measurements before matching. Separate intentional modulation and distortion from unwanted products. Repeat suspect folds at a second rate and document the scope of each probe.
- Record median, p95, p99, maximum, test count and buffer budget. Time outside the callback. A short run cannot certify a hard deadline. Repeat outliers without competing builds and follow up in a live host with dropout counters.
- Keep CI independent of private audio, external simulators and network access. Report missing dependencies and skipped suites. A green regression run proves repeatability only within the tested domain.

## Family-specific evidence

| Version | Family | Primary checks |
|---|---|---|
| 0.9.82 | HALO | Branch phase and magnitude, lamp memory, tremolo depth, pan invariants, tempo and expression |
| 0.9.83 | [FORGE](forge/SIGNOFF.md) | Operating point, load line, screen behavior, supply sag and recovery, feedback stability, complex reactive loads, drive sweeps and preamp-only routing |
| 0.9.831 | [FOUNDRY](foundry/SIGNOFF.md) | NAM reference parity, calibration, rate conversion and dynamics |
| 0.9.832 | BAFFLE | Convolution accuracy, IR timing, polarity, dual IR interaction and headroom |
| 0.9.833 | Amplifier chain | Stage levels, latency, transient response, cabinet routing and [96 kHz timing follow-up](foundry/SIGNOFF.md) |
| 0.9.84 | Drive, distortion and fuzz | Input loading, transfer symmetry, clipping knee, harmonics, intermodulation, alias sweep and oversampling latency |
| 0.9.85 | Compressors | Static curve, knee, detector calibration, attack and release, program dependence, channel link and gain recovery |
| 0.9.86 | Chorus, flanger and phaser | Delay interpolation, notch trajectory, phase continuity, feedback stability, stereo fold-down and clock sync |
| 0.9.87 | Analog and tape delays | Repeat timing, loop gain and bandwidth, saturation, wow, flutter, tempo changes and runaway protection |
| 0.9.88 | EQ and tone stacks | Loaded magnitude and phase, control interaction, pole stability, noise gain and automation |
| 0.9.89 | Spring and vintage reverbs | Impulse and energy decay by band, dispersion, diffusion, wet latency, tails and stereo correlation |
| 0.9.891 | Creative and digital processors | Algorithm-specific invariants, deterministic seeds, numerical bounds, latency, performance and failure recovery |

## Baseline policy

Keep approved inputs and outputs separate from generated candidates. Hash
reviewed artifacts with SHA-256 and normalize CRLF to LF for text. Compare
row keys, units, finite values and documented tolerances. Keep the prior
reference available. An intentional change needs before/after evidence and
a dated decision in [the engineering log](../DSP_ENGINEERING.md).
Never update a baseline automatically when a test fails. A checksum
detects file changes, it does not establish physical accuracy.

Before a public DSP release, repeat the integration review across complete
rigs. Include compressor into drive and capture, preamp into FORGE and cab,
HALO before a clean amp, and a stereo modulation, delay and reverb chain.
Measure cumulative peaks, noise, aliasing, latency compensation and callback
cost. Record playing feedback and the disposition of every open risk.

## Copy for each family

- Processor, version, revision and decision
- Intended claim, excluded behavior and independent reference
- Sources, derivation, estimated values and holdout
- Stimuli, routing, build environment, test command and acceptance limits
- Raw results, matched listening results and named scope of approval
- Compatibility evidence, baseline paths and integrity check
- Outstanding issue, affected setting, mitigation, next verification and release decision

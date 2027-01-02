# 0.9.831-B | FOUNDRY inference and channel isolation

## Routing contract

The Channels selector operates after the rig input and upstream effects.
The optional gate is shared. Disable it when measuring channel isolation.
Only the FOUNDRY amp loader exposes this control.

| Channels | Model input | Output |
| --- | --- | --- |
| Mono Sum | (L + R) / 2 | Both sides receive the same model output |
| Mono Left | L | Both sides receive the same model output |
| Mono Right | R | Both sides receive the same model output |
| Dual Mono | Separate L and R | Each side has its own model, rate converter and tone history |

The appended channelMode binding stores ordinal / 3. Legacy rigs restore
Mono Sum even when reusing a slot. The first render takes the recalled
route immediately. Live changes ramp input weights and stereo blend over
10 ms. A model retains its history during a change, so isolation tests use
a fixed route from startup. Dry audio remains audible during load fades.

Capture loading prepares and primes two instances from one JSON parse.
This increases memory and load time even for mono. The second starts
processing on first use of Dual Mono and keeps running until the node is
replaced to avoid stale tails. A dual model swap can briefly require four
inferences. Both sides share one latency value. Channel routing adds no
buffer delay. Existing gain calibration and rate conversion are unchanged.

## Reproduction

Build RigXTests, RigXFoundryAudit, RigXFoundryGeneric and
RigXFoundryInference in Release. Run CTest with -C Release -R Foundry.
The [audit](AUDIT.md) covers wrapper parity. RigXFoundryChannels checks
opposite-polarity linear signals, preset round trip and legacy migration.
It also varies the left drive while comparing the right A2 output with
a separate Mono Right graph at 44.1, 48 and 96 kHz, including initial
fade and decay. The absolute tolerance is 1e-6 and reported delays must agree.

The generic executable compiles pinned NAM Core separately without
NAM_ENABLE_A2_FAST. The production-linked test checks runtime type names
for A2FastModel on extracted WaveNet tiers and compares the container
sample for sample with Full. The 3 and 8 counts describe internal widths.
Both tiers process mono audio. Runtime type checks depend on upstream
class naming. Revisit them on Core updates.

The synthetic fixture runs 32,768 frames at 48 kHz with an impulse,
two drive levels and 16,384 silent frames in cycling blocks of 1, 63,
113, 257 and 512. Peak absolute error and RMS error divided by reference
RMS must each stay below 1e-4. Both executables also accept the same
optional third argument after the A2 model and output directory, a
mono float32 stream at 48 kHz. Use a separate output directory and
run Generic before Inference. This adds two seconds of silence.

These comparisons isolate numerical differences within one Core version.
Hardware matching, DAW timing and CPU limits require separate evidence.

## Windows x64 Release results

[Measured errors](INFERENCE_0.9.831-B.csv) cover the synthetic fixture
and 122.905 seconds of unnormalized mono guitar DI at 48 kHz plus the
silent tail. Both runs passed both limits for both widths. Default A2
container output equaled Full exactly on both runs. The DI comparison
uses the bundled upstream A2 example directly, without FORGE, BAFFLE
or RigX gain controls. Only measurement summaries belong in Git.

# FOUNDRY 0.9.831-A | Source audit and engineering review

## Decision

Keep the production path and 0.9.83 application version unchanged for this
audit. Proceed to inference qualification before changing conversion or
gain defaults. The objective is numerical agreement for a defined input,
state, channel map, rate and precision. A round trip through a narrower
sample-rate bandwidth cannot guarantee lossless audio.

RigX source aba7e78d34f8562cc70a133bd22d6740c250d25b plus the Phase A
test. Windows x64 MSVC Release, C++20 and JUCE. The Release cache points
to build/_deps/namcore-src. Its clean Git HEAD matches the [CMake pin](../../../CMakeLists.txt)
for [NeuralAmpModelerCore v0.6.2](https://github.com/sdatkinson/NeuralAmpModelerCore/tree/c52bc01c510fefeb466b674a6f4441719f690177).
Keep private captures, generated probes and renders outside Git.

## Signal path and evidence

1. [GraphEngine](../../../source/core/GraphEngine.cpp) schedules manual
   loads on a single worker with a 512-frame model block. The message
   timer polls completion and collects retired objects. A second request
   while loading is rejected. A bad replacement returns an error before
   publishing. This is separate from session restore.
2. [Capture](../../../source/core/Capture.cpp) parses JSON, requires
   version, architecture, config and weights, constructs the upstream
   model and accepts only one input and one output. The linked object
   library enables NAM_SAMPLE_FLOAT and NAM_ENABLE_A2_FAST. No wrapper
   weight reduction was found. The upstream selector checks eligible
   shapes. An A2 filename alone does not prove dispatch. ContainerModel
   initializes the last submodel. RigX does not expose a tier selector.
3. Load-time prewarming is suppressed during construction. The pinned
   [factory](https://github.com/sdatkinson/NeuralAmpModelerCore/blob/c52bc01c510fefeb466b674a6f4441719f690177/NAM/get_dsp.cpp)
   restores the previous reset policy. [DSP::Reset](https://github.com/sdatkinson/NeuralAmpModelerCore/blob/c52bc01c510fefeb466b674a6f4441719f690177/NAM/dsp.cpp)
   normally prewarms. RigX resets at the processing rate then renders
   512 silent host frames for finite-output validation. Do not add an
   unconditional second prewarm. Same-rate graph preparation does not
   explicitly reset an existing capture's state. Test transport restarts.
4. For fixed-rate models with declared rate M and host rate H, the bridge
   runs when M differs from H. Linear models can advertise arbitrary-rate
   processing. Core reads top-level sample_rate and returns -1 if absent.
   The current wrapper rejects that sentinel. Do not silently assign a
   guessed rate. Decide whether to offer a visible, persisted override.
5. RateBridge uses precomputed Blackman-windowed sinc tables in both
   directions, 1,024 fractional phases plus endpoint, float dot products,
   mirrored histories and a shared fractional clock. For r=M/H and
   R(x)=ceil(32/min(1,x)), the declared host delay is
   ceil(R(r)+(R(1/r)+1)/r). Fractional padding completes the alignment.
   This is streaming conversion in the callback. Preparation occurs at
   load time. ModelNode reports the delay through the graph and
   [plugin processor](../../../source/PluginProcessor.cpp). An impulse
   peak alone cannot establish passband, rejection or long-run timing.
6. [ModelNode](../../../source/core/ModelNode.cpp) optionally gates,
   averages L and R, smooths input gain, renders one mono state and
   duplicates the wet result. A left-only signal loses 6.02 dB at the
   network input and opposite channels cancel. Preserve this legacy mode
   on recall. Add explicit routing options and independent left/right
   state for dual mono. The graph guards against denormals and nonfinite
   audio. Post-model Low and High recombine around 800 Hz at unity by
   default. Gain and fade ramps are 10 ms. No dedicated DC blocker or
   limiter was found in this block. Measure DC before offering an opt-in
   filter. Keep it outside raw reference comparisons.
7. Same-latency loads use a lock-free pending pointer, crossfade and a
   single retired pointer. The message thread frees old captures. A
   latency change replaces the whole node. A host rate change currently
   leaves FOUNDRY dry with a reload notice. Plan worker reprepare and
   PDC-aware transitions. [RigSerializer](../../../source/core/RigSerializer.cpp)
   can load synchronously on the message thread during recall. A missing
   asset retains the serialized slot and removes the processor. Prior
   latency is not reserved. Test recall stalls, relink and branch timing.

## Calibration and compatibility

Input and Output are +/-24 dB, Interface spans -24 to +36 dBu, Low and
High are +/-12 dB, Gate defaults off. The digital input gain in dB is
Input + clamp(Interface - 12, +/-24) + clamp(12 - modelInput, +/-24).
For unclamped settings this is Input + Interface - modelInput. Interface
values below -12 dBu saturate the current interface correction. Preserve
a test for that boundary. Missing input metadata defaults to +12 dBu
and is indistinguishable in the display from a genuine +12 value.

The numeric interface level and profile ID already serialize. The capture
reference is reread from the file. Output calibration and loudness are not
carried through Capture. Preserve legacy level and raw output on recall.
For an explicit calibrated chain, apply modelOutput - downstreamReference
in dB only with known references. Keep loudness normalization independent.
Do not assume a preamp's output metadata maps directly to FORGE's fitted
1.89 V input scale. The [official calibration explanation](https://www.neuralampmodeler.com/post/neuralampmodelerplugin-v0-7-12-is-released)
distinguishes these use cases. Seven of ten private local files had both
levels and three had neither. All ten declared 48 kHz and loudness.
This inventory is metadata only and excludes filenames and weights.

## Reproducible baseline

[Bench](../../../tests/FoundryAudit.cpp) and [results](BASELINE_0.9.831-A.csv).
Build RigXFoundryAudit and RigXTests with the existing Release configuration.

~~~powershell
cmake --build build-release --config Release --target RigXFoundryAudit RigXTests
ctest --test-dir build-release -C Release -R "Foundry|NAM|ModelSwap|Calibration" --output-on-failure
~~~

The test writes foundry-Release/audit.csv and a generated one-cell LSTM
under the build tree. At 48 kHz use 4,096 mono float frames, first sample
0.65, otherwise 0.12 sin(0.061n) + 0.03 cos(0.37n) through frame 3071,
then silence. Compare the complete capture output before ModelNode gain,
gate, EQ and crossfade with a separately loaded instance of the same core.
Match Reset and the extra silent block. Also record reset alone. Compare
512-frame blocks with repeating 1, 37, 113, 257, 512 and 63 frame chunks.
Absolute peak error must stay below 1e-6 for matched and partition tests.

All seven rate-tagged upstream examples matched exactly under identical
partitioning. Omitting the extra validation block in the reference also
gave zero difference here. Maximum partition variation was 9.54e-7 on
the A2 feature fixture. This is close to the limit. The two rate-less
fixtures were rejected as expected. This is a legacy compatibility gap,
not evidence of corrupt models.

For the generated 48 kHz LSTM use a 0.01 impulse at frame 1024 in 4096
frames. Repeat the partition test with the signal above.

| Host Hz | Declared delay | Measured peak offset | Partition error |
|---:|---:|---:|---:|
| 44100 | 66 | 66 | 0 |
| 48000 | 0 | 0 | 0 |
| 88200 | 120 | 120 | 0 |
| 96000 | 130 | 130 | 0 |
| 192000 | 260 | 260 | 0 |

## Next decisions

- B. Compare fast and generic inference with independent builds, verify
  actual tier dispatch, long tails, first-block state and real DI. Test
  the stereo and mono input contract at the graph boundary.
- C. Qualify input/output calibration, missing metadata, user overrides,
  interface clipping boundaries and backwards-compatible serialization.
- D. Measure multirate passband, stopband, group delay, nonlinear alias
  products, long clocks and odd partitions before replacing RateBridge.
- E through H. Exercise DC, automation, branch PDC, missing assets,
  background restore, repeated swaps, allocation and CPU tails. Require
  matched listening and the [family standard](../STANDARD.md) for approval.

No independent hardware, external NAM plugin, full stereo graph parity or
DAW deadline claim follows from this same-core baseline.

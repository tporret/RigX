# FOUNDRY 0.9.831-H | Development sign-off

2 January 2027. **Accepted for development.** The project owner approved
all seven listening criteria. Preserve the reviewed DSP and the 0.9.83
application version. Public release approval remains separate.

## Listening record

The owner evaluated clean and high-gain captures and their interaction
with FORGE and BAFFLE. The exact models, controls, IRs, host rate, buffer
size and monitoring level were not logged. These observations apply to
the playing sessions reviewed. No blind or loudness-matched comparison
is claimed.

| Criterion | Owner observation | Decision |
|---|---|---|
| Clean clarity and dynamics | Exceptional | GO |
| High-gain articulation and note separation | Much improved | GO |
| Pick attack and guitar volume cleanup | Great | GO |
| Palm-muted low end | Great | GO |
| Capture switching and transitions | Really good | GO |
| Interaction with FORGE and BAFFLE | Much improved | GO |
| Playing feel and responsiveness | Feels real when pushed | GO |

## Technical evidence

- [Source audit](AUDIT.md) and [inference](INFERENCE.md) identify the
  pinned NAM Core and compare Lite and Full against a separately compiled
  generic implementation. The [signal integrity test](INTEGRITY.md)
  measured zero sample difference on both neutral graph outputs against
  a separate A2 render of the 5,899,440-frame DI. This is a numerical
  comparison with the same Core, not hardware validation.
- [Calibration](CALIBRATION.md) preserves Legacy and Raw for old rigs.
  Missing channel settings recall Mono Sum. DC Block defaults off.
  Dual Mono prepares two states and keeps the second running after use.
- [Conversion](RATES.md) improves upper-band response and changes the
  sound and delay of mismatched-rate rigs. At 44.1 kHz a 48 kHz model
  now adds 130 frames instead of 66. Matching rates add no SRC delay.
- [Lifecycle](LIFECYCLE.md) documents worker preparation, atomic handoff,
  retirement, missing assets and rate recovery. Equal-latency swaps fade
  over 10 ms. Recall can block the message thread and rate changes may
  briefly pass dry audio.
- [Routing](ROUTING.md) covers all ten layouts, five host rates, polarity
  nulls, mixed-rate recalls and expansion to 64 slots. The [manifest](BASELINE_0.9.831.sha256)
  records nine normalized CSV files. [RigXFoundryBaseline](../../../tools/dsp/foundry/verify_baseline.py)
  checks those hashes and 60 fresh measurements from the
  [routing tests](../../../tests/PhaseTests.cpp).

## Follow-up assigned to 0.9.833

Isolated FOUNDRY had zero late callbacks in 27,000. The full chain
exceeded budget eight times in 27,000 callbacks at 96 kHz, five at
32 frames and three at 128. Cause remains open. Start at 48 kHz for
48 kHz captures when practical. Repeat the affected settings in a live
DAW with the interface dropout counter active. Compare isolated and
combined paths, profile callback outliers and record the disposition
before claiming reliable operation at those settings.

Next family under the [engineering standard](../STANDARD.md) is
0.9.832 BAFFLE. Its independent qualification remains pending.

## Final verification

Windows x64 Release CTest passed 130/130 in 44.76 seconds, including
the new baseline check. A temporary negative control with an incorrect
host delay was rejected. Standalone and VST3 both report 0.9.83.

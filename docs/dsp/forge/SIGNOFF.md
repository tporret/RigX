# FORGE 0.9.83-K | Development sign-off

1 January 2027. **Accepted for development.** The project owner approved the
Phase J voicing on all six listening criteria. Keep the 0.9.83 DSP, controls
and version unchanged. Public release and complete amplifier-chain
qualification remain separate decisions.

## Listening record

The owner reported playing through FOUNDRY preamp NAM, FORGE, BAFFLE
and a NAM IR loader. Exact captures, knob positions and active IR stages
were not logged. The feedback applies to the owner's playing sessions.

| Criterion | Owner's observation | Decision |
|---|---|---|
| Palm-muted rhythm | Tight, percussive low end | GO |
| Pick response | Responded well from light touch to hard attack | GO |
| Fizz and articulation | Clean and crunch preamps sounded clear | GO |
| Sustained chords | Individual notes remained distinct | GO |
| Presence and resonance | Controls worked well together | GO |
| Recovery | Natural recovery after heavy playing, with preamp-dependent variation | GO |

The separate [matched render protocol](REFINEMENT.md) used default FORGE
directly after the preamp recording without a cabinet. The 48 kHz raw
render measured -23.099 dBFS RMS and the listening copy matched Phase H
at -23.820 dBFS RMS. The playing report is not a blind comparison.

## Technical decision

Accept the [Phase J model](REFINEMENT.md) for 6L6GC, pentode and
long-tailed pair with Reactive or Flat loading. Other configurations
retain legacy processing. Existing presets keep their control mappings
and can sound different when they select the new model.

- [Source audit](AUDIT.md), [valves](SCREEN.md), [driver](INVERTER.md),
  [transformer](TRANSFORMER.md), [rails](SUPPLY.md) and [feedback](FEEDBACK.md)
  describe the circuit references and approximations.
- [Valve core](../../../source/dsp/Forge6L6.h) and [processor](../../../source/dsp/PowerAmp.h)
  preserve 16 samples of fixed delay. [Graph tests](../../../tests/GraphEngineTests.cpp)
  cover bypass, state recall and compensated routing.
- [Bench](../../../tests/ForgeScience.cpp) and [regression checks](../../../tools/dsp/forge/science.py)
  verify the [5,737-row baseline](SCIENCE_0.9.83-J.csv). All 90 G1 gain and phase
  comparisons, 144 sample-rate comparisons and 80 DC cases passed. These
  include fitted points. No hardware equivalence claim is made.
- The [manifest](BASELINE_0.9.83.sha256) protects 92 reference files,
  including 54 circuit decks. RigXForgeRegression checks normalized text
  hashes before scoring measurements. Keep private recordings outside Git.

## Remaining release checks

- The [fold comparison](FOLDS_0.9.83-J.csv) shows lower worst-case energy
  with mixed individual results. Retain independent broadband validation
  and strong magnetic saturation checks for future qualification.
- Direct DI peaks reached +0.62 dBFS at unity and +1.70 dBFS at four times
  input. Check headroom at each stage during chain qualification.
- On the i7-14700F the isolated repeat at 192 kHz and 32 frames peaked at
  96.4 us within 166.7 us. At 16 frames the peak reached 131.2 us against
  83.3 us, despite a 13.7 us p99. Allow at least 64 frames at this rate
  as a starting point. Verify sustained DAW performance with dropout
  counters before recommending extreme low-latency settings.

## Final verification

Windows x64 Release CTest passed 120/120 in 42.88 seconds. The isolated
bench also passed all 5,737 checks. The historical comparison retained
3,847 response rows and all 72 idle rows. Standalone and VST3 report 0.9.83.

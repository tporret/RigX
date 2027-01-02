# 0.9.831-G | FOUNDRY routing and regression measurements

## Reproduction

Windows build 26300, Intel Core i7-14700F, x64 MSVC 19.44.35230.0
Release, C++20, float audio. Base aba7e78d34f8562cc70a133bd22d6740c250d25b
with the working tree changes through G. The [audit](AUDIT.md) identifies
the pinned NAM Core and its bundled A2 example. No private input is needed.

Build RigXTests and run CTest in Release with -R 'Foundry|Phase|NAM'.
The [routing table](ROUTING_0.9.831-G.csv) comes from RigXFoundryRouting
in [PhaseTests.cpp](../../../tests/PhaseTests.cpp). All errors and peaks
are linear sample units with 1.0 corresponding to digital full scale.
The pass limit is absolute error below 1e-6 on both channels, with exact
integer latency. A bypass arrival of -1 means that probe did not run.

## Stereo routing

At 44.1, 48, 88.2, 96 and 192 kHz the test loads a 48 kHz A2 in Dual
Mono with input calibration off, Raw output, neutral tone and DC Block
off. The first 4096 frames are silent for initialization. Each channel
then receives a 0.5 impulse at a different time, deterministic bipolar
samples and a silent tail over 4096 frames. The reference renders one
independent capture per side in fixed 512-frame blocks. The processor
receives 2048, 1, 16, 32, 64, 128, 256, 512, 1024 and 15 frames per cycle.

- Layout 1 is serial. Layouts 2 through 8 average the processed branch
  and the other delayed dry branches. At 44.1 kHz layout 8 expands to
  64 slots, including empty placeholders.
- Layout 9 cascades two splits with 97 frames of additional delay in
  the second split. Layout 10 places the model inside the nested split
  opposite an outer delay 73 frames longer than the model. The expected
  wet contribution is one half and one quarter respectively.
- Align each independently rendered wet stream by the graph delay minus
  its own reported delay. Delay dry input by the entire graph delay.
  This retains the capture's own phase and nonlinear response.
- Repeat with the model bypassed and check the impulse sample, complete
  dry stream and remaining PDC after removing the model.
- Invert one of two identical A2 branches for a polarity null at each
  rate. A separate recall test saves two different captures, loads state
  into a fresh processor before preparation and compares both wet paths
  with the explicit reference sum. The second model is a 44.1 kHz LSTM.
  The master contributes 128 frames below its limiting threshold.
  Removing the master and the longer branch must reduce PDC correctly.

## Timing protocol

Run RigXTests --realtime and --foundry-realtime three times each outside
parallel CTest. The [timing data](TIMING_0.9.831-G.csv) records 300 warmup
and 1000 measured callbacks per combination per run, with a model swap
at block 600. Both configurations include the processor and graph.
The full chain adds FORGE, dual IR, chorus, delay, reverb, master,
power-amp bypass changes and cabinet replacement. The isolated test
keeps only FOUNDRY active. Both use the default mono routing.
Thread-local C++ allocation and free counters cover the callback.
The timing threshold is frames / host rate. Overruns are reported,
not a deterministic CTest failure. These are wall-clock measurements
without external DAW or interface dropout counters.

## Results and open items

- PASS. Release CTest 129/129. All 60 routing rows matched reported
  latency. All 50 bypass impulses arrived on the expected sample.
  Maximum mix error was 2.98e-8 and maximum dry error was 1.49e-8.
  All five polarity nulls were exactly zero. All five mixed-rate
  recalls passed. No production changes were required.
- PASS within the measured domain. No tracked allocation/free failures.
  FOUNDRY alone recorded no late callbacks in 27,000. Worst isolated
  p99 consumed 17.37 percent of its buffer budget.
- OPEN. Eight of 27,000 full-chain callbacks exceeded budget at 96 kHz,
  five at 32 and three at 128 frames. No 44.1 or 48 kHz misses were
  observed. These runs cannot attribute the cause. Repeat in a live host
  with dropout counters and profile the combined chain before claiming
  96 kHz deadline reliability. Listening approval remains separate.

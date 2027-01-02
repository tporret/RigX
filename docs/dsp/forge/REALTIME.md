# FORGE 0.9.83-H | Real-time 6L6GC

1 January 2027 | [Circuit history](AUDIT.md) | [Feedback reference](FEEDBACK.md)
| [Runtime model](../../../source/dsp/Forge6L6.h) | [Integration](../../../source/dsp/PowerAmp.h)
| [Runtime tests](../../../tests/ForgeRealtime.cpp)

## Listening build

Select 6L6, Pentode and Long-tailed pair. Both Reactive and Flat use
the new core. The remaining tubes, triode wiring and cathodyne use
the previous algorithm. The 11 controls retain their IDs, order, ranges
and defaults. Existing matching presets therefore change sound on recall.
No cab filtering is added. Use a preamp capture before FORGE and a cab
after it. The build version is 0.9.83. H identifies the engineering phase.

## Reduction from the offline bench

The operating point is F1's light-drive rail pair, 382.56 and 381.12 V.
Drive at 0 dB maps a full-scale peak to 1.89 V at the driver input.
A 20 V secondary peak maps to unity before Output. These are RigX level
choices. Driver polarity maintains the previous non-inverting block.
The default 1 kHz, 0.125 peak probe produces 3.373 dB at 48 kHz versus
3.365 dB in Phase A. This single level match does not imply identical
dynamics, tone or perceived loudness.

- During prepare, evaluate C3 at 145 grid and 193 plate points, including
  the 470 ohm screen resistance. Solve the differential port by bisection
  at 25 common biases, 113 differential drives and 81 reflected voltages.
  The shared pair surface occupies about 2.62 MiB plus the intermediate
  grid. Runtime trilinear interpolation returns primary voltage and both
  current sums. No per-sample root solve. Clamp at table boundaries.
- D2 supplies the 23.44 and 25.45 leg gains. A reduced input high-pass,
  rational overload shoulder, separate coupling states and excess-grid
  charge approximate blocking. This omits explicit driver triode solving.
- E1 supplies the turns ratio, winding losses, 94 Hz motional resonance,
  coil and leakage values. A 10 ohm shunt bounds the inductive rise.
  The table absorbs the series port. The flat load cancels its excess
  resistance using previous current. The approximate magnetizing branch
  uses the E1 eighth-power term with a faster leak for tail clearance.
- F1 becomes an averaged current-driven reservoir and a 4 H / 108 ohm
  choke feeding 20 uF screen and driver nodes. Sag scales excess current
  relative to idle. Grid and output voltage rescaling approximate moving
  rails. No mains hum, diode switching, screen dissipation or thermal model.
- G1 becomes a filtered secondary return, low-frequency subtraction and
  a variable high-frequency pole. The 40 us maximum presence time was
  tuned against the 4 kHz response. The continuous-time G1 margins cannot
  be applied to this delayed discrete loop.
- The original 4x FIR interpolation and decimation, 16-sample delay,
  4 ms control smoothing and 0.5 s reported tail remain. The smoothed
  selection weights crossfade cores. Channels have independent state.
  New recursive states flush tiny values. The audio path has fixed work
  and uses no logging, files, allocation or explicit locking.

## Comparison and limits

Small-signal magnitudes at 48 kHz, with feedback at 100% unless open.
The digital test uses separate 0.01 peak probes (18.9 mV equivalent).
G1 uses simultaneous 10 mV tones. All values below are in V/V.

| Setting | 96 Hz | 1 kHz | 4 kHz |
|---|---:|---:|---:|
| G1 closed | 7.96 | 6.57 | 11.71 |
| H closed | 7.86 | 6.78 | 11.75 |
| G1 open | 40.00 | 19.77 | 44.57 |
| H open | 31.89 | 22.08 | 34.29 |

Depth at 96 Hz gives 17.86 versus 17.30. Presence at 4 kHz gives
19.56 versus 19.64. The closed-loop and shaped checks allow 8% error.
Open-loop deviation reaches about 23% at 4 kHz. The bounded reactive
rise and simplified driver require listening review at low feedback.
This is a reduced model, not a sample-accurate circuit reproduction.

At 200 Hz, 2.2 V peak equivalent drive, full sag and feedback off,
the 48 kHz end-of-tone plate, screen and driver drops are 17.24,
19.47 and 19.68 V. F1's corresponding window means were 17.70,
20.00 and 19.67 V. Fundamental compression is 0.67 dB versus F1's
0.59 dB RMS reduction. These compare operating trends across different
measurement windows. The 9 kHz, 0.2 peak test produced a 3 kHz component
at -84.75 dBc. This is a narrow foldover check, not a broadband limit.

The two symmetric 65-tap FIRs contribute (32 + 32) / 4 = 16 host
samples of fixed latency. The bench checks their combined impulse
separately from the default wet response. The wet peak is at sample
16 at 44.1, 48, 88.2 and 96 kHz and sample 17 at 192 kHz. The model
has frequency-dependent phase, so PDC remains 16 at every rate.

Runtime tests cover 44.1, 48, 96 and 192 kHz, block partitioning,
idle currents, level, sag, control direction and high-feedback decay.
The allocation probe intercepts C++ new, including aligned new. Graph
tests cover bypass and parallel latency. Keep the archived load-only
and normalized idle checks for the legacy path. The new path separately
checks silence across the bias and sag grid.

~~~powershell
ctest --test-dir build-release -C Release --output-on-failure
python -B tools/dsp/forge/check_baseline.py --phase-h
~~~

The Phase H comparison retains the Phase A manifest, validates all
row keys and demands identical historical values outside the new
selection. Omit the flag for an exact pre-H comparison.

## Listening material

Local files in build-release/forge-h-listen use the full 122.905 s
preamp-only recording, one of its identical channels, default controls
and 16 samples of latency compensation. The raw 24-bit stereo render
measures -23.820 dBFS RMS and -1.773 dBFS sample peak. The listening
copy adds 0.2994 dB to match the earlier recording at -23.520 dBFS RMS.
No cabinet, limiter, EQ or time warping was applied. Earlier FORGE knob
positions were not independently verified. Listening sign-off is open.

[Phase I measurements and regression decisions](SCIENCE.md)
[Phase J model refinement and tradeoffs](REFINEMENT.md)

# 0.9.831-E | FOUNDRY signal integrity

## Signal contract

For neutral playback use Input Cal Off, Raw output, zero trims and flat
tone, with the gate and DC Block disabled. The default Metadata input
setting can intentionally alter drive. Channel routing still applies.
Once the load fade ends, equal tone gains use a direct multiply while
the 800 Hz history continues tracking. Unity wet mix returns the wet
sample directly. There is no added limiter, automatic gain or clipping.
The slot can feed levels above 0 dBFS to FORGE or another effect.

The calibration strip reads the maximum absolute sample of both outputs
after tone, trim and load fade, before the graph bypass mix. It decays
on UI updates. It is not a true-peak or final output meter. Fully
bypassed slots can stop processing. The peak is transient UI state.

## DC management

DC Block is a FOUNDRY-only toggle appended after Output Mode. New and
legacy rigs default to off. Switching changes the subtraction amount
over 20 ms. Each network owns a double-precision integrator, including
both channels of Dual Mono and both captures in a swap. It tracks
post-conversion model output before output calibration even when off.
The bypass path returns the original sample. No lookahead is required.

For sample rate Fs, k = tan(pi * 5 / Fs) and g = k / (1 + k).
Compute v = (x - state) * g, low = state + v, then state = low + v.
The result is x - mix * low. This bilinear first-order high-pass has
unity Nyquist gain and a -3.01 dB corner at 5 Hz. It introduces phase
shift near DC. An initial offset decays over time. Its time constant
is about 32 ms. Integrator and tone histories below 1e-30 are zeroed.

Graph denormal protection remains enabled. Nonfinite samples are zeroed
after input scaling before inference and before the persistent DC filter.
Invalid output is isolated before mixing. These guards cannot restore
arbitrary corrupt internal state inside a third-party neural model.

## Reproduction

Build RigXTests and run Release CTest with -R 'Foundry|Calibration'.
RigXFoundryIntegrity uses a native-rate unity Linear model with a 0.125
bias at 44.1, 48, 96 and 192 kHz. It checks stereo isolation, DC decay,
switching steps, 5/41/82/1000 Hz gain, extreme trims, invalid samples,
peak indication, preset recall and unchanged delay. RigXFoundryChannels
also exercises legacy recall into a previously enabled slot.

The A2 check compares both graph outputs to a separate native-rate
capture render with identical warm-up and 64-frame blocks. Set
RIGX_INTEGRITY_DI to a local mono 48 kHz float32 stream to replace the
deterministic stimulus. Input files and audio renders remain local.

## Windows x64 Release observations

[Filter measurements](INTEGRITY_0.9.831-E.csv) use 0.25 and -0.125
steady outputs on the two sides of the biased fixture. After enabling
the blocker for about one second, the largest absolute left residual
was 1.70e-13. At 192 kHz the step limit originally caught rounding in
a 3840-frame fade. Double-precision ramp accumulation now meets the
original limit. The 48 kHz gain at 82 Hz was -0.01612 dB.

The local DI run used 5,899,440 frames at 48 kHz plus a one-second
silent tail, preceded by 1024 silent warm-up frames. Both graph outputs
matched a separate A2 capture render exactly with DC Block off. The
reference peak was 0.424435. The mean over the last half second of
silence was 0.000250409. With the blocker then enabled for another
second the final half-second mean was 8.28e-17. These are sequential
tail observations. The controlled constant-bias test isolates the filter.
This comparison uses the upstream A2 example, without FORGE, cabinet,
or final master processing. It does not establish hardware equivalence.

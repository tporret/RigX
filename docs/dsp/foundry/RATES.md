# 0.9.831-D | Sample rate conversion and latency fidelity

## Decision

Use a Kaiser-windowed sinc (beta 9.6, cutoff 0.952 of the lower
Nyquist frequency) on both sides of fixed-rate NAM inference. The
same bridge serves FOUNDRY and NAM Pedal. Matching rates bypass it.
A 76-sample base radius measured below 0.00012 dB error on the tested
tones but required 154 frames at 44.1 kHz for 48 kHz inference. The
selected 64-sample radius meets the 0.01 dB limit with 130 frames.

For r = model rate / host rate and R(x) = ceil(64 / min(1,x)), delay
in host samples is ceil(R(r) + (R(1/r) + 1) / r). The one model frame
makes the return leg causal. The input leg absorbs fractional padding
to place the peak at the reported integer delay. Existing graph and
host latency notifications carry that value. Monitoring incurs the
actual delay, even with PDC enabled.

| Host Hz | Model Hz | Old frames | New frames | New ms |
| ---: | ---: | ---: | ---: | ---: |
| 44100 | 48000 | 66 | 130 | 2.95 |
| 48000 | 48000 | 0 | 0 | 0 |
| 88200 | 48000 | 120 | 238 | 2.70 |
| 96000 | 48000 | 130 | 258 | 2.69 |
| 192000 | 48000 | 260 | 516 | 2.69 |

The shared clock adds the model rate and subtracts whole host-rate
multiples. Ordinary integral rates retain exact remainders in double.
Each filter stores one row per reduced output phase plus an endpoint.
Periods above 1024 and fractional rates use linear interpolation between
adjacent sinc kernels in a 1024-interval bank. Kernels and buffers are
built at load time. Longer filters increase arithmetic per converted
sample. CPU deadline testing remains a separate qualification.

## Reproduction and limits

Build RigXFoundryRates, RigXFoundryAudit and RigXTests in Release.
Run CTest with -C Release -R 'Foundry|NAMConversion'. Compare the
[original](RATES_BEFORE.csv) and [selected](RATES_AFTER.csv) banks.
Blank cells indicate inapplicable probes. The synthetic pass-through
isolates conversion from the network. After settling, one second of
each full-scale tone at 100, 997, 5000, 10000, 15000, 18000, 19000 and
20000 Hz is projected onto delay-corrected sine and cosine references.
Limits are 0.01 dB worst absolute gain error, 0.0001 sample equivalent
phase error and -95 dBFS residual (full-scale sine reference).
Stopband probes above the model Nyquist and the residual from cubing
a 9 kHz sine at 96 kHz before returning to 44.1 or 48 kHz must be below
-90 dBFS. These discrete probes do not bound the whole spectrum or
remove aliasing already generated within a network.

The clock test counts model frames after every irregular block over
60 seconds plus 137 frames in both conversion directions. Graph tests
compare wet peak and bypass impulse after moving the slot, including
a 516-frame delay. Phase A's LSTM fixture also checks partition parity.
Physical loopback and external DAW measurements remain unverified.

## Linear reference

The [one-tap Linear comparison](LINEAR_RATES.csv) uses the Phase C
48 kHz model with weight 0.5, driven at 0.25 after a varying signal.
At 44.1 kHz both direct Core and RigX produce 0.1360544264 versus 0.125
at 48 kHz. All five rates matched direct Core exactly. Core resamples
the impulse in NAM/linear.cpp on Reset. RigX retains this native
arbitrary-rate path with no additional delay or gain correction.
The result is fixture-specific. Use the training rate to reproduce
the original filter without conversion.

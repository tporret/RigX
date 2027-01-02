# HALO 0.9.81 equation and coefficient register

Scope is the current code, not a proposed reproduction of the paper. All empirical constants below are estimates absent independent calibration. The [source audit](RESEARCH.md) records the published alternative.

## Shared control path

Phase advances by Hz / sample rate modulo one. Host playback uses fractional PPQ divided by beats per cycle, with the division applied before the fractional part. Tap mode averages the last four accepted intervals with a 0.1 s minimum and a 2.001 s reset boundary. Sine, triangle, opposing ramps and tanh(3 sin) are design choices. Rate, depth, mix, switch weights, pan law and crossover use 16 ms smoothing. Wave output uses 2 ms smoothing. The derived one-pole step is 1 - exp(-1/(fs T)). These are product decisions, not vintage measurements.

## Optical and bias

Given bipolar LFO v and threshold s, the light target is max(0, ((1+v)/2-s)/(1-s)). Smooth with the rise or fall coefficient. Optical gain is 1 - depth times light. Neon uses 2/28 ms and s=0.38. Incandescent uses 9/47 ms and s=0.08. Both sets are estimated. Neither models separate extinction hysteresis.

For bias, u=(1+v)/2, e is the stereo peak with 55 ms exponential release and d is normalized depth. Output is x times [1 - d u (0.8+0.2u)/(1+0.12e)] divided by [1+d(0.045e+0.06x^2)]. This empirical curve has no tube operating point or measured sag reference.

## Harmonic

At the selected corner f, k=tan(pi f/fs), g=k/(1+k). The Tustin update below yields low l and residual high h=x-l. Output is l[1-d(1+v)/2]+h[1-d(1-v)/2]. The sum at zero depth is x. The 650 Hz default and 150 to 1500 Hz range are design choices. A complementary pair does not establish the loaded response of a tube circuit.

## Uni-Vibe

One shared resistance R=24000 times 2^((0.5-light) times d times 5) ohms drives C=[15,220,470,4.7] nF. At full depth the mathematical limits are about 4.24 to 135.76 kOhm. The base and span are estimates. Four distinct measured photocell curves are absent.

For each stage g=1/(1+2 fs R C). With state z, compute t=g(x-z), l=z+t, z'=l+t. The stage output is 0.99l-0.945(x-l). For fixed g the low branch transfer is g(1+z^-1)/(1-(1-2g)z^-1), where z^-1 denotes one sample of delay. Pole 1-2g lies strictly inside the unit circle for positive finite RC in exact arithmetic. This is an unprewarped bilinear low-pass. At DC the stage gain is 0.99 and at Nyquist it is -0.945. Shared gains are estimates. No separate blocking capacitor, nonlinear transistor model or per-stage optical fit is present.

Chorus averages dry and cascade. Vibrato selects the cascade at full Mix. A smoothed linear blend connects them. Depth zero holds R fixed, so phase coloration remains. Mix zero is dry. A future equal-power transition must be checked for correlated-path level increases.

## Stereo Auto-Pan

For p=depth times the quarter-cycle-offset waveform, theta=pi(1+p)/4. At full Mix and a settled Power selection the gains are cos(theta) and sin(theta), so squared gains sum to one. Mono-safe scales both by 2/(cos+sin), so their sum is two. Thus for identical channels x, Power preserves x squared and Mono-safe preserves (L+R)/2=x. These are different guarantees. Neither guarantees a flat sum for arbitrary stereo material.

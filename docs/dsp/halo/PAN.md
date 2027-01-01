# HALO 0.9.82-H | Stereo Auto-Pan and shared clock

## Listening

Select Auto-Pan, Sine, Free, 0.65 Hz, 85% Depth and 70% Mix. Compare
both pan laws in stereo. Switch the monitor to mono for a second pass.
Leave at least 6.1 dB of sample headroom for full-range Mono-safe pans
of identical inputs, plus margin for intersample peaks. Trim the input
or downstream output if needed. RigX does not clip or limit inside this
stage. A fixed unity mono sum and a constant power curve cannot both
hold as the image moves across the stereo field.

## Derivation

For position p = depth times the quarter-cycle-offset waveform, let
a = cos(pi (1+p)/4), b = sin(pi (1+p)/4), and m = Mix in [0,1].

Mono-safe moves signal from the receding side. With t = m (b-a)/(a+b),
set D = t L for rightward motion, or t R for leftward motion.
Output (L-D,R+D) sums to L+R for every sample, including unrelated
stereo, inverted polarity and partial mixes. The center is unchanged.
At an extreme, both channels sum into one. Identical signals reproduce
the previous normalized panner, with up to twice the input amplitude
on one side. Anti-phase content can cancel at the extremes. No delay,
decorrelation, envelope detector or per-sample signal division is used.

Power remains a stereo balance law. Form g = (1-m+m a,1-m+m b).
Normalize g to length (1-m) sqrt(2) + m before applying the two gains.
At fixed Mix the squared output sum for equal inputs x is therefore
x^2 times that length squared, independent of position. At full Mix
the center is -3.01 dB per side. Unequal stereo can vary in energy.
The laws crossfade over the existing control smoother. Their separate
invariants apply when the corresponding law and mode are settled.

## Clock and automation

ModLFO.h owns free phase, four-interval tap history, all nine musical
divisions, and the two waveform outputs. The five wave shapes sample
the same double accumulator before stepping. The offset is a quarter
cycle for every shape. The 2 ms output lag smooths discontinuities.
Host PPQ stamps apply once at chunk start. Between stamps the engine
continues at host tempo. Missing tempo falls back to free rate.
HALO's Tap parameter toggles on each tap. Intervals below 100 ms are
ignored. Gaps above 2.001 s restart the history. Rate expression controls
free rate. Depth and Mix expression remain available in every clock mode.
The 16 ms control smoothers settle exactly when float steps round away.

## Reproduce

~~~powershell
ctest --test-dir build-release -C Release -R "RigXHalo|RigXModulation" --output-on-failure
./tools/dsp/halo/RenderDI.ps1 -Pan
Push-Location build-release/halo-di-pan
python ../../tools/dsp/halo/match_pan.py
Pop-Location
~~~

RigXHaloModulation tests 1,001 positions at 21 mixes with 16 stereo
input pairs, plus power, host timing, tap boundaries and automation.
The maximum absolute sum and squared gain errors were 5.97e-8 and
7.16e-7 or less. All 285 non-pan rows in AUDIO_0.9.82-H.csv match
Phase G exactly. These are mathematical checks, without an LTspice deck.

The 5,899,440-frame mono DI was duplicated into stereo. Raw Mono-safe
and Power reached +3.89 and +0.50 dBTP in floating point. Constant gain
brought the listening files to -23.98 and -23.99 LUFS, with true peaks
of -6.02 and -6.91 dBTP respectively. Check the sum and power on the raw
files before loudness matching.

All 102 Release tests passed. TIMING_0.9.82-H.csv records local wall
times. Mode 4 is Auto-Pan with Mono-safe selected.

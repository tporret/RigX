# HALO 0.9.82-E | Optical Tremolo

Development build, 2026-12-31. [Production model](../../../source/dsp/halo/OpticalTremolo.h), [independent reference deck](../../../tools/dsp/halo/tremolo.cir), [reference trace](TREMOLO_TRANSIENT.csv) and [tests](../../../tests/OpticalTests.cpp).

## Scope and provenance

The [Fender Deluxe Reverb AB763 drawing, sheet 1](https://schematicheaven.net/fenderamps/deluxe_reverb_ab763_schem.pdf) places the 50 kOhm reverse-audio intensity control at the vibrato channel output ahead of the 220 kOhm mixing resistor. The photocell shunts the wiper to ground. [Rob Robinette's circuit analysis, tremolo section](https://robrobinette.com/How_The_AB763_Deluxe_Reverb_Works.htm) explains the neon driver and photocell action. These sources support the topology. HALO retains its existing host-synced or free LFO, selectable waves and expression control. Neither source supplies a measured optical transfer curve for this build.

The model is a midband gain control. It replaces the previous direct multiplication by an estimated light envelope. It does not simulate the full tube oscillator, coupling capacitors, amplifier distortion, noise or ticking. There is no audio delay, envelope detector or new automation parameter. The same gain drives both channels. No Uni-Vibe coefficients changed.

## Derivation and estimates

- Map the smoothed bipolar LFO to u in [0,1]. Ignite at u >= 0.38 and extinguish at u <= 0.26. Retain the previous state in between. The 0.38 threshold comes from the previous implementation. The extinction level and current law are estimates in normalized units.
- While lit, light = 0.2 + 0.8 clamp((u-0.26)/0.74,0,1). Otherwise light is zero. A 2 ms rise and 28 ms decay reuse HALO's prior estimates. The CdS state follows light with an exponential step of 1-exp(-1/(sampleRate times tau)). Separate attack and recovery prevent instant gain changes at the switching thresholds.
- Estimated Rcell = 2,000,000 times 0.001 raised to the power exposure^0.70 in ohms. The 2 kOhm bright and 2 MOhm dark limits and gamma are uncalibrated. No Uni-Vibe measurements were transferred to this coupler.
- For normalized depth d, top = 50000(1-d)/(1+4d), bottom = 50000-top. This estimated reverse taper puts the wiper 5/6 of the way from ground at half travel. P = top + (bottom parallel Rcell).
- Reduce the source to 38 kOhm and the downstream branch to 220 kOhm in series with an estimated 220 kOhm termination. With Z = 38 kOhm parallel 440 kOhm, the normalized gain is [P/(P+Z)] divided by the same expression with a dark cell. Normalization removes static insertion loss. Depth zero is unity. Full depth is a finite cut, not a mute.

## Verification

LTspice 26.2.1 on Windows, normal solver, trap integration, 27 C, relative tolerance 1e-7, 5 microsecond maximum timestep. The run folder is build-release/halo-spice-1ac7bf67191f4674ad00833342379dbd. The raw file contains 83,573 time points. Its SHA-256 digest is 671D4928E31A9AB90D714ADA93B5DF7EEC0886EEC1CC81AB5612FF81A844B314. The original deck digest is 05E23F1E3CD2266D45708643F45F2A5835D4B17470B4E2919164875F88C057A2.

A 0.32 drive plateau is dark before a full drive pulse and lit after it. Returning to zero turns the neon off and lets the cell recover. A switched source and integrating capacitor drive four physical resistor dividers in the netlist. A 0.01 ohm resistor approximates the end stop. The extractor normalizes each node by its own dark voltage. Timing uses 1 microsecond reference edges and midpoint-sampled C++ steps.

| Depth | Maximum attenuation for this pulse |
|---|---:|
| 25% | 3.97 dB |
| 50% | 8.23 dB |
| 65% | 11.12 dB |
| 100% | 20.97 dB |

The 401-point fixture at five sample rates gives 8,020 gain comparisons. Rates are 44.1, 48, 88.2, 96 and 192 kHz. Worst absolute gain difference was 0.000155 or less (limit 0.001). Worst absolute exposure difference was 0.000121 or less (limit 0.001). Maximum relative resistance error was below 0.079% (limit 0.5%). The test also checks monotonic intensity, exact zero-depth pass-through, stereo tracking and abrupt expression changes across the five wave shapes. Results verify the reduced model under the stated assumptions. Hardware calibration and listening approval are open.

## Local DI comparison

Use the private 48 kHz mono DI with the optical renderer. Old source is commit 6bc3fbf. The Phase D render matched that older Optical path byte for byte. Both passes use free sine, 4 Hz, 65% depth and 100% mix, with the same start phase and 256-sample blocks. No amp or cabinet. The 122.905 s performance measured -20.31 LUFS before and -21.01 LUFS after. The 440 Hz band gain span increased from 8.53 to 10.76 dB (90th minus 10th percentile of active 50 ms windows). These values depend on the playing and recording. Original input peak plateaus remain. The matched copies use constant attenuation only and both measured -24.0 LUFS. Local recordings and builds remain outside Git.

~~~powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File tools/dsp/halo/RenderDI.ps1 -Optical
Push-Location build-release/halo-di-optical
python ../../tools/dsp/halo/match_di.py
Pop-Location
~~~

For a fresh simulator comparison, run in desktop PowerShell from the RigX root. Keep the new folder and use a fresh destination for the extracted trace.

~~~powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/dsp/halo/Run-Reference.ps1 -Deck tremolo
python -B tools/dsp/halo/extract_tremolo.py "<run folder>" build-release/tremolo-check.csv
ctest --test-dir build-release -C Release -R RigXOpticalTremolo --output-on-failure
~~~


## Release verification

All 99 Release tests passed. Comparing AUDIO_0.9.82-E.csv with Phase D, all 35 Optical rows changed and all 320 other rows matched exactly. At 48 kHz with 32 samples per block, Optical took a median 2.8 microseconds (0.42% of the callback budget) on the development machine. See TIMING_0.9.82-E.csv.

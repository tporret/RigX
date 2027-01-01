# FORGE 0.9.83-G | Feedback, presence and resonance

1 January 2027 | [F1 supply](SUPPLY.md) | [Circuit](../../../tools/dsp/forge/loop_decks.py) | [Linear analysis](../../../tools/dsp/forge/feedback.py) | [Measurements](G1_feedback.csv)

**Decision.** Retain G1 as an offline reference for the long-tailed pair,
C3 valves, E1 load and F1 supply. No production DSP, controls, state or
latency changed. A real-time implementation needs its own stability
assessment including delay, sample rate, oversampling and interpolation.

## Feedback network

The [AA864 drawing](https://el34world.com/charts/Schematics/Files/Fender/Fender_bassman_aa864.pdf)
provides the 820 ohm return and 100 ohm shunt at the tail/reference
capacitor junction. [Aiken](https://aikenamps.com/index.php/designing-for-global-negative-feedback)
describes global feedback and damping. [Robinette](https://robrobinette.com/Voicing_an_Amp.htm)
describes the presence shunt and bass attenuation in the feedback path.
The following component choices and buffered sensing are RigX design
assumptions. They are not attributed to Fender.

- Sense the 8 ohm secondary with reversed polarity because D2's driven
  plate inverts. Ideal buffers isolate both sides of a 5.6 kOhm, 10 nF
  RC filter. Its 56 us time constant reduces ultrasonic loop gain.
  Assume 68 pF shunt loading at each driver plate. The open control
  grounds the 820 ohm return and keeps both plate loads.
- Presence p from 0 to 1 shunts the feedback node with p times 680 nF.
  This is a variable-capacitance abstraction. Depth d adds 2200 d ohms
  in parallel with 1 uF in series with the 820 ohm return. Its zero
  setting bypasses that branch. Depth also changes the DC tail return.
  The names identify settings in the offline tests only.
- The speaker is the free-air electrical model. The feedback path uses
  a buffered voltage probe, so it does not draw current from the load.

## Independent loop checks

Freeze the light-drive supply means. Linearize each valve with its
470 ohm screen resistor, and solve the driver twice with either the
source or the feedback port excited. The latter transfer, including
the sensing filter but excluding the polarity reversal, is T.
Closed gain is source gain divided by 1+T. Remove the load divider
to estimate output impedance with feedback as
Zo / (1 + T (1 + Zo/Zspeaker)). At 94 Hz the estimated magnitude
falls from 89.10 ohms open to 6.78 ohms closed and returns to 15.63
ohms at full depth. At 4 kHz presence raises it from 5.88 to 11.56 ohms.

Scan 0.1 Hz through 10 MHz at 50 intervals per decade on two loads,
ten presence settings and five depth settings. Refine every detected
unity crossing by logarithmic bisection. Check the angular distance to
-180 degrees at each crossing, gain margin at negative-real crossings,
minimum distance from -1 and accumulated argument of 1+T. Require at
least 45 degrees, 6 dB, 0.5 distance and near-zero net winding.

| Load | Minimum angular margin | Minimum gain margin | Minimum distance |
|---|---:|---:|---:|
| Reactive | 48.70 deg | 13.90 dB | 0.613 |
| 8 ohm resistor | 89.34 deg | 26.57 dB | 0.798 |

With full depth and presence off the reactive loop crosses unity at
80.64 Hz on the way up and 58.41 kHz on the way down. Margins are
48.70 and 89.52 degrees respectively. The 7.5% presence test probes
the smaller high-frequency distance seen between endpoints. Margins
are sampled model estimates. The high-frequency behavior of the
simplified speaker, transformer and assumed capacitances is uncertain.
The frozen-rail sweep does not prove large-signal or hardware stability.

## Desktop runs

All seven LTspice runs remain under
build-release/forge-spice-8f79b9dbe2d44a309846f2d46a02a443.
Three 10 mV peak tones run simultaneously. Use coherent complex gain
over 200-450 ms. The 450-650 ms interval drives 2.2 V peak at 200 Hz.
A 0.1 V probe follows for 200 ms. Compare rail means over 400-450
and 600-650 ms. Voltages in the gain columns are V/V.

| Setting | 96 Hz | 1 kHz | 4 kHz | Loud RMS V | Plate drop V |
|---|---:|---:|---:|---:|---:|
| Open | 40.00 | 19.77 | 44.57 | 17.04 | 17.80 |
| Closed, controls off | 7.96 | 6.57 | 11.71 | 8.98 | 3.68 |
| Presence | 7.93 | 6.84 | 19.64 | 8.96 | 3.66 |
| Depth | 17.30 | 6.77 | 11.73 | 12.05 | 7.10 |
| Both | 17.08 | 6.98 | 19.48 | 11.89 | 6.89 |

The equal-input comparison includes a large gain change. Lower plate
drop therefore cannot establish reduced sag at matched output power.
The open trial briefly reaches +0.58 V grid voltage under D2's empirical
conduction model. Closed trials remain negative. Complex gain discrepancies
stay below 0.43% versus the frozen-rail calculation. Halving the intermediate
run step from 4 to 2 us passes the 0.5% metric comparison with a unit
floor. The late second-difference check is a ringing indicator only.

## Reproduce

~~~powershell
python -B tools/dsp/forge/feedback.py
python -B tools/dsp/forge/check_feedback.py
python -B tools/dsp/forge/check_feedback.py build-release/forge-spice-8f79b9dbe2d44a309846f2d46a02a443
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/dsp/forge/Run-Reference.ps1 -Model G1 -TimeoutSeconds 120
~~~

The final command creates another folder. Pass that folder to the third
command for comparison without replacing the archived metrics.

[Phase H real-time implementation](REALTIME.md)

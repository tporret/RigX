# Big Squeeze

Choose **Library > Dynamics > Big Squeeze**. Start after the amp and cabinet so the pedal responds to the finished tone. For a tighter signal going into distortion, try it before the amp instead.

## Explore the three bands

The live spectrum shows the pedal output. Drag either white marker to move the split, or double-click Bass split or Treble split and type a frequency in Hz. Amber marks lows, mint marks mids and blue marks highs. Scroll down in the faceplate for the Mid and High rows.

- **Solo** lets you listen to one or more bands together. Turn every Solo off to hear all three again.
- **Bypass** keeps a band audible but removes its dynamics and makeup gain. Solo a band and toggle Bypass to compare it in isolation.
- **Range** limits the gain change on that band. Set it to 3 dB for light control or 6 dB for firmer palm mutes. At zero the dynamics have no effect, but Makeup still works.
- **Upward** raises notes below Threshold instead of attenuating loud notes. Set Ratio above 1:1 to hear it. The boost stops at Range or 12 dB, whichever is lower. It fades out for very quiet signals near the noise floor. The band meters show boosts with a plus sign and reductions with a minus sign.
- **Delta** plays the phase-aligned dry bands minus the processed bands, including Mix and Makeup, before the final Output trim. With Upward on, you hear the added detail with inverted polarity. For compression alone, set Makeup to zero. Silence at 0% Mix or with all bands bypassed is expected.

Solo and Delta can be combined. Both are saved with the rig, so turn them off before saving a normal performance sound. Older 19-control rigs load with the new switches off and Range at 60 dB.

## Factory sounds

**Low string grip** is a fast low-end compressor. **Clean balance** applies lighter compression across all three bands. **Quiet detail** adds up to 4 dB of upward midrange gain before the dry blend. **Bounded chugs** caps low-band reduction at 6 dB and midrange reduction at 2 dB.

## Dial in palm mutes

1. Alternate open chords and hard palm mutes. Watch the LOW meter. Lower Low Threshold until the hard mutes show about 3 to 6 dB of reduction. Raise it if open chords lose weight.
2. Adjust Bass split to cover the thump. Start at 160 Hz. Lower it toward 100 Hz to keep more of the low mids, or raise it toward 220 Hz for a broader cut.
3. Shorten Low Release if fast chugs sound weak after the first note. Lengthen it if sustained bass sounds rough. Increase Low Attack to let more of the initial hit through.
4. Leave High Ratio at 1:1 to preserve the pick attack. For sharp treble spikes, try 2:1 and bring High Threshold down until only the loudest hits move the HIGH meter.
5. Compare with bypass at matched loudness using Output. Mix blends compression within each band. The three meters show compressor reduction before Mix and Makeup.

| Band | Default range | Threshold | Ratio | Attack | Release |
| --- | --- | --- | --- | --- | --- |
| Low | Below 160 Hz | -22 dB | 4:1 | 4 ms | 105 ms |
| Mid | 160 to 2400 Hz | -16 dB | 1.6:1 | 18 ms | 150 ms |
| High | Above 2400 Hz | -12 dB | 1:1 | 28 ms | 100 ms |

Each band links left and right gain to preserve the stereo image. Makeup starts at 0 dB. Two fourth-order Linkwitz-Riley crossovers divide the signal. The low path receives matching phase compensation so the bands sum flat at unity gain. Mix at zero retains the crossover phase response. Use pedal bypass for the original waveform.

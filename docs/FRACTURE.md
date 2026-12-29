# FRACTURE

Add **Library > Delay > FRACTURE** after a cabinet or after PATINA. Play a chord and let the strings ring. The default Cloud setting layers short stereo fragments under your live playing. Raise Mix to hear more of the fragments.

## Play the buffer

The cyan waveform shows the last 32 seconds of stereo input as a circular timeline. The white line writes new audio. Violet dots are active grains. The readout shows the actual phrase transport and elapsed seconds. The display sits beside the controls in the RigX faceplate.

- **Position** selects how far back to listen, in milliseconds. The available range grows as you play. **Scatter** randomizes that position by up to a second.
- **Size** sets the nominal grain duration. **Density** sets launches per second in Free mode. Up to 16 grains overlap. Some modes reshape the length or timing.
- **Pitch** transposes grains by up to two octaves either way. **Width** spreads them across the stereo field. **Wobble** adds slow pitch modulation.
- **Feedback** sends filtered grains back to the history. **Filter** rolls off highs. **Reverb** adds space to the grains. **Mix** blends the processed sound with live input.
- **Hold** stops the history from changing. **Reverse** flips the playback direction. **Bloom** fades in a longer, wetter reverb. These are latching switches. Hold and Freeze wait for half a second after the first audible input before holding.
- **Clock** uses the Tempo dial. **Host** follows DAW tempo when available and falls back to Tempo. Division selects grain spacing, including eighth-note triplets. The clock follows tempo without aligning to the bar. Phrase recording is manual.

## Find a sound

| Mode | What to try |
| --- | --- |
| Mosaic | Strum a rhythmic pattern and listen for reordered slices. |
| Cloud | Hold a chord and turn up Scatter for drifting layers. |
| Cascade | Play single notes into a rising sequence of fifths. |
| Shards | Choose 1/16 in Clock mode for short octave jumps. |
| Orbit | Raise Width to hear the grains circle across the stereo image. |
| Bloom | Play sparse swells into long grains, octave accents and a reverb tail. |
| Fracture | Feed it muted picking for erratic pitch, direction and timing. |
| Arp | Play one note with Scatter low for a repeating major arpeggio. |
| Reverse | Let the backward grains swell. The Reverse switch flips them forward. |
| Dust | Use short notes for darker, detuned fragments. |
| Freeze | Select after playing a chord. Adjust Position to explore the held audio. Select another mode with Hold off to resume capture. |

## Record a phrase

1. Set **Phrase** to **Record** to replace the previous take with the current output, including the dry blend and reverb.
2. Choose **Play** to close and repeat the take. At 60 seconds recording automatically changes to playback. The display shows PLAY even if the command selector still says Record.
3. Adjust **Level** for the recorded phrase. Play over it, or select **Overdub** to add layers. Switch back to Play to end overdubbing.
4. **Stop** keeps the take in memory. **Clear** discards it.

Presets store the sound controls and reopen with the phrase transport stopped. Audio history and recorded phrases are temporary. Record the output in your DAW to keep a performance. At 48 kHz each instance reserves about 34 MiB for the two stereo buffers.

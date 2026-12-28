# RigX Jam · Phase 9B

Use **Rig | Jam** beside the RigX logo. Jam keeps playing when you switch
back to Rig. Press **Stop** in Jam to silence the drums. When stopped, the
audio callback skips synthesis and the room effect. Rig never updates a
hidden fretboard on its timer.

## Play a groove

Choose a groove, meter and BPM, or tap a quarter-note pulse. Count-in adds
one bar of clicks the next time you press Play. Tempo is in quarter notes
per minute for every meter. Compound meters count dotted-quarter pulses,
two in 6/8 and four in 12/8. The synth mixes into the stereo master after
the guitar chain. Leave headroom for the sum and adjust Drum Volume as needed.

- Energy moves from closed hats to open accents, then ride and crash.
- Complexity adds ghost notes at 32, fills every eight bars at 55, and
  fills every four bars at 80. Set it below 32 to hear the exact grid.
- Room Send adds short stereo reflections.
- **Pattern +** opens four lanes of 16 pads per bar. Lit dots mark hits.
  Choosing a new groove resets the pads. Changing meter adapts the factory
  groove and leaves an edited pattern intact. Undo restores earlier edits.
  In 3/4 the last beat has extra subdivisions. In 6/8 and 12/8 pads follow
  compound subdivisions. Blues Shuffle delays offbeats in 4/4.

## Sync the looper

Quick Insert chooses the first empty PRE slot. If all are occupied, add a
PRE slot in Rig. If the looper is bypassed, use Enable. The Jam controls
operate the same tracks as the [Pre-Amp Looper](PRE_AMP_LOOPER.md).

**Looper First** follows Track 1 during playback. Record a phrase, finish
the pass, then press Play in Jam. Set assumed bars on the Rig faceplate.
The estimate uses Phase 9A's four-beat assumption. Choose Drums First for
a new take tied to a different meter. Track 1 wrap resets the drum phrase.

**Drums First** uses Jam tempo. Turn on Bar snap, start the drums, then
press Rec. ARMED means the action is waiting for a downbeat. Press End to
finish at the next bar. Dub also snaps to bar boundaries. Press the same
armed button again to cancel. Stopping the drum clock cancels pending
actions. The looper and drum play buttons remain independent.

## Read the neck

The highest string is on top. Fret 0 is the open string. Root notes are
amber, thirds and fifths are bright, and other scale tones are subdued.
Switch Note Names to Intervals to see degrees relative to the selected key.
Pos 1–5 show five-fret windows starting 0, 3, 5, 7 and 10 frets above the
lowest string's first root. These are viewing filters, not fingering rules.

Rig presets and editor undo store the meter, tempo, count-in, key, scale,
tuning, label mode, position, groove, four pattern masks and drum controls.
Transport, tap history, synth tails and recorded audio are session-only.

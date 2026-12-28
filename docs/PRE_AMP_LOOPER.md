# Pre-Amp Looper · Phase 9A

## Using the block

Choose **Library → Utility → Pre-Amp Looper**. Use a PRE slot before the
split, or a Serial slot (RigX maps the Serial section to PRE). Put amps and
cabinets after the looper so changes to their controls affect playback.
Recording always takes the stereo graph input. Dry Monitor passes the live
signal at the slot, including any earlier effects. Loop Mix controls playback.

1. Press **Rec** on an empty track. Press **End** or **Play** to finish and
   play immediately. Each track has its own length, up to 60 seconds. At
   capacity recording switches to playback automatically.
2. Press **Dub** to add the live DI for one trip around the loop. Press it
   again to finish early. Pause during a dub commits that partial pass.
   Undo and Redo on the strip affect only the most recent overdub.
3. **Pause** holds position. Mute and Solo leave the transport running.
   Multiple tracks may be soloed. Mute takes priority. Double-click a level
   knob for unity. Track 1 supplies the BPM display.
4. **Clear** and **Clear All** discard audio, including overdub history.
   Removing and adding a fresh block or changing sample rate also starts a
   new audio session. Save captures separately if needed before closing RigX.

The .rigx file and editor undo history store normalized track levels,
mute/solo, Dry Monitor, Loop Mix, bars, sync direction, quantize preference
and the slot bypass flag. They never store samples, transport commands or
playhead positions. Changing configuration or moving the same block within
PRE preserves the running audio session. Loading a rig into an empty graph
starts with empty tracks. Editor undo cannot recover discarded audio.

## Clock contract

Read GraphEngine::looper directly. Check isActive() before using clock data.
It indicates that the block is installed and enabled. isPlaying() follows
Track 1 playback and overdub, even when its output is muted. The other tracks
can play independently of the reference track.

getLoopLengthSamples() and getEstimatedBpm() are zero until the first track
has a completed pass. The estimate assumes four beats per bar and folds
240 × bars × sample rate / length by octaves into 60–200 BPM. Bars accepts
1, 2, 4 or 8. getPlayheadNormalized() gives the next position in the
reference loop. During initial recording its progress represents capacity
used. Atomic meters update at the end of each DSP block, independently.

SyncMode defaults to LooperFirst. Phase 9B connects these hooks to the
[Jam tab](JAM.md). In Drums First with Bar snap enabled, recording and
overdub commands are scheduled at the next drum bar boundary.

## Real-time implementation

The message thread sends commands via a single-producer, single-consumer
queue. The render thread owns the transport and sample banks. Each track
has two preallocated stereo banks and one bank-selection bit per frame.
Overdub writes the alternate frame. Undo/redo flips the affected bit range
including partial passes across the seam. Approximate bank storage at
48 kHz is 177 MiB total for four tracks including selection bits. Storage
is allocated when the looper is first prepared and retained for reuse until
the graph is destroyed. Transitions and level changes use 3 ms ramps.

Run the five RigXLooper_ tests in CTest. The Release test counts C++
allocations on the render thread. The MSVC Debug test uses the CRT heap hook.

# RigX — Your tone. Your gear. Your rules.

A free guitar workstation for Windows x64. Build custom signal chains, load your favorite plugins, explore amplifier captures, practice and record. Run RigX standalone or as a VST3 effect in your DAW. No subscriptions.

**RigX v0.9.82 development build** updates HALO with a four-stage optical Uni-Vibe and reconstructed Optical, Tube Bias and Harmonic tremolos, plus stereo Auto-Pan and a shared modulation clock. Check **Settings → About** for the version and format.

**Factory tones** — All 25 factory rigs use five Amalgam Audio amp-and-cab captures. Download them separately using the [capture setup guide](assets/starter_pack/Factory/README.md). The native effects work without these downloads.

[Download RigX v0.9.8 for Windows x64](https://github.com/tporret/RigX/releases/download/v0.9.8/RigX-v0.9.8-Windows-x64.zip) · [Release notes](https://github.com/tporret/RigX/releases/tag/v0.9.8) · [DSP measurements](docs/DSP_ENGINEERING.md) · [Changelog](#changelog)

## Quick start

1. Open **Settings → Audio & MIDI** in standalone and select your interface. Start with the output low. In a DAW, choose the interface in the host and monitor the guitar track.
2. In **Guitar input**, play a few chords and choose the channel that responds. Lower interface gain if the meter approaches clipping.
3. Click the rig selector to browse **Factory**, **Personal** or **Favorites**. Select a rig to inspect its blocks and missing dependencies, then choose **Load rig**. Tags, author and notes stay on this computer.
4. Double-click an empty slot to search the **Library**. Use **Import** for personal captures and IRs. **Refresh** updates the file list. **Scan FX** checks trusted plugin folders.
5. Use **Save As** for your own version of a factory rig. Keep its captures and IRs with it when moving a project. A `.rigx` file references those files and does not embed them.

For keyboard navigation, see **Settings → Keyboard**. On the signal chain, the arrow keys move between slots, **B** toggles bypass and **Enter** opens the Library for an empty slot. Click a parameter readout to type a value. **Shift-drag** makes fine adjustments and **Ctrl-click** restores the default.

## Installation on Windows

Extract the complete ZIP. Run `Standalone/RigX.exe` with its adjacent assets folder, or copy the entire `VST3/RigX.vst3` bundle into your VST3 directory and rescan. The binaries are unsigned. Keep the licenses with the distribution.

Follow the [five-capture setup guide](assets/starter_pack/Factory/README.md). The assets root is `Standalone/assets` or `VST3/RigX.vst3/Contents/Resources/assets`. Install captures before copying the plugin. You can build a rig with the native effects without these downloads.

Try **23 - Chisel Point** for SCULPT dynamic EQ, **24 - Copper Bloom** for EMBER multiband drive and **25 - Dead Air** for HUSH Live before a high-gain amp.

## Build a signal chain

1. In the standalone app, open **Settings → Audio & MIDI** and select your audio device, guitar input and stereo outputs. The Windows build supports ASIO. In a DAW, use the host's audio settings.
2. Open **Rig**, select an empty slot and choose a block from **Library**. Start with Serial for a single chain. Choose parallel paths, cascaded splits or Nested Dual to blend multiple tones. RigX compensates for reported processing latency across branches.
3. Choose **NAM Capture Loader** to open a `.nam` file directly. No separate NAM plugin is required. **AIDA-X Loader** loads compatible models. Add **Dual-IR Cabinet** after an amp-only capture to blend two cabinet impulse responses.
4. Select a block to edit its faceplate. Use **Open Native UI** for hosted effects that provide an editor. Use **Save** to store your rig as a `.rigx` preset.

## Audio timing

The toolbar CPU percentage is a moving average. A red LATE indicator means a RigX processing call took at least one buffer period. At 48 kHz and 128 samples that is 2.67 ms. IN and OUT indicate full-scale peaks separately. Driver interruptions outside RigX can still cause dropouts without lighting LATE.

## Pedal captures and reverb impulses

- Under **Drive**, choose **NAM Pedal** and open a pedal-only .nam file before your amp. Drive trims the signal into the recorded setting. Low and High shape the output. Mix blends in the latency-aligned dry signal.
- Under **Reverb**, choose **IR Reverb** after your cabinet and open a mono or stereo .wav impulse (up to 30 seconds). Start at 25% Mix or use 100% on a wet return. Level controls the wet signal. Decay at maximum preserves the original tail. Turn it down to blend in a damped version. Static impulses cannot recreate evolving pitch shifts or modulation.
- Use the file menu or arrows on either faceplate to step through the folder. Browse changes folders. Save the rig and keep the selected files at their saved paths. Use **Dual-IR Cabinet** for speaker impulses.

## Stereo level meters

**IN** shows the incoming L/R channels before RigX input selection. **OUT** shows the final L/R signal after the rig, Jam, master limiter and tuner mute. With a guitar plugged into input 1 and Mono left selected, only the left input meter may move while both output meters respond.

The bars show sample peaks from -60 to 0 dBFS. Amber starts at -12 and red at -3. White markers and numbers hold each peak for 1.5 seconds. A red lamp beside a channel stays on if a sample reaches 0 dBFS. Click the meter area to reset holds and lamps. These are sample peaks, distinct from the master limiter's true-peak estimate.

Play your loudest passage. If IN clips, reduce interface gain. If only OUT clips, check the rig output, parallel mixer levels and Jam volume. Click to clear the lamps and check again.

## New rigs and routing templates

Choose **+ New** next to Load and Save. **Empty Serial** opens 12 empty slots and keeps your input selection. **Mono left (1)** or **Mono right (2)** copies one input to both sides before processing. **Stereo** preserves both input channels. All three start a fresh serial chain. Use **Change input only** to keep your current effects.

Routing templates keep your current input. For a guitar connected to input 1, select Mono left first. Select **Split** or **Mix** in the chain to adjust the result.

| Template | Starting signal path |
| --- | --- |
| Dual Amp — Hard Left / Right | Full-range mono paths, A hard left and B hard right at full blend. Choose empty paths or select two NAM files in A/B order. |
| TWIN - Dual Amp L/R | TWIN in PRE sends the original left to A and a humanized double right to B. Choose empty paths or two NAM files. |
| Dual Amp — Center Blend | Same amp choices with both paths centered at 50% blend each. |
| Wet / Dry | A carries fully wet Afterglow at 25% blend. B carries dry guitar at 75%. |
| Wet / Dry / Wet | Patina left and Afterglow right at 25% each, dry guitar centered at 75%. |
| Parallel Effects | Dry A at 75%, fully wet Patina B and Afterglow C at 25% each. All three are centered. |
| Bass — Crossover Split | Linkwitz-Riley crossover at 180 Hz. A carries lows and B carries highs, both at full blend. |
| Acoustic — Dual IR | Choose two WAV impulse responses for a single Baffle block in a serial chain. |
| TIMBER - Dual IR | TIMBER followed by Baffle with two user-selected WAV impulses. |

**Save \*** marks unsaved rig settings. Click **Save** to update the current personal file or choose **Save As** to write a separate copy. New and factory rigs need a personal filename. Undo and Redo can switch back across a rig replacement, but recorded loop audio cannot be recovered this way. Save your settings before closing the editor.

## Factory presets

The preset selector and Library include [15 song-inspired rigs and ten original showcase presets](assets/starter_pack/Factory/README.md) using native RigX effects. See the guide for pickup suggestions, download links and redistribution restrictions.

## Live MIDI and MIDI Learn

1. In standalone, open **Settings → Audio & MIDI** and enable your controller in the MIDI input list. In a DAW, route MIDI to the RigX VST3 effect. The light beside **MIDI Learn** flashes on CC, note and program messages.
2. Click **MIDI Learn** in the footer, then click a knob, slider or supported button. The amber outline marks the waiting control. Move the pedal or press a switch. Learn closes automatically. To cancel, click **MIDI Learn** again. Enable **Omni** before learning to accept any channel.
3. Right-click the control to check the assignment, relearn, clear, invert an expression pedal or choose **Toggle** or **Momentary** on switches. Toggle responds to a CC crossing 64 upwards. Momentary follows the switch and can be inverted. If the controller itself alternates 127 and 0 on each press, choose Momentary. A Note On triggers a switch and Note Off releases it.
4. Save the rig. Each file and DAW session stores up to 256 assignments. Undo and Redo include mapping edits. **Global map** keeps the current assignments when opening another rig file in this editor. Slot assignments use physical positions. A parameter waits for the matching block or plugin in that position.

Try CC 11 on Flux cutoff and a footswitch on a slot's **Active** button or card footer. You can also learn Input mute, Tuner, Master Limit, Snap A/B, Jam transport and tap tempo, track record, play/pause, overdub, mute, clear, Clear All and Bar Snap. The input mute fades the dry input while Jam continues. The tuner reads the signal before this mute.

Learn a Program Change on **Snap A/B** to alternate snapshots. Both sides share the same MIDI map. VST3 hosts vary in MIDI support. Host program selection appears as a channel 1 program change, and a host may suppress repeated selection of the same program. Use CC or notes for repeated footswitch presses in those hosts.

Native expression controls use a 20 ms ramp updated at most 64 samples apart. MIDI never calls third-party editors, changes host latency or restores a snapshot inside the audio callback. Hosted controls receive coalesced values on the message thread. Tuner navigation requires an open editor.

Run the MIDI checks with `ctest --test-dir build-release -C Release -R RigXMidi --output-on-failure`.

## FOUNDRY capture changes

When changing models in one slot, RigX prepares the replacement in the background. A newer request supersedes a pending selection. A failed manual load leaves the previous capture in place. Compatible equal-latency swaps blend over 10 ms. Changing the host sample rate can temporarily pass dry audio while RigX reloads the capture and updates delay compensation.

DAW sessions retain unavailable captures and their settings. If the saved host rate still matches, RigX preserves a missing FOUNDRY slot's saved delay. Restore the original file and recall the session to recover the capture. See the [model lifecycle tests](docs/dsp/foundry/LIFECYCLE.md).

## NAM input calibration

For the lowest monitoring delay, match the host rate to the capture's training rate. FOUNDRY and NAM Pedal convert fixed-rate models automatically. A 48 kHz model adds 130 samples at 44.1 kHz, zero conversion delay at 48 kHz and 258 samples at 96 kHz. Host compensation aligns playback paths. The conversion delay still applies to live monitoring. See the [rate measurements](docs/dsp/foundry/RATES.md).

Select a loaded **NAM Capture Loader** block. In the calibration strip above the knobs, choose the exact interface and generation. Set the hardware to its instrument or Hi-Z input, minimum gain, without a pad or boost. In a DAW, place RigX first on an unprocessed input at unity gain.

1. The dropdown sets **Interface**, the analog input level in dBu that reaches digital full scale. Existing rigs keep their stored setting. New slots default to +12 dBu. New FOUNDRY slots skip input correction when the capture has no input reference. Legacy rigs retain the +12 dBu fallback.
2. Turn the guitar volume up. Click **Check 10 s** and play the loudest chords and single notes you expect to use. The check measures ten seconds of incoming audio before any RigX blocks. It reports the larger left/right sample peak in dBFS, flags clipping and weak signals, and checks for a silent channel. If your DAW suspends processing, enable input monitoring or start playback.
3. Leave normal guitar dynamics intact. The check does not normalize the DI or change gain. If the interface clip light comes on, correct it at the hardware and check again. FOUNDRY defaults to **Mono Sum**. A signal on only one side reaches the model about 6 dB lower than the same signal on both sides. Choose **Mono Left** or **Mono Right** for a single source, or **Dual Mono** for independent processing of both channels. These choices operate on the signal reaching the slot. Select **Stereo** at the rig input to preserve separate inputs.
4. For another interface or a known different gain setting, select **Manual** and adjust Interface. For example, adding exactly 6 dB of analog gain to a +16 dBu instrument input makes its effective reference +10 dBu. Playing alone cannot determine an unknown analog reference.

**Input Cal** defaults to **Metadata**. RigX applies the interface reference minus the capture reference, plus Input trim. Choose **Manual** and set **Send Ref** to the known capture send level in dBu to override the file. **Off** leaves only the trim. **Legacy** preserves the earlier reference limits and fallback.

**Output Mode** defaults to **Raw**. **Calibrated** applies capture output dBu minus interface dBu. **Normalized** uses the stored loudness to target -18 dB. Missing output or loudness metadata falls back to Raw for that mode. Corrections are limited to +/-48 dB per stage. Check your output level before raising monitor volume. Changing output mode also changes how hard you drive FORGE.

**DC Block** is off by default. Enable it for captures with a persistent DC offset. It applies a 5 Hz high-pass after the model with a 20 ms fade and no added latency. **OUT** in the calibration strip shows FOUNDRY's sample peak before slot bypass and downstream effects. Amber at 0 dBFS or above warns of high drive. Lower Output to reduce the level into FORGE without changing the model's input. The block preserves floating-point peaks above full scale. Check the final output meter separately.

The profile ID and numeric reference are saved per NAM slot in presets, snapshots and DAW state. The numeric value remains authoritative. The peak measurement is temporary.

| Instrument input | Reference at minimum gain |
| --- | ---: |
| [Focusrite Scarlett Solo (4th Gen)](https://userguides.focusrite.com/hc/en-gb/articles/17505454908562-Scarlett-Solo-4th-Gen-Specifications) | +12 dBu |
| [Focusrite Scarlett 2i2 (3rd Gen)](https://userguides.focusrite.com/hc/en-gb/articles/23031328747026-2i2-3rd-Gen-specifications) | +12.5 dBu |
| [Focusrite Scarlett 2i2 (4th Gen)](https://userguides.focusrite.com/hc/en-gb/articles/19640392541202-Scarlett-2i2-4th-Gen-Specifications) | +12 dBu |
| [MOTU M2 (front instrument)](https://cdn-data.motu.com/manuals/usb-c-audio/M_Series_User_Guide.pdf#page=28) | +16 dBu |
| [MOTU M4 (front instrument)](https://cdn-data.motu.com/manuals/usb-c-audio/M_Series_User_Guide.pdf#page=28) | +16 dBu |
| [Audient iD4 MKII (DI)](https://support.audient.com/hc/en-us/articles/360055048851-iD4-MKII-Technical-Specifications) | +12 dBu |
| [Audient iD14 MKII (DI)](https://support.audient.com/hc/en-us/articles/360054621132-iD14-MKII-Technical-Specifications) | +12 dBu |
| [IK AXE I/O (instrument 1/2)](https://ikmultimedia.com/products/axeio/?pkey=axe-io) | +14 dBu |
| [IK AXE I/O ONE](https://ikmultimedia.com/products/axeioone?p=specs) | +10.5 dBu |

[Interface profiles](assets/interface_profiles.json) are embedded in the standalone and VST3 at build time. Rebuild after editing the catalog.

## Precision tuner

Choose **Tuner** next to Rig and Jam. Play one string at a time with the other strings muted. The tuner reads the stronger dry input before the rig, including before Transpose. It uses no effect slot and adds no latency to the audio path.

- **Auto** finds the nearest chromatic note. The needle shows ±50 cents. Amber indicates flat or sharp, and green indicates a pitch within one cent of the target.
- For a fixed target, select Standard, Drop D, Eb Standard or DADGAD, then select a numbered string. String 6 is the lowest. The cents readout continues beyond the meter range. Return to Auto for chromatic detection.
- **A4** defaults to 440 Hz and adjusts from 432 to 446 Hz independently of Jam.
- **Mute output** fades the entire mix to silence while tuning, including drums and loops. Playback continues. Switching tabs or closing the editor restores the output. Tuning preferences belong to the current app or plugin instance and are independent of rig presets.

The detector uses about 0.11 seconds of input history. Audio capture runs only while the tuner is active. Pitch analysis runs on the editor timer. Run the generated-signal and editor checks with `ctest --test-dir build-release -C Release -R RigXTuner -V`.

## Built-in effects

[View the Core Series faceplates](docs/Core-Series.png). Search the Library by the new name, previous name or effect type. The new names are display labels. Existing presets, MIDI mappings and host automation retain their identifiers.

| Family | Blocks |
| --- | --- |
| Dynamics | Latch (Noise Gate), Silence, Squeeze, Big Squeeze, Ceiling |
| Boost, drive and distortion | Lift, Verdant, Honeycomb (Yellow Drive), Riot, Velvet, Chainsaw, EMBER, NAM Pedal |
| EQ | Contour, SCULPT, TIMBER |
| Modulation | Lagoon (Blue Chorus), Dimension, Mach One (Jet Flange), Sunspin (Warm Phase), Flux, PATINA, TWIN |
| Delay | Patina (Bucket Delay), Parallax (MicroPitch Delay), Prism (Crystals Reverse Delay), Nebula, FRACTURE |
| Reverb | Afterglow (Ambient FDN Verb), Ethereal, IR Reverb |
| Utility | Transpose, Relay (Pre-Amp Looper) |
| Amp and cabinet | Foundry (NAM Capture Loader), Kiln (AIDA-X Loader), [FORGE](docs/POWER_AMP_TSM.md) (Power Amp), Baffle (Dual-IR Cabinet) |
| Routing | Fork (Splitter), Alloy (Mixer) |

### TWIN

Try **21 - Rivet Line** for tight Metal doubles or **22 - Glass Horizon** for clean Quad arpeggios. Both use the existing factory captures.

Choose **+ New > TWIN - Dual Amp L/R** and select two NAM captures or empty paths. Add a cab after each amp as needed. For a single guitar, select the mono input your guitar uses. Keep **Width at 100%** and **Mix at 50%** for separate takes. With an existing Dual Amp rig, put **Mod > TWIN** last in PRE and set **Split mode** to **Left / Right**. Keep stereo effects that blend the two channels after the mixer.

- Start with **Studio** for rhythm parts. **Metal** shortens the delay and emphasizes picks. **Loose** allows more timing scatter. **Acoustic** reduces pick and level differences. **Quad** groups the original and three simulated doubles into two pairs.
- Raise **Tightness** for a shorter gap. **Variation** changes timing and level on detected attacks. **Detune** controls independent pitch drift in cents. **Attack** varies pick emphasis. Turn **Tone** left for darker doubles or right for brighter ones.
- **Width** narrows the stereo image as you turn it down. **Mix** runs from dry through an even balance to doubles only. Try **Locked riffs** and **Four takes** in the pedal preset menu.

### Big Squeeze

Drag the crossover markers to adjust the splits. Solo or bypass each band, limit gain reduction with Range, and use upward compression to lift quiet passages. Enable Delta to hear the difference. See [Pedal tools](docs/PEDAL_TOOLS.md) for precision editing, A/B comparisons and presets.

Choose **Library > Dynamics > Big Squeeze** after the amp and cabinet. Alternate open chords with hard palm mutes and adjust Low Threshold until the LOW meter shows about 3 to 6 dB of reduction on the mutes. The default splits are 160 Hz and 2.4 kHz. High Ratio starts at 1:1 so the upper band stays uncompressed.

Each band has its own threshold, ratio, attack, release, makeup gain and stereo-linked gain reduction meter. Set Mix to blend in the uncompressed sound, then use Output to match the bypass level. See the [Big Squeeze guide](docs/BIG_SQUEEZE.md) for crossover and timing tips.

### PATINA and FRACTURE

- **Mod > PATINA** puts four stereo modules in one slot. Pick a sound for Character, Motion, Space and Texture, then try any of the 24 orders. Use Gesture to loop up to 16 seconds of knob movements or Capture to repeat up to four seconds of input. [PATINA guide](docs/PATINA.md)
- **Delay > FRACTURE** takes grains from the last 32 seconds of input. Choose from 11 modes, watch the grains on the waveform, and record up to 60 seconds of processed audio in the phrase looper. [FRACTURE guide](docs/FRACTURE.md)

Start with **16 - Polaroid Summer** for cassette wobble or **17 - Backward Sparks** for reverse delay into fuzz. Try **18 - Clockwork Glass** for arpeggios and **19 - Satellite Drift** for octave-down stereo movement. **20 - Cathedral of Dust** combines PATINA's swells and cassette texture with FRACTURE's Bloom. UNDERTOW lowers the cloud by up to 10 dB while you play. Let a chord ring, engage Hold, then play a melody over it.

Presets recall control settings. Record the output in your DAW to keep captured audio, phrase loops or gesture performances.

### Silence

Choose **Library → Dynamics → Silence**, next to Noise Gate. Put Silence in PRE before drive or a high-gain amp capture. It reduces steady hum and hiss while you play. A gate can still help mute the gaps.

1. Start in **Adaptive**. Mute the strings briefly so the noise floor can settle. Keep the guitar turned up at its playing volume.
2. For a fixed profile, mute the strings and click **Learn**. The faceplate switches to **Learned Profile** and shows **LEARNING**. Let it hear just the noise for about a second, then click Learn again. **PROFILED** means the captured spectrum is in use.
3. **Reduction** caps attenuation at 0–36 dB. Increase **Sensitivity** to suppress more or lower it if quiet notes fade. Raise **Smoothing** for steadier reduction and lower it for faster response. **Mix** blends with the latency-aligned dry signal. Floor shows estimated noise in dBFS, and Reduction shows estimated applied attenuation in dB.

The six shared controls and four Live controls support DAW automation. The saved Engine choice changes latency and is switched from the editor. When automating capture, set Mode to Learned Profile and switch Learn on only during muted input. A rig saves the settings with Learn off. The measured profile stays in the current block through bypass. A fresh instance or sample-rate change needs a new capture. With no profile, the indicator reads **ADAPTIVE**. Spectral remains the default for older rigs and adds 1,024 samples (21.33 ms at 48 kHz), including in slot bypass.

#### HUSH Live

Select **Engine > HUSH Live** for zero added processing latency. Other pedals and the audio interface can still add delay. Switching engines clears the session profile. Learn again after switching. HUSH measures four stereo-linked bands and protects fast attacks and decaying notes.

- Start with **Gate** off. Raise its threshold only if you need quieter gaps. The gate can attenuate beyond Reduction.
- Raise **Pick** to preserve the front of a note. Raise **Sustain** for longer ringing chords. Lower Sustain for tighter stops.
- Turn **Delta** on to hear the input minus the processed output, including Mix and Gate. If you hear too much guitar, lower Sensitivity or Reduction, ease the gate or increase protection. Turn Delta off before playing or saving your rig.

### Ethereal

Choose **Library → Reverb → Ethereal**. Put it after the amp and cabinet for a pad that follows your guitar tone. For a separate ambient layer, use Mix at 100% on a parallel branch and blend it with the dry path at the mixer.

1. Play a sustained chord. Click **Freeze** to latch it, or press **Hold** for a temporary freeze. The indicator shows **ARMED** while waiting for signal and **FREEZE** during the hold. Release Hold or switch Freeze off to fade back to live audio.
2. Raise **Smear** for a longer wash between chords. Set **Spectral Shift** to +12 for octave shimmer or −12 for a lower drone. Use **Low Cut** and **High Cut** to leave room for the lead guitar.
3. **Mix** blends the cloud with latency-aligned dry audio. **Output Level** trims the combined signal.

All seven settings, including the Freeze latch, support DAW automation and preset recall. Hold is temporary. Presets store settings only. Reopening a frozen preset arms the next capture. Bypassing clears the held sound and retains the 2,048-sample path delay (42.67 ms at 48 kHz).

### Transpose

Choose **Library → Utility → Transpose**. For virtual drop tuning, place it in PRE before the amp, set Coarse to −2 and leave Mix at 100%. For an octave-down layer, try −12 and Mix at 35%. The dry signal is delayed to match the shifted path.

- **Coarse** covers ±24 semitones in whole steps. **Fine** adds ±100 cents. Double-click either knob to return to zero.
- **Formants** approximates the original spectral envelope. Try it on vocals or sustained synth sounds.
- **Live 1024** adds 1,024 samples (21.33 ms at 48 kHz). **Detail 2048** adds 2,048 samples (42.67 ms) for improved separation of nearby notes. Both use 4× overlap. Slot bypass keeps the delay for path alignment.
- Quality is saved in rigs, undo history and A/B snapshots. Switch between takes because changing quality rebuilds the slot and clears its history. Coarse, Fine, Formants and Mix support DAW automation.

See the [spectral engine guide](source/dsp/spectral/README.md) for the portable DSP API and test commands.

### Ceiling, Flux and Nebula

- **Dynamics → Ceiling** is a stereo-linked limiter. Set Input, Ceiling and Release, then watch GR for gain reduction. The detector estimates intersample peaks at 4× the sample rate. Lookahead adds 128 samples (2.67 ms at 48 kHz) and RigX aligns parallel paths automatically. Slot bypass retains that delay.
- **Master limit** in the footer applies a separate Ceiling after guitar and Jam drums are summed. It defaults to off. Enabling it adds 128 samples and uses a fixed −1 dBTP target and 120 ms release. A slot limiter plus master limiting adds 256 samples along that path. Switch between takes because the output latency changes.
- **Modulation → Flux** combines low-pass, high-pass, band-pass and notch modes with Tanh, Tape or Tube drive. For auto-wah, try band-pass, Cutoff 450 Hz, Resonance 3 and Envelope +3 octaves. Negative Envelope sweeps down as you pick harder. Set Envelope to zero for LFO sweeps or automate Expression from your DAW.
- **Delay → Nebula** layers up to 16 grains from six seconds of stereo history. Try it fully wet on a parallel branch. Position sets the capture offset, Spray varies it, and Jitter varies pitch. Choose Forward, Reverse or Random and Hann, Tukey or Perc windows. Play a chord before engaging Freeze. A saved freeze setting recalls an empty buffer, so release Freeze to capture fresh audio after loading.

### Spatial effects

All three have slate faceplates and zero added dry-path latency. Try them after the cabinet, or put them on a parallel branch with **Mix** at 100% and blend at the mixer.

- **Ambient FDN Verb** builds a stereo wash with pre-delay, diffusion, modulation, filtering and Gravity for room size. Decay ranges from 0.5 to 60 seconds. Play a chord, let the tail build, then engage **Freeze** to sustain it.
- **MicroPitch Delay** gives the left and right voices independent pitch and delay, plus feedback, cross-feed, tone and width. Try −9 and +9 cents for subtle widening. **Semitones** changes the pitch range from ±50 cents to ±12 semitones.
- **Crystals Reverse Delay** plays overlapping reverse grains at two pitches, initially +12 and +7 semitones. Adjust grain size from 80 to 1,000 ms, then shape the repeats with feedback, spread, diffusion and filtering.

The DAW exposes 72 controls per slot across the nine effects described above. Automation stays at the slot position when you move a block. Its settings travel with the block. Presets store normalized settings and a Base64 patch. Freeze audio and delay tails are temporary.

## Loop and jam

Add one **Pre-Amp Looper** in PRE or Serial. It records the dry stereo input, so you can change the downstream amp and cabinet while a phrase plays. Each of four tracks holds up to 60 seconds and supports overdub, last-pass undo/redo, play/pause, mute, solo, level and clear. Dry Monitor and Loop Mix balance live and recorded sound.

In **Jam > Chords**, choose from 15 progressions and seven voicings. Select a card and choose a suggested chord with **Insert after** or **Swap current**. Charts hold up to 16 bars. **Reset** restores the original progression. Switch to **Scales** and enable **Targets** to highlight chord tones. Save the rig to recall your chart.

Switch to **Jam** to control the same looper, practice over synthesized drums and explore the 0–24 fretboard. The drums feed the master after the guitar effects. They keep playing when you return to Rig. Press **Stop** in Jam to silence them.

- **Looper First** follows Track 1. Set the assumed bars and record a phrase. The estimate assumes four beats per bar.
- **Drums First** uses Jam tempo. Enable **Bar snap** to align recording and overdubs to drum downbeats.
- Tap a tempo or enter BPM, choose 4/4, 3/4, 6/8 or 12/8 and optionally count in for one bar. Choose Classic Rock, Blues Shuffle, Funk, Metal Double-Kick, Lo-Fi / Chill or Acoustic. Adjust energy, fills, volume and room sound, or edit four lanes of 16 steps.
- Choose a key and scale, then select Standard, Drop D, Eb or DADGAD. Switch between note names and intervals, or focus on one of five positions. Amber marks roots and bright notes mark thirds and fifths.

See the [looper guide](docs/PRE_AMP_LOOPER.md) and [Jam guide](docs/JAM.md).

## Plugin library and session recall

Use **Scan FX** for VST3, CLAP and LV2 effects. The menu beside it manages trusted search folders and full rescans. Standalone and VST3 share the Windows catalog at `%APPDATA%\RigX\Plugins-v1.xml`. Startup reads the cache. **Folder…** selects your preset, model and IR library.

Rig files and DAW sessions retain routing, bypass, native settings, hosted patches, Jam settings and looper configuration. **Recorded loops are session-only.** Keep model and IR files available at their saved paths when transferring rigs. See [plugin library and DAW recall](docs/PLUGIN_LIBRARY.md).

## Build and test on Windows

Use Visual Studio 2022 C++ Build Tools, the Windows SDK, Git, CMake and JUCE 8.0.6. Run from the RigX folder in PowerShell with CMake and CTest on PATH. Skip the clone if JUCE is already installed under external/JUCE. The factory audio test requires the separate captures.

```powershell
git clone --depth 1 --branch 8.0.6 https://github.com/juce-framework/JUCE.git external/JUCE
.\build-release.ps1
cmake --build build-release --config Release --target RigXTests RigXPowerTests RigXJamChordTests RigXSpatialTests RigXSpectralTests --parallel 4
ctest --test-dir build-release -C Release --output-on-failure
```

Find the outputs under `build-release/RigX_artefacts/Release/` in `Standalone/RigX.exe` and `VST3/RigX.vst3`. Copy the entire VST3 bundle to install it.

The [portable C++20 spatial library](source/dsp/spatial/README.md) includes independent build instructions. See the [manifest schema](docs/MANIFEST_SCHEMA.md) for effect descriptors.

## Changelog

### v0.9.82-K - HALO development sign-off

HALO is the first reference for the [native DSP engineering standard](docs/dsp/STANDARD.md).
See the [sign-off and open engineering items](docs/dsp/halo/SIGNOFF.md)
for compatibility, regression results and remaining release checks.

### v0.9.82-J - HALO headroom, alias suppression and performance

Existing presets with Uni-Vibe will play quieter. The Chorus wet path is
trimmed by 5.19 dB and Vibrato by 8.52 dB. HALO now limits high-frequency
drive in the nonlinear stages and uses fewer internal steps at high sample
rates. See the [measurements and listening notes](docs/dsp/halo/OPTIMIZATION.md).

### v0.9.82-I - HALO scientific measurement and regression testing

Adds automated buffer, clock, real-time and spectral checks.
See the [qualification record](docs/dsp/halo/QUALIFICATION.md) for
measurements and remaining headroom, aliasing and timing concerns.

### v0.9.82-H - HALO Stereo Auto-Pan and shared modulation engine

Mono-safe now preserves the stereo sum even with different inputs.
Power keeps movement level on equal inputs at partial Mix. Leave headroom
for hard pans. See [pan laws, listening settings and clock tests](docs/dsp/halo/PAN.md).

### v0.9.82-G - HALO Harmonic Tremolo development build

Harmonic now uses the Super 6G4-A bass and treble networks with opposing
modulation. Try Sine at 4 Hz, 65% Depth, 650 Hz Crossover and 100% Mix.
See the [filter measurements and voicing choices](docs/dsp/halo/HARMONIC.md).

### v0.9.82-F - HALO Tube Bias Tremolo development build

Tube Bias now models a pair of 6V6s with a shared moving grid bias.
Try Sine at 4 Hz, 65% Depth and 100% Mix. Raise Depth to hear the
stronger effect near cutoff. See the [circuit assumptions and tests](docs/dsp/halo/BIAS.md).

### v0.9.82-E - HALO Optical Tremolo development build

Optical Tremolo now models neon switching, photocell recovery and a variable shunt. Try Sine at 4 Hz, 65% Depth and 100% Mix. See the [model assumptions and validation](docs/dsp/halo/TREMOLO.md).

### v0.9.82-D - HALO Uni-Vibe development build

HALO now uses four distinct optical responses, frequency-prewarped phase stages and asymmetric saturation. Select **Mod / HALO / Uni-Vibe**. Start with Midnight Swirl and compare Chorus with Vibrato at 100% Mix. Depth controls motion. To hear the dry guitar, turn Mix down.

Existing settings recall unchanged, but presets using Uni-Vibe will sound different. The [engineering report](docs/dsp/halo/IMPLEMENTATION.md) describes the simulation checks, estimated optical and saturation parameters and remaining listening work. This build has not been calibrated against a physical pedal.

### v0.9.81 - HALO vintage modulation

Choose **Library / Mod / HALO**. Try Brown Tide for harmonic tremolo or Midnight Swirl for four-stage Uni-Vibe. These circuit-inspired models have not been calibrated against a specific hardware unit.

- **Effect** selects Optical Tremolo, Bias Tremolo, Harmonic Tremolo, Uni-Vibe or Auto-Pan. Crossover, Vibe Mode and Pan Law appear only for their respective effects. For pure vibrato select Uni-Vibe, Vibrato and 100% Mix.
- **Pulse** sets waveform and clock. Free uses Rate. In Tap mode click Tap once per quarter note. HALO averages four intervals and starts a new sequence after two seconds. Host follows tempo and playback PPQ when available, falling back to Rate without tempo. Both timed modes use Division (T for triplet, D for dotted).
- **Pedal** targets Rate (Free clock), Depth or Mix. Use MIDI Learn on Expression and move the pedal. Heel and Toe are percentages of the range. Swap them to reverse the sweep.
- **Auto-pan** defaults to Mono-safe for mono guitar on both channels. It preserves the sum with up to 6 dB extra peak level on one side. Leave headroom or select Power for equal-power panning, which can lose 3 dB in mono at the extremes. With different left and right material, the balance affects the sum under either law.

### v0.9.8 — DSP and real-time performance

- **Measurement and performance** — Added reproducible signal tests and callback timing runs. Fully wet slots avoid unnecessary dry-path work while preserving delay history.
- **Oversampling and timing** — Fixed the one-sample discrepancy in five pedals’ latency reports. All 400 tested routing cases landed on the predicted sample.
- **Automation** — Bucket Delay changes and MIDI mute events now follow their intended timing across block sizes. All 190 comparisons matched the reference.
- **Gain and recovery** — Added guards against invalid samples and measured factory levels. Fault injection went from 8,940 invalid samples per graph run to zero.
- **FORGE power amp** — Refined the reactive load and stabilized triode feedback under overload. At 48 kHz the maximum sampled magnitude error against the design target fell from 0.101 to 0.004 dB. Hardware comparison remains open.
- **Studio** — Added Settings → About in standalone and VST3. Includes the workspace and asset changes listed below.

**Known limitation** — A NAM reload at 96 kHz with a 32-sample buffer took 452.5 µs against a 333.3 µs deadline in one stress run. Increase the buffer if switching captures causes a dropout.

The [engineering log](docs/DSP_ENGINEERING.md) records references, hypotheses, methods, outcomes and links to the CSV files for phases A–G.

### v0.9.7 — Studio workspace and usability (included in v0.9.8)

- Reorganized Rig, Jam and Tuner navigation, preset controls, stereo meters and the Library. Added a standalone setup guide and centralized audio, MIDI and library settings.
- Added source and folder filters, shared favorites, capture metadata, multi-file import and searchable preset annotations. Preview a rig before loading it.
- Added signal-flow arrows and clickable checks for missing assets, repeated cabinet or power stages and capture compatibility with [FORGE](docs/POWER_AMP_TSM.md). Independent parallel paths are checked separately. Warnings never change routing automatically.
- Updated processor faceplates with clearer scales, factory-default markers and editable readouts. Added keyboard controls, focus indicators and adaptive sizing for Settings and the preset browser.
- Reduced idle repainting and added scaling, keyboard, routing and offline performance checks.

### v0.9.6 — Asset management foundation (phase A, included in v0.9.8)

- Added a [shared asset catalog](docs/ASSET_CATALOG.md) for factory and personal rigs, NAM and AIDA-X captures, cabinet and reverb IRs, and hosted plugin dependencies.
- Recorded creator, source, distribution status and SHA-256 fingerprints for 25 rigs and five separately downloaded captures in the [factory manifest](assets/starter_pack/Factory/Factory.rigassets). Added integrity, duplicate and release archive checks.
- Preserved existing absolute paths and added relative fallback references for moved rig folders and libraries. The preset browser reports missing dependencies before loading.
- The planned asset recovery interface, bundled capture distribution and Windows installer are still pending.

### v0.9.5 — Windows x64 release

- Added [TIMBER](docs/TIMBER.md) for acoustic guitar and a dual-IR routing template.
- Includes all changes since v0.5.0, bringing the factory collection to 25 rigs. Try TWIN on **21 - Rivet Line** and **22 - Glass Horizon**.

### Development milestones included in v0.9.5

- **v0.9.0** — [UNDERTOW](docs/UNDERTOW.md) ducks six delay and reverb returns as you play. Pause between phrases on **20 - Cathedral of Dust** to hear the ambience rise.
- **v0.8.5** — HUSH Live adds four-band noise reduction with zero added latency, pick and sustain protection, an optional gate and Delta monitoring.
- **v0.8.0** — [EMBER](docs/EMBER.md) adds three bands of saturation, compression and parallel mixing for guitar and bass.
- **Earlier changes since v0.5.0** — [SCULPT](docs/SCULPT.md) adds eight dynamic EQ bands and a stereo spectrum display. [TWIN](#twin) creates a humanized double for dual-amp rigs.

### Previous releases

- **v0.5.0** — Added [Big Squeeze](docs/BIG_SQUEEZE.md) three-band stereo compression and [pedal tools](docs/PEDAL_TOOLS.md).
- **v0.4.0** — Added [PATINA](docs/PATINA.md), [FRACTURE](docs/FRACTURE.md) and five factory rigs.
- **v0.3.0** — Added stereo peak meters, NAM Pedal and IR Reverb.
- **v0.2.0** — Added routing templates, rig management and editable Jam charts.
- **v0.1.0** — First Windows x64 release with standalone and VST3 builds.

## License

RigX is distributed under the [GNU Affero General Public License v3.0](LICENSE) without warranty. Third-party components retain their respective licenses. See [third-party notices](ThirdPartyNotices.txt).

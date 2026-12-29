# RigX pedal controls

Select a pedal in the signal chain. The row above the faceplate contains its comparison buttons, factory sounds and output spectrum.

## Edit a value

- Hold **Shift** before you drag for small adjustments. Drag up or right to increase.
- **Double-click** a knob and type the number shown in the readout's units. For example, enter -18 for a threshold in dB, or 2500 for an EQ frequency in Hz. Press Enter or click away to apply. Escape cancels. Values are limited to the control range.
- **Ctrl-click** a knob, switch or selector to restore its default. The interface calibration control returns to the factory level, so reselect your interface profile if needed.
- The Jam sliders and Relay levels also support fine dragging, reset and numeric entry. Relay uses linear gain from 0 to 2, with 1 at unity.

For hosted effects, use the RigX parameter panel to enter a percentage of the plug-in's normalized range (0 to 100). The plug-in's own editor keeps its original shortcuts. Read-only parameters cannot be changed.

## Compare two versions of one effect

1. Dial in a sound on **A**. Select **B** to start from the same sound.
2. Change settings or load a pedal preset on B. Switch between A and B as you play. Other pedals keep their settings.
3. **A > B** or **B > A** replaces the other side with the active settings. This overwrites the other comparison.
4. Save the rig with the version you prefer active. The other version stays in memory only while that processor exists. Reloading a rig or replacing a pedal can discard it.

The main rig A/B compares the entire rig. The pedal buttons compare the parameters shown by RigX. They do not switch files, bypass, input calibration, Transpose quality or live Learn, Tap, Gesture, Capture and phrase transport commands.

## Factory sounds

Open **Pedal presets** to choose a starting sound or **Factory default** on a supported native block. Loading a sound changes only the active side. It starts from the pedal defaults and applies the selected settings as one undo step. The preset name clears after further edits. Asset loaders keep using your selected files. Third-party plug-ins retain their own preset browsers.

## Read the meters

The green spectrum shows the selected effect's processed output on a logarithmic frequency scale. The display takes the stronger channel at each frequency, so wide stereo sounds remain visible. It is a quick visual guide, not a calibrated frequency measurement.

The amber **GR** readout shows gain reduction in dB on Latch, Squeeze, Silence and Ceiling. Big Squeeze uses the toolbar for draggable crossover markers and shows signed gain changes on the three pedal meters. Latch shows the greater channel attenuation. Silence reports noise suppression. Compare with bypass at matched loudness.

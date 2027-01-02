# 0.9.831-C | FOUNDRY calibration and output fidelity

## Reference and scope

The [NAM plugin gain calculation](https://github.com/sdatkinson/NeuralAmpModelerPlugin/blob/main/NeuralAmpModeler/NeuralAmpModeler.cpp)
and [author's calibration guide](https://www.neuralampmodeler.com/post/neuralampmodelerplugin-v0-7-12-is-released)
define the reference signs and -18 dB normalization target. RigX reads
the pinned Core's Has/Get functions for input, output and loudness.
A numeric zero is a valid value. Null and absent fields are unavailable.
This contract concerns the FOUNDRY amp slot. Cabinet processing is separate.

## Gain contract

I is the interface dBu at full scale. S and O are the model's input and
output dBu. L is the model loudness in dB. Multiply by 10^(dB/20) at
each indicated stage, independently of the user Input and Output trims.

| Stage | Setting | Correction in dB | Missing data |
| --- | --- | --- | --- |
| Before inference | Metadata | I - S | 0 |
| Before inference | Manual | I - Send Ref | User supplies reference |
| Before inference | Off | 0 | 0 |
| Before inference | Legacy | clamp(I - 12) + clamp(12 - S), each within +/-24 | S = 12 |
| After inference | Raw | 0 | 0 |
| After inference | Calibrated | O - I | 0 |
| After inference | Normalized | -18 - L | 0 |

New corrections have a +/-48 dB limit per stage. This is a RigX guard
against excessive metadata values. It cannot guarantee headroom.
Normalized is a fixed metadata offset, independent of the played signal.
Raw leaves user trims, tone controls and downstream processors active.
For the preamp into FORGE chain, start with Raw to preserve drive.

Each model instance starts at its requested level and has independent
20 ms linear gain ramps. Incoming and outgoing models use their own
metadata before mixing. The output ramp runs after sample rate conversion.
The implementation adds no lookahead. No level detector, limiter or automatic
DI normalization has been added to the model path.

## Recall and verification

inputReference, Send Ref (-24 to +36 dBu) and outputReference follow
channelMode in the existing binding list. Older rigs restore Legacy,
+12 dBu Send Ref and Raw. Profile ID and numeric Interface are stored
separately. Saved metadata fields document the original file. The loaded
model remains authoritative in Metadata mode. Manual freezes a known
send reference independently of file metadata.

RigXCalibration uses a half-gain Linear NAM with S=18, O=21 and L=-24.
At I=15 the net correction is -3 dB Raw and +3 dB Calibrated. Changing
I to 12 retains +3 dB for that linear fixture. A nonlinear amp can change
tone with input drive. The test exercises dual channels, null input,
missing output and loudness, manual override, JSON round-trip and legacy
fallback at 44.1, 48 and 96 kHz. A 48 kHz step must traverse 960 samples
monotonically within the specified sample delta and endpoint tolerances.
RigXFoundryChannels also loads a pre-selector preset.

These tests verify the digital gain math. They do not measure an interface's
physical clipping voltage or establish the accuracy of a capture creator's
metadata.

## Conversion follow-up

A 48 kHz one-tap Linear fixture at 44.1 kHz produced 0.0963192
instead of the native-rate 0.0884932. The ratio matches 48000/44100.
Core v0.6.2 NAM/linear.cpp resamples its response during Linear::Reset.
The gain test therefore tags fixtures at each respective host rate.
Phase D should separately compare cross-rate Linear responses against
direct Core and distinguish that path from the RigX rate bridge used
by fixed-rate networks. No compensating gain was added in this phase.

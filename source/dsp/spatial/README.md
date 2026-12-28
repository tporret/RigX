# RigX spatial DSP

Copy Spatial.h, Performance.h and the six .cpp files into a C++20 project. Each effect can also be linked separately. The classes use planar stereo float buffers and have no JUCE dependencies.

```cpp
#include "Spatial.h"

spatial::MicroPitchDelay delay;
spatial::MicroPitchDelay::Params settings;

void initialise() {
    delay.prepare(48000, 256);
    settings.pitchA = -8;
    settings.pitchB = 8;
}
void render(std::span<float> left, std::span<float> right) {
    delay.process(left, right, settings);
}
```

Call prepare off the audio thread before the first block and whenever the sample rate changes. The rings are sized by sample rate. At 48 kHz Crystals needs roughly 1.85 MiB per instance for its two five-second histories. Budget twice that at 96 kHz. The other effects need less memory.

Pass equally sized, non-overlapping spans. The optional fourth argument bypasses processing and holds history. Call reset to discard history. Ceiling has 128 samples of latency. The other five dry paths have zero latency. The wet path includes intentional delay, grain capture or diffusion. Pass finite values in physical units. Mix, feedback, spread, width, cross-feed, diffusion and depth use percentages. Times use milliseconds except reverb decay in seconds. Filters and modulation rate use Hz.

- AmbientFdnVerb freezes the current network with fixed integer taps. Engage freeze after sound has entered the network.
- MicroPitchDelay uses cents in its default range. Set wide to 1 for semitones. The RigX switch maps the same normalized position to the wider range.
- CrystalsReverseDelay uses semitones. Each reader adopts pitch changes at its next Hann minimum.

- Ceiling uses a stereo-linked four-phase detector. Input and ceiling use dB and release uses milliseconds. Call reductionDb() on the processing thread after a block. A host that bypasses this processor must maintain its 128-sample dry delay.
- Flux mode indices select low-pass, high-pass, band-pass or notch. Drive type selects Tanh, Tape or Tube. Envelope, LFO depth and expression are in octaves.
- Nebula direction selects forward, reverse or random. Window selects Hann, Tukey or percussive. Position and spray are in milliseconds. Stereo capture requires about 2.2 MiB at 48 kHz. Freeze holds the writer while readers continue.

These six processors contribute 55 automation parameters per slot. IDs such as `slot1.microPitchDelay.pitch_a` stay at their physical position when two blocks are exchanged. The settings move with each block. Rig files store normalized controls and a Base64 copy of their UTF-8 JSON, with the encoded patch taking precedence on recall. Audio histories are transient.

Run the independent test from the RigX root with a C++20 compiler.

```sh
c++ -std=c++20 -O2 -Isource/dsp/spatial tests/SpatialTests.cpp source/dsp/spatial/*.cpp -o spatial-tests
./spatial-tests
./spatial-tests --performance
```

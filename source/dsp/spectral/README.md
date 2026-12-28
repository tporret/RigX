# RigX shared stereo FFT / STFT engine

Phase 11A provides the portable C++20 target `RigXSpectral`. Compile StereoSTFT.cpp and include StereoSTFT.h, or link this target. Neither the engine nor its standalone tests depend on JUCE. The GraphEngine test adapter lives only in the test executable.

## Use

```cpp
#include "StereoSTFT.h"

using namespace rigx::spectral;
StereoSTFT engine(1024, 4, Window::Hann);

void prepareStream(double sampleRate, int blockSize) {
    engine.prepare(sampleRate, blockSize);
}

void render(std::span<float> left, std::span<float> right, bool bypass) noexcept {
    engine.process(left, right, [](Frame& frame) noexcept {
        // Both channels refer to the same analysis instant.
        for (auto bins : {frame.left, frame.right}) {
            for (auto& z : bins) {
                double magnitude = std::abs(z);
                double phase = std::arg(z);
                // Modify magnitude or phase here. This example preserves both.
                z = std::polar(magnitude, phase);
            }
        }
    }, bypass);
}
```

For transparent processing call `engine.process(left, right)`. Use equal-length, non-overlapping, writable planar float spans. Empty, mismatched or unprepared calls leave the buffers unchanged. The sample ring accepts arbitrary block boundaries, including blocks longer than the declared maximum. The maximum is validated but requires no block-sized scratch space.

- Constructor defaults are 1024, 4, Hann. Choose a power-of-two size from the table and overlap 2, 4 or 8. Window options are Hann and BlackmanHarris. Invalid configurations throw std::invalid_argument. Prepare with a positive finite rate and positive maximum block size off the audio thread.
- The frame size and overlap are immutable. To change them, prepare another instance off-thread and rebuild the graph's latency compensation. Use one processor per stream and serialize access.
- The callback runs once per hop, possibly multiple times per call. It must be noexcept, bounded, allocation-free and lock-free. The processor borrows the functor and its spans expire on return. State owned by the caller must be reset separately.
- Each span contains N/2 + 1 unscaled complex double bins. Bin k is at `frame.frequency(k)` Hz, with phase in radians. The forward transform uses a negative exponent and the inverse divides by N. Write finite values. The engine discards imaginary DC/Nyquist components and reconstructs the negative frequencies by conjugate symmetry.
- A periodic analysis window A is paired with synthesis window S[i] = A[i] / sum(A[j]^2), summing indices j with the same residue modulo hop. The shifted products A × S sum to one even at 2× overlap. The FFT is iterative radix-2 with precomputed bit reversal and twiddles.

## Timing and memory

H = N / overlap. The first frame runs after H samples with zero padding on the left. A frame ending at sample t writes its first output at t + 1. An unchanged input sample at i therefore appears at i + N. Forward `getLatencySamples()` to the slot's latencySamples() before installation. It always returns N, including during internal bypass. Bin edits can redistribute energy inside a frame. Any additional buffering by the caller needs its own latency accounting.

| N / delay in samples | H at 2× / 4× / 8× | 44.1 kHz | 48 kHz | 96 kHz | Stereo heap |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 512 | 256 / 128 / 64 | 11.61 ms | 10.67 ms | 5.33 ms | 41 KiB |
| 1024 | 512 / 256 / 128 | 23.22 ms | 21.33 ms | 10.67 ms | 82 KiB |
| 2048 | 1024 / 512 / 256 | 46.44 ms | 42.67 ms | 21.33 ms | 164 KiB |
| 4096 | 2048 / 1024 / 512 | 92.88 ms | 85.33 ms | 42.67 ms | 328 KiB |

Each instance owns 82N bytes of array payload on Windows x64. The two input rings use 8N bytes, output accumulators 16N, in-place complex work arrays 32N, twiddles 8N, reversed indices 2N and windows 16N. This excludes allocator overhead, the object itself, stack and callback state. Preparation allocates all arrays. Processing runs two forward and two inverse FFTs per hop. Higher overlap increases CPU work without changing storage or delay.

## Reset, bypass and end of stream

- `reset()` hard-clears rings, bins and timing without allocating. Use it for transport discontinuities. Feed N zeros to emit the last delayed passthrough samples before resetting. An editor that creates a tail can require more.
- Pass true for bypass to fade to N-sample delayed dry over 3 ms (capped at N). Callbacks may continue through the fade. Fully bypassed operation stops FFTs and flushes pending overlap. Only the dry delay advances. On wake the engine excludes old input from analysis, primes for N samples on delayed dry, then fades back in. Reversing a fade before reaching dry keeps the active stream.
- If a host skips process calls entirely, reset the processor before resuming to discard old history. Avoid adding a second dry delay in series with internal bypass.

## Transpose (Phase 11B)

Include Transpose.h and link RigXSpectral. Choose Transpose::Quality::Live (1024) or Detail (2048) at construction. Both use Hann and 4× overlap. Recreate the instance off the audio thread to change latency.

```cpp
rigx::spectral::Transpose unit(rigx::spectral::Transpose::Quality::Live);
unit.prepare(48000, 256);
rigx::spectral::Transpose::Params controls;
controls.semitones = -2;
controls.cents = 0;
controls.formants = 0;
controls.mix = 100;
unit.process(left, right, controls);
```

The dry ring and spectral path both delay by getLatencySamples(). Pitch, formant strength and mix use 25 ms ramps, with pitch and formant updates at hop boundaries. Stereo phase advance estimates the instantaneous frequency of each spectral peak. Neighbour bins inherit its phase correction and shift together. Bins above Nyquist are discarded. Formant mode scales peak regions using a bounded ratio of local RMS envelopes. Nearby partials can share a peak, especially with low chords on Live.

Use `ctest --test-dir build-release -C Release -R RigXTranspose --output-on-failure` for the standalone pitch and RigX integration checks.

## Ethereal (Phase 11C)

Include Ethereal.h and link RigXSpectral. Call prepare(rate, maximumBlock), then process(left, right, params) with equal planar stereo spans. The processor uses a 2048-sample Hann frame, 512-sample hop and 2048-sample dry delay. Its latency is 46.44 ms at 44.1 kHz, 42.67 ms at 48 kHz and 21.33 ms at 96 kHz.

Params contains freeze (0/1), smear (0–100%), shift (−12 to +12 semitones), lowCut (20–2000 Hz), highCut (2000–20000 Hz), mix (0–100%) and output (−60 to +12 dB). Mix and gain smooth per sample. Spectrum controls smooth per hop. Freeze uses an 80 ms raised-cosine crossfade while the live spectrum continues tracking input. The held spectrum rotates with slowly varying phase per local peak, shared by the two channels. No audio data is serialized.

Call holding() from the processing thread to read actual capture state. The RigX wrapper mirrors it to an atomic for the faceplate. reset() clears both spectral histories and the dry delay. The graph handles delayed bypass. Run the DSP and graph checks with `ctest --test-dir build-release -C Release -R RigXEthereal --output-on-failure`.

## Silence (Phase 11D)

Include Silence.h and link RigXSpectral. Prepare with the stream rate and maximum block size. Pass equal planar float spans and Silence::Params to process(). A 1024-point Hann analysis with 4× overlap adds 1024 samples. This is 23.22 ms at 44.1 kHz, 21.33 ms at 48 kHz or 10.67 ms at 96 kHz. The dry component shares the same analysis and synthesis path.

- Params contains learn (0/1), reduction (0–36 dB), sensitivity (−12 to +12 dB), smoothing (0–100%), mix (0–100%) and mode (0 adaptive, 1 learned).
- Adaptive tracking waits for 80 ms of quiet input below approximately −34 dBFS RMS. Digital silence and incomplete startup frames are ignored. Hold learn high during a noise-only passage, then set it low to commit the average power spectrum. Select learned mode to use it. A missing profile falls back to adaptive tracking.
- The detector shares gain across stereo channels. Each bin uses an averaged power estimate, a fast onset path, a bounded Wiener-style subtraction gain and smoothing across time and adjacent frequencies. Noise floor is estimated from window-normalized stereo power. Suppression is the smoothed input-to-output spectral power ratio.
- Read status(), hasProfile(), noiseFloorDb() and suppressionDb() on the processing thread. The RigX wrapper publishes meter values through atomics. reset() clears overlap and detector history while retaining calibration. A different sample rate clears both profiles.

Run `ctest --test-dir build-release -C Release -R RigXSilence -V` for synthetic hiss, 50/60 Hz hum with harmonics, tone residuals, tracking, allocation checks and graph integration.

## Verification

Build RigXSpectralTests for the standalone unity, latency and real-time tests. Build RigXTests for the parallel and nested graph check. Run `ctest --test-dir build-release -C Release -R RigXSpectral --output-on-failure`. The standalone tests cover 72 configurations with irregular block lengths, sample impulses, signed stereo signals, magnitude/phase editing, bypass, reset and a C++ allocation counter.

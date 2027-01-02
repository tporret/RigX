# Measurement and acceptance standard

Use [HALO's baseline procedure](halo/VALIDATION.md) as an example. Every bench must identify its source commit, build, input scale, output taps, sample rates, buffer sizes, warm-up, analysis window, parameter values and channel convention. Write to the build tree. Review changes before adding a new immutable baseline.

## Proposed accuracy targets

These are initial comparison limits for future reference work. Freeze the passband, input level, operating point, reference uncertainty and exclusions per experiment before fitting. Report inconclusive results when reference uncertainty prevents a decision. Never silently relax a limit after a failure.

| Quantity | Initial limit | Measurement |
|---|---:|---|
| Static gain | 0.5 dB | Maximum absolute differential gain over 40 Hz to 16 kHz at matched fixed controls |
| Static phase | 5 degrees | Shortest circular difference after declared delay compensation |
| Notch position | 3% | Track each minimum by frequency and time, flag missing or additional minima |
| LFO rate | 0.1% | Count same-direction crossings over at least ten settled periods |
| Modulation depth | 0.02 absolute | Compare (max-min)/(max+min) on a positive gain envelope |
| Optical rise and fall | 10% | Compare 10 to 90% and 90 to 10% step times independently |
| Resolved harmonics | 3 dB | Compare dBc bins above the documented noise floor by at least 10 dB |
| Sample-rate gain drift | 0.25 dB | Common frequencies relative to 192 kHz, same physical settings |
| Unexpected DC | below -90 dBFS | Absolute mean over complete cycles, full scale 1 |
| Bypass residual | below -120 dBFS | Latency-aligned peak error after transitions |

Exclude bins where either transfer magnitude falls below -60 dB from static phase and pointwise gain scoring. Report excluded bins and assess notch position and depth separately. Use coherent tones for stationary spectra. For moving filters report sidebands, envelope and trajectory separately from carrier gain. Check aliasing with a high-rate independent reference and account for decimator delay.

## Coverage and decision record

Cover 44.1, 48, 88.2, 96 and 192 kHz, 16 through 2048 sample buffers including an odd size, input silence, transients, clean and hot DI, tones, sweeps, multitones and automation. Exercise mono, stereo, bypass, serial, parallel and nested paths. Record peak and average processing time on a named machine, allocation checks, reported versus measured latency, state recall and compatibility. Record skipped cases. These are release gates, not claims about Phase A coverage.

## Reusable comparison

Use tools/dsp/compare_response.py with two CSV paths from the repository root. The key is sample rate, block size, voice, depth and input frequency. Keep stimulus and other settings identical. It reports maximum absolute differences and the corresponding case per metric. Wrapped phase ignores carriers below -60 dB. Missing rows, duplicate keys, different schemas and nonfinite values fail. Use --exact only for deterministic numeric reproduction on the same build. The default comparison describes changes without deciding whether a redesign improved accuracy.

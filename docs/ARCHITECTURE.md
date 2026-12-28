Architecture Blueprint & Core Decisions
Before the agent writes code, lock down these four constraints to avoid architectural drift:

Framework: C++20 + CMake + JUCE 8. The scaffold builds VST3 and Standalone;
CLAP/LV2 hosting requires separate adapters and is not included yet.

Hosting Strategy (Hybrid Shell):

Built-in Native Modules (Zero-overhead, guaranteed UI): Input Noise Gate, Dual-Path Splitter (Parallel A/B + Crossover option), Stereo Mixer (Phase/Pan/Level), Global Pre/Post EQ, and Dual-IR Cabinet Loader.

Hosted Engines (Curated Starter Pack):

Amps & Dynamic Pedals: Neural Amp Modeler (NAM) A2 (using NeuralAmpModelerCore directly in a native node or hosted via LV2/CLAP for zero-latency wrapper control).

Static Drives / Fuzz / Preamps: AIDA-X (aidadsp-lv2 / RTNeural backend) and NAM captures.

FX Library: Dragonfly Reverb, LSP Plugins, ZamAudio, plus optional reuse of your MagicFoot DSP modules (e.g., 8-tap stereo delay, Symphonic chorus) as native blocks.

Unified UI Strategy ("No Floating Windows"): Supported third-party plugins are
headless by default inside the shell. The shell reads plugin parameter metadata
and maps it to custom faceplates driven by declarative JSON manifests.

Preset / Rig Format: Single JSON file (.openrig or .json) storing graph topology, slot assignments, normalized parameter values, bypassed states, and relative paths to .nam, .aidax, and .wav IR files.
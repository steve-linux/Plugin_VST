# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

Channel strip audio plugin (VST3 / CLAP / Standalone, plus AU on macOS) in C++17 and JUCE 8, ported from a Reaper JSFX strip. Stage 1 (a faithful port) is done; the README lists the next stages. End-user install notes in `packaging/` are in Italian; code, comments and README are in English.

## Commands

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release   # first run downloads JUCE and clap-juce-extensions
cmake --build build --parallel                       # all formats
cmake --build build --target ChannelStrip_VST3       # one format (also _CLAP, _Standalone, _AU)
```

- `-DJUCE_DIR=/path/to/JUCE` uses a local JUCE checkout; `-DCS_BUILD_CLAP=OFF` skips CLAP.
- Output goes to `build/ChannelStrip_artefacts/Release/`. Plugins are not installed automatically (`COPY_PLUGIN_AFTER_BUILD FALSE`).
- Linux packages: the apt list is in `.github/workflows/build.yml`, the Fedora list in the README.
- There are no tests and no linter. CI only checks that the plugin builds on Windows, macOS and Linux, for pull requests and pushes to `main`. Pushing a `v*` tag also publishes a GitHub Release.
- New `.cpp` files must be added to `target_sources` in `CMakeLists.txt`. The DSP modules are header-only.

## Architecture

**Signal flow** is hard-coded in `ChannelStripProcessor::processBlock`: Input/HPF → Preamp → Gate → EQ (if pre-comp) → Compressor → EQ (if post-comp) → LUFS auto-gain → Limiter → Output gain.

**Parameters** live in one `AudioProcessorValueTreeState` (`apvts`). Adding or changing one touches several places:
1. ID in `ParamIDs`, and choice labels in `Choices` (`Source/Parameters.h`)
2. Range, default and text format in `createParameterLayout()` (`Source/Parameters.cpp`)
3. `ChannelStripProcessor::updateParameters()`, which runs every block and pushes values into the DSP modules
4. A control in the matching panel (`Source/GUI/ModulePanels.*`). Panels lay out knobs by creation index (`knobs[0]`, `knobs[1]`, ...), so order matters.
5. `Source/Presets.h`, if factory presets should set it

IDs, ranges and choice order are part of saved DAW sessions and automation. Choice indices are also used directly in the DSP `Model` enums and in the presets.

**Presets** hold real (denormalised) values, with choices and bools as indices. Loading one resets every unlisted parameter to its default, except oversampling.

**DSP modules** (`Source/DSP/`) follow the same shape: `prepare()`, `setParams()`, then `process(buffer)` in place, for mono or stereo. They run on the audio thread, so `process` and `setParams` must not allocate or lock.

**DSP to GUI** communication is lock-free. Modules expose `std::atomic` meters (`meterGr`, loudness values), and `AnalyzerFifo` carries mono output samples to the analyzer. The editor polls them from a 30 Hz timer through `updateMeters()`. When a module is bypassed, `processBlock` zeroes its `meterGr`.

**Shared curves:** the GUI draws using the DSP's own static functions, such as `Preamp::shape`, `Gate::transfer`, `Compressor::gainComputer` and `Equalizer::makeCoeffs`. Change the maths there instead of duplicating it in the GUI. `Analyzer.cpp` does rebuild `Equalizer::Settings` from the parameters itself, so a new EQ parameter must be added there as well as in `updateParameters()`.

**Latency** is reported as oversampling filter + limiter look-ahead, whether or not those modules are on. Bypassed modules are skipped and do not delay the audio, so the reported value is wrong while the preamp (with oversampling) or the limiter is off.

**Layout:** `ChannelStripContent` is drawn at a fixed 1200 x 780 and scaled by the editor with an `AffineTransform`. Write coordinates in that base size. Colours and fonts come from `Source/GUI/Theme.h`.

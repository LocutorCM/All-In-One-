# All In One — EC Audio

**All In One** is a JUCE 8 audio channel-strip plug-in by **EC Audio**, built as VST3 and Audio Unit (AU) on macOS.

## Modules
- 8-band equalizer: high-pass, six parametric peak bands and low-pass
- Broadband de-esser with threshold and amount
- Compressor with threshold, ratio, attack, release and makeup gain
- Harmonic saturation with drive and parallel wet/dry mix
- Selectable 16 kHz / 20 kHz high-shelf air band
- Live EQ response display and compressor gain-reduction meter
- Host-automatable parameters and saved plug-in state

## Build locally

Requirements: CMake 3.22+, a C++17 compiler, and the platform toolchain required by JUCE.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

On macOS, the default formats are VST3 and AU. On Windows, the default format is VST3.

## GitHub Actions

Every push to `main` or `master` builds:
- Windows: VST3
- macOS 15 Intel: VST3 and AU

Download the compiled plug-ins from the **Build VST3 & AU** workflow run's Artifacts section.

## Install locations

- macOS VST3: `/Library/Audio/Plug-Ins/VST3/All In One.vst3`
- macOS AU: `/Library/Audio/Plug-Ins/Components/All In One.component`
- Windows VST3: install the generated `.vst3` bundle in the host's VST3 plug-in directory.

The plug-in is currently unsigned; macOS may require the user to approve or remove quarantine from locally built binaries.

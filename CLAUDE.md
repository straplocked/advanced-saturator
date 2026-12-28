# CLAUDE.md — Advanced Saturator

Multiband saturation plugin, JUCE 8.0.18, C++20, GPL-3.0-or-later. One of the Advanced plugins, which share the module `libs/pfs-core`.

## Commands

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DADVANCED_SATURATOR_BUILD_TESTS=ON
cmake --build build
build/tests/AdvancedSaturatorTests          # or pass part of a test name
build/tests/AdvancedSaturatorStyleReport    # harmonics and loudness of every style
tools/capture_screenshots.sh                # docs/images, Linux only
```

## Rules that are easy to break

- Controls and modulation move once per tick of 32 samples, on a grid of their own. Nothing may depend on the host's block size.
- Mix, Delta and switched-off bands work as `dry + change`. A band that is off must stay bit-exact.
- Styles must not turn the wave upside down, or Mix cancels (there is a test).
- Changing the sound of a style also changes its loudness: Auto Gain measures it at the first start (`StyleLoudness`), nothing to update by hand.
- `CurveView` runs the real `StyleKernel`. Put new behaviour of a style there, not into `BandProcessor`, so that the picture stays true.
- Changes of structure (quality, band count, slopes, linear phase) go through the short fade in `SaturatorEngine::applyStructure`.
- Audio thread: no locks, no allocation, no I/O. Parameters are read through `SettingsReader`.
- Parameter IDs, the order of choices, styles and modulation targets are part of saved sessions: append, never rename or reorder.
- Shared code (fonts, presets, help overlay, MIDI learn, track link, window scaling) is changed in pfs-core, and all Advanced plugins must keep building.
- `-ffast-math` is on: checks for NaN need the helpers in pfs-core.

## Where things are

| Task | Files |
|---|---|
| Styles | `source/dsp/SaturationStyles.cpp` (numbers), `StyleKernel` (what they do) |
| Sound | `source/dsp/`: `SaturatorEngine` > `BandProcessor` > `StyleKernel`, `Modulation`, `FastOversampler` (see `docs/dsp.md`) |
| Parameters | `source/parameters/ParameterIDs.h` (ranges and names, too), `ParameterLayout.cpp`, `Settings` |
| Presets | `source/presets/FactoryPresets.cpp`; what a preset leaves alone: `PresetManager::isGlobal` |
| Window | `source/PluginEditor.cpp`, `source/ui/components/` |
| Help texts | `source/ui/help/HelpTextDatabase.h` |
| Tests | `tests/SaturatorTests.cpp` (sound), `EditorTests.cpp` (mouse), `ConformanceTests.cpp` (shared kit; add new modes to its setups) |

A new parameter also needs a help text, a line in `docs/parameters.md` and, if presets must leave it alone, `isGlobal`.

## Style

4 spaces, braces on their own line, PascalCase files named after the class, constants with a `k` prefix, GPL header in every source file.

## CI

GitHub Actions builds macOS, Windows and Linux on pushes and pull requests to `main`. It does not run the tests; run them locally.

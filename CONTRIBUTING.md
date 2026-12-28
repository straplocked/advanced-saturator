# Contributing to Advanced Saturator

Thank you for your interest in contributing! This guide will help you get started.

## Code of Conduct

This project follows the [Contributor Covenant Code of Conduct](CODE_OF_CONDUCT.md). By participating, you are expected to uphold this code.

## Getting Started

### Prerequisites

- CMake 3.25+
- C++20 compiler (Clang 14+, GCC 12+, MSVC 2022+)
- Git

### Building from Source

```bash
git clone --recurse-submodules https://github.com/straplocked/advanced-saturator.git
cd advanced-saturator
cmake -B build
cmake --build build
```

On Linux, install dependencies first:

```bash
sudo apt-get install libasound2-dev libfreetype6-dev libfontconfig1-dev libx11-dev libxrandr-dev libxcursor-dev libxinerama-dev libgl1-mesa-dev libxcomposite-dev
```

### Running the Plugin

After building, the Standalone app is in `build/AdvancedSaturator_artefacts/`. The plugins next to it have to be copied to your plugin folders by hand.

## Code Style

- **Indentation**: 4 spaces (no tabs)
- **Braces**: Allman-ish style (opening brace on new line for functions/classes)
- **Spacing**: `if (condition)`, `foo (bar, baz)`
- **File naming**: PascalCase matching class names (`BandProcessor.h`, `BandProcessor.cpp`)
- **Includes**: JUCE headers via module includes, project headers via relative paths

### Audio Thread Safety

Never allocate memory, lock mutexes, or perform I/O on the audio thread. Parameters are read once per block by `SettingsReader`.

## How to Add Things

### Adding a Parameter

1. Add its ID, name and range to `source/parameters/ParameterIDs.h`. Continuous band controls go into the table `kBand`; that alone makes them modulation targets, so append and never reorder
2. Add it to the end of `source/parameters/ParameterLayout.cpp` and to `Settings`
3. Add a help text in `source/ui/help/HelpTextDatabase.h` and a line in `docs/parameters.md`

### Adding a Style

1. Add an ID to the end of `StyleID` in `source/dsp/SaturationStyles.h`, so that sessions keep their styles
2. Describe it in `source/dsp/SaturationStyles.cpp`
3. Run `build/tests/AdvancedSaturatorStyleReport` to see its harmonics, and the tests

### Adding a Factory Preset

Add it to `source/presets/FactoryPresets.cpp` with a category and a hint (see `docs/presets.md`).

## Pull Request Process

1. **Fork** the repository and create a feature branch from `main`
2. **Make your changes** following the code style above
3. **Test** your changes:
   - Build successfully on your platform
   - Test in at least one DAW (or standalone)
   - Verify no audio glitches or crashes
4. **Commit** with clear, descriptive messages
5. **Open a PR** against `main` with a description of what changed and why

### What Makes a Good PR

- Focused on a single change or feature
- Includes a clear description of the problem and solution
- Follows existing code style and patterns
- Does not introduce new compiler warnings
- Has been tested with real audio

## Reporting Issues

Use [GitHub Issues](https://github.com/straplocked/advanced-saturator/issues) to report bugs or request features. Please include:

- **Bug reports**: OS, DAW, plugin format, sample rate, buffer size, steps to reproduce
- **Feature requests**: Use case description and proposed solution

## Questions?

Open a [Discussion](https://github.com/straplocked/advanced-saturator/discussions) for questions about the codebase, architecture, or development.

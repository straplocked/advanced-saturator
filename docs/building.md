# Building and testing

| Requirement | Version |
|---|---|
| CMake | 3.25+ |
| Compiler | C++20: Clang 14+, GCC 12+, Visual Studio 2022 |
| JUCE | 8.0.18, a submodule |

```bash
git clone --recurse-submodules https://github.com/straplocked/advanced-saturator.git
cd advanced-saturator
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Linux needs a few packages first:

```bash
sudo apt-get install libasound2-dev libfreetype6-dev libfontconfig1-dev libx11-dev libxrandr-dev libxcursor-dev libxinerama-dev libgl1-mesa-dev libxcomposite-dev
```

The plugins land in `build/AdvancedSaturator_artefacts/`. On macOS they are universal. Copy them to `~/Library/Audio/Plug-Ins/`.

| Format | When |
|---|---|
| VST3, Standalone | always |
| AU | macOS |
| CLAP | with the submodule `libs/clap-juce-extensions` |
| AAX | with `-DAAX_SDK_PATH=/path/to/aax-sdk` |

## Tests

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DADVANCED_SATURATOR_BUILD_TESTS=ON
cmake --build build --target AdvancedSaturatorTests
build/tests/AdvancedSaturatorTests              # all; or pass part of a name
```

Use a Release build: the speed test is not meant for Debug.

## Images for the documentation

`tools/capture_screenshots.sh` runs the real window on a virtual display (Linux) and writes `docs/images/`. It needs the target `AdvancedSaturatorDocShotHost`, Xvfb, xdotool, ImageMagick and ffmpeg.

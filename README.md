# Advanced Saturator

[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0--or--later-blue.svg)](LICENSE)

Warmth, grit and outright destruction. One big Drive knob when that is all you want, up to six bands with 28 styles, feedback and modulation when it is not. An open-source plugin (VST3, AU, CLAP, standalone) built with [JUCE 8](https://juce.com/).

![Advanced Saturator](docs/images/plugin-screenshot.png)

Split the sound, drive each part on its own, and let an LFO or the sound itself move any knob:

![Splitting bands and connecting modulation](docs/images/bands-and-modulation.gif)

## Quick start

1. Pick a **style**: the row of buttons jumps to desks, tubes, tape, iron, amps, clippers and effects.
2. Turn up **Drive**. Auto Gain keeps the loudness about the same, so you hear the character and not the volume.
3. Not enough? Press **SLAM** for 20 dB more.
4. Too much? Turn down **Mix**, or use **Low Cut** in front of the drive and **High Cut** behind it.
5. Only part of the sound needs it? Click the strip above the spectrum to split it there.

## Features

- **28 styles**: consoles and preamps, tubes, tape with magnetic memory, transformers whose lows saturate first, five guitar amps, clippers, and effects such as Fold, Crush, Smear and an octave Drop
- **Every band is a complete box**: Drive, Slam, Low Cut with a bump, Tone, High Cut with a steep setting, Bias, Dynamics, tuned Feedback, a 4-band EQ, Mix, Level and balances
- **One to six bands** with slopes from 6 to 48 dB per octave, minimum or linear phase, solo and mute
- **Modulation**: four LFOs (up to 200 Hz, with a step sequencer), two envelope followers, two envelopes, an XY pad and MIDI. Drag a source onto a knob, a band or a crossover
- **Auto Gain** worked out from the settings and not from the sound, so it never pumps
- **You see what a style does**: its curve and its harmonics, measured live from the real sound engine
- **Oversampling** up to 16x in linear phase, **Mid/Side** or left/right, **Delta** to hear only what is added
- **71 presets** for vocals, talk and comedy, drums, guitars, bass, synths, jams, buses, mastering and creative use, and your own with [import and export](docs/presets.md)
- Undo/redo, A/B, MIDI learn, resizable window with bigger text up to 200 %, a help text for every control
- **Track link**: shares its track's spectrum, so the Clashes panel of Advanced EQ and Advanced MB can include it
- **[All plugins in one window](https://github.com/straplocked/pfs-core/blob/main/docs/all-plugins.md):** see and change the Advanced plugins of every track from here

![Six bands](docs/images/six-bands.png)

## Building

Needs CMake 3.25+ and a C++20 compiler. Details: [docs/building.md](docs/building.md).

```bash
git clone --recurse-submodules https://github.com/straplocked/advanced-saturator.git
cd advanced-saturator
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## Documentation

- [Parameters](docs/parameters.md)
- [Presets](docs/presets.md)
- [How the sound engine works](docs/dsp.md)
- [Building and testing](docs/building.md)
- [Contributing](CONTRIBUTING.md)

## License

[GNU General Public License v3.0 or later](LICENSE).

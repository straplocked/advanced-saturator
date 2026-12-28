# Parameters

All continuous controls below can be modulated and automated. IDs are what hosts and preset files use; `N` is a band (1 to 6).

## Band

| Control | ID | Range | What it does |
|---|---|---|---|
| Style | `bN_style` | 28 styles | What the sound is driven through |
| Drive | `bN_drive` | 0 to 100 % | -12 to +36 dB into the style |
| Slam | `bN_slam` | on/off | 20 dB more |
| Drive Balance | `bN_drivepan` | L to R | Takes up to 24 dB of drive from the other side. In Mid/Side: middle to sides |
| Bias | `bN_bias` | -100 to 100 | Moves the resting point: more even harmonics, sputter at the ends |
| Low Cut | `bN_lowcut` | 20 Hz (off) to 2 kHz | 12 dB/oct, in front of the drive |
| Bump | `bN_bump` | on/off | Lifts the lows right above the Low Cut |
| Tone | `bN_tone` | dark to bright | Tilts by up to 6 dB each way, in front of the drive |
| High Cut | `bN_highcut` | 500 Hz to 20 kHz (off) | 6 dB/oct, behind the drive |
| Steep | `bN_steep` | on/off | High Cut with 30 dB/oct |
| Dynamics | `bN_dynamics` | gate to comp | Right: evens out the level before the drive. Left: turns down the quiet |
| Feedback | `bN_feedback` | 0 to 100 % | Output back into the input |
| Pitch | `bN_fbfreq` | 30 Hz to 5 kHz | Where the feedback rings |
| Bass, Mid, Treble, Presence | `bN_bass` ... | +-12 dB | 130 Hz shelf, 650 Hz bell, 2.6 kHz bell, 6.5 kHz shelf, behind the drive |
| Mix | `bN_mix` | 0 to 100 % | With the untouched band |
| Level, Pan | `bN_level`, `bN_pan` | -36 to +24 dB, L to R | Of this band |
| On, Solo, Mute | `bN_on`, `bN_solo`, `bN_mute` | | |

## Crossovers

`xN_freq` (30 Hz to 16 kHz) and `xN_slope` (6, 12, 24, 48 dB/oct), `N` from 1 to 5. `bands` is how many bands are in use. The window adds and removes bands for you and takes settings and connections along.

## Whole plugin

| Control | ID | Notes |
|---|---|---|
| Input, Output | `input_gain`, `output_gain` | +-36 dB |
| Mix | `mix` | With the untouched sound, in time with it |
| Auto Gain | `auto_gain` | From the settings, assuming a track around -18 dB RMS |
| Quality | `quality` | Oversampling: off, 2x, 4x, 8x, 16x. Adds a small latency |
| Linear Phase | `linear_phase` | Crossovers without phase shift, for more latency |
| Channels | `channel_mode` | Left/Right or Mid/Side |
| Delta, Bypass | `delta`, `bypass` | |

Presets leave Quality, Delta, Bypass, Solo and Mute alone.

## Modulation

| Source | IDs | Controls |
|---|---|---|
| LFO 1 to 4 | `lfoN_` | `shape` (8), `sync`, `rate` (0.01 to 200 Hz), `div`, `phase`, `smooth`, `retrig`, `step1` to `step8` |
| Follower 1, 2 | `efN_` | `input` (whole input, a band, sidechain), `transient`, `gain`, `attack`, `release` |
| Envelope 1, 2 | `egN_` | `trigger` (MIDI, input, a band, sidechain), `threshold`, `attack`, `decay`, `sustain`, `release` |
| Pad | `pad_x`, `pad_y` | |
| MIDI | | Velocity, mod wheel, pitch bend, aftertouch, key |

16 connections: `modN_source`, `modN_target`, `modN_amount` (-100 to 100 % of the control's range).

The AU is registered as a plain effect, so some hosts may not send it MIDI. Use the VST3 for the MIDI sources.

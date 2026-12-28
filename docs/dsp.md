# How the sound engine works

```
input gain > split into bands > [ each band ] > sum > Mix, Delta > output gain
                                     |
  Dynamics > Low Cut > Tone > (Smear, Drop) > 2x..16x [ Drive > style, with feedback ] > High Cut > EQ > Mix > Level
```

## Time

Everything that moves does so on a grid of 32 samples that belongs to the plugin and not to the host. Gains are ramped in between. The result is the same at every buffer size.

## Styles

`SaturationStyles.cpp` describes each style in numbers, `StyleKernel` runs them. Not every style uses every part:

1. **Voicing**: shelves and a bell in front of the bend. Tape and some others undo it behind, so that highs saturate sooner without getting louder.
2. **Core**: a transformer stores mostly bass, and runs out of room there first. Mids pass over it nearly clean.
3. **Magnetic memory**: a Bouc-Wen model. The output depends on where the wave comes from, which shows as a loop in the curve.
4. **The bend**: one of eight curves, from a table. Loud passages push the resting point aside (`biasShift`) and pull down the supply (`sag`), so the harmonics change with playing and not only with level.
5. **A second stage**, coupled through a high-pass, for overdriven tubes and amps. It works on the inverted wave, like the real thing; the output is turned back.
6. **Rounding** of the highs, more of it the harder it is driven.

These are designs of our own, made to behave like a kind of device. None is a model of a particular product.

Fold, Rectify and Crush replace the bend. Smear (a chain of all-passes) and Drop (an octave down, from two reading heads on a delay line) sit in front of it.

## Auto Gain

At the first start, all styles are measured with music-like noise at 27 levels, which takes about 0.2 s. Auto Gain looks up how much louder a style gets at this Drive and takes it back. It assumes a track around -18 dB RMS, less for narrow bands. Since only settings count, it cannot pump, and louder parts stay louder.

## Bands

Minimum phase: Linkwitz-Riley style filters whose sum is flat. Linear phase: FFT filters, about 65 ms of latency. Both come from Advanced MB.

## Oversampling

`FastOversampler`: half-band filters, each doubling in linear phase. The passband is flat to 0.45 of the sample rate and the latency is a whole number of samples. One instance carries all bands. Images and aliases of the filters are about 110 dB down.

| A 5 kHz sine, 0 dB, Soft Clip, Drive 60 % | Strongest alias |
|---|---|
| Off | -40 dB |
| 2x | -113 dB |
| 4x and more | below -140 dB |

## Feedback

A delay line at the oversampled rate, tuned to Pitch, with a low-pass and a DC blocker. The style itself limits it. It is gated by the input, so it dies when the music stops.

## CPU

Share of one core in a cloud container, stereo at 48 kHz; expect less on a recent Mac.

| Setup | 4x |
|---|---|
| One band, Soft Clip | 1.0 % |
| One band, Warm Tube | 2.0 % |
| One band, Hot Tape | 2.8 % |
| Three bands | 6.6 % |
| Six bands | 13.7 % |

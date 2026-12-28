/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "../parameters/ParameterIDs.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

/** All parameter values of one moment, without strings or locks. */
struct Settings
{
    std::array<float, Params::kNumTargets> controls {};     // normalised, in target order

    struct Band
    {
        int style = 0;
        std::array<bool, Params::numBandSwitches> switches {};
    };
    std::array<Band, Constants::kMaxBands> bands;
    std::array<int, Constants::kMaxCrossovers> slopes {};
    int numBands = 1, quality = 0, channelMode = 0;
    bool autoGain = true, linearPhase = false, delta = false;

    struct Lfo
    {
        int shape = 0, division = 0;
        bool sync = false, retrigger = false;
        float phase = 0, smooth = 0;
        std::array<float, Constants::kNumLfoSteps> steps {};
    };
    std::array<Lfo, Constants::kNumLfos> lfos;
    struct Follower { int input = 0; bool transients = false; float gain = 0, attack = 5, release = 150; };
    std::array<Follower, Constants::kNumFollowers> followers;
    struct Envelope { int trigger = 0; float threshold = 0, attack = 5, decay = 200, sustain = 0.5f, release = 300; };
    std::array<Envelope, Constants::kNumEnvelopes> envelopes;
    float padX = 0, padY = 0;
    struct Slot { int source = 0, target = -1; float amount = 0; };
    std::array<Slot, Constants::kNumSlots> slots;
};

/** Reads all parameters on the audio thread. */
class SettingsReader
{
public:
    explicit SettingsReader (juce::AudioProcessorValueTreeState&);
    void read (Settings&) const noexcept;

private:
    using Raw = std::atomic<float>*;
    std::array<juce::RangedAudioParameter*, Params::kNumTargets> parameters {};
    struct Band { Raw style {}; std::array<Raw, Params::numBandSwitches> switches {}; };
    std::array<Band, Constants::kMaxBands> bands;
    std::array<Raw, Constants::kMaxCrossovers> slopes {};
    Raw numBands {}, quality {}, channelMode {}, autoGain {}, linearPhase {}, delta {}, padX {}, padY {};
    struct Lfo { Raw shape, sync, div, phase, smooth, retrigger; std::array<Raw, Constants::kNumLfoSteps> steps; };
    std::array<Lfo, Constants::kNumLfos> lfos {};
    std::array<std::array<Raw, 5>, Constants::kNumFollowers> followers {};
    std::array<std::array<Raw, 6>, Constants::kNumEnvelopes> envelopes {};
    std::array<std::array<Raw, 3>, Constants::kNumSlots> slots {};
};

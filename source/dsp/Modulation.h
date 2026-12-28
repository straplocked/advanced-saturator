/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "../parameters/Settings.h"

/** The LFOs, followers, envelopes, pad and MIDI, and what they do to the
    controls. Runs once per tick on the audio thread, without allocation. */
class Modulation
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    void handleMidi (const juce::MidiMessage&) noexcept;

    /** Song position for the synced LFOs. `quarters` < 0: not playing. */
    struct Clock { double quarters = -1.0, bpm = 120.0; };

    /** Peak levels (linear) during the last tick. */
    struct Levels
    {
        float input = 0, sidechain = 0;
        std::array<float, Constants::kMaxBands> bands {};
    };

    void tick (const Settings&, const Levels&, const Clock&) noexcept;

    /** The offset of one control from its knob, on its 0..1 scale. */
    float getOffset (int target) const noexcept { return offsets[(size_t) target]; }
    float getSource (int source) const noexcept { return sources[(size_t) source]; }
    float getLfoPhase (int i) const noexcept { return (float) lfos[(size_t) i].shownPhase; }

    static float lfoShape (const Settings::Lfo&, double phase, int cycle, int seed) noexcept;

private:
    struct Lfo { double phase = 0, shownPhase = 0; int cycle = 0; float value = 0; bool started = false; };
    struct Follower { float fast = 0, slow = 0; };
    struct Envelope { float value = 0; enum { idle, attack, decay } stage = idle; bool gate = false; };

    void tickLfo (int index, const Settings&, const Clock&) noexcept;
    static float pick (const Levels&, int input) noexcept;

    double tickSeconds = 32.0 / 48000.0;
    std::array<Lfo, Constants::kNumLfos> lfos;
    std::array<Follower, Constants::kNumFollowers> followers;
    std::array<Envelope, Constants::kNumEnvelopes> envelopes;
    std::array<float, Params::numSources> sources {};
    std::array<float, Params::kNumTargets> offsets {};
    std::array<Settings::Slot, Constants::kNumSlots> lastSlots {};
    float reconnecting = 0;     // 1 .. 0 after a connection changed

    int heldNotes = 0;
    bool noteStarted = false;
    float velocityValue = 0, wheel = 0, bend = 0, pressure = 0, key = 0;
};

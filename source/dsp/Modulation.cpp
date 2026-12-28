/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "Modulation.h"
#include "../utils/MathUtils.h"

namespace
{
    /** A fixed random number in -1 .. 1 for every cycle, so that a bounce repeats exactly. */
    float randomFor (int cycle, int seed) noexcept
    {
        auto h = (std::uint32_t) cycle * 0x9e3779b1u ^ ((std::uint32_t) seed + 1u) * 0x85ebca77u;
        h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
        return (float) (h >> 8) * (2.0f / 16777215.0f) - 1.0f;
    }
    float approach (double tickSeconds, double ms) noexcept
    {
        return (float) (1.0 - std::exp (-tickSeconds / std::max (1.0e-5, ms * 0.001)));
    }
}

void Modulation::prepare (double sampleRate) noexcept
{
    tickSeconds = Constants::kTickSamples / sampleRate;
    reset();
}

void Modulation::reset() noexcept
{
    lfos = {};
    followers = {};
    envelopes = {};
    sources = {};
    offsets = {};
    reconnecting = 0.0f;
    heldNotes = 0;
    noteStarted = false;
    velocityValue = wheel = bend = pressure = key = 0;
}

void Modulation::handleMidi (const juce::MidiMessage& m) noexcept
{
    if (m.isNoteOn())
    {
        ++heldNotes;
        noteStarted = true;
        velocityValue = m.getFloatVelocity();
        key = (float) (m.getNoteNumber() - 60) / 48.0f;
    }
    else if (m.isNoteOff())
        heldNotes = std::max (0, heldNotes - 1);
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        heldNotes = 0;
    else if (m.isController() && m.getControllerNumber() == 1)
        wheel = (float) m.getControllerValue() / 127.0f;
    else if (m.isPitchWheel())
        bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    else if (m.isChannelPressure())
        pressure = (float) m.getChannelPressureValue() / 127.0f;
}

float Modulation::pick (const Levels& levels, int input) noexcept
{
    if (input <= 0)
        return levels.input;
    return input <= Constants::kMaxBands ? levels.bands[(size_t) input - 1] : levels.sidechain;
}

float Modulation::lfoShape (const Settings::Lfo& s, double phase, int cycle, int seed) noexcept
{
    const float p = (float) phase;
    switch (s.shape)
    {
        case 0:  return std::sin (juce::MathConstants<float>::twoPi * p);
        case 1:  return 1.0f - 4.0f * std::abs (p < 0.75f ? p - 0.25f : p - 1.25f);
        case 2:  return 2.0f * p - 1.0f;
        case 3:  return 1.0f - 2.0f * p;
        case 4:  return p < 0.5f ? 1.0f : -1.0f;
        case 5:  return randomFor (cycle, seed);
        case 6:
        {
            const float from = randomFor (cycle, seed), to = randomFor (cycle + 1, seed);
            return from + (to - from) * p * p * (3.0f - 2.0f * p);
        }
        default: return s.steps[(size_t) std::clamp ((int) (p * Constants::kNumLfoSteps), 0, Constants::kNumLfoSteps - 1)];
    }
}

void Modulation::tickLfo (int index, const Settings& settings, const Clock& clock) noexcept
{
    const auto& s = settings.lfos[(size_t) index];
    auto& l = lfos[(size_t) index];

    if (s.retrigger && noteStarted)
    {
        l.phase = 0;
        l.cycle = 0;
    }
    const double quarters = Params::divisionInQuarters (s.division);
    double position = l.phase;
    int cycle = l.cycle;
    if (s.sync && clock.quarters >= 0.0 && ! s.retrigger)
    {
        const double cycles = clock.quarters / quarters;
        cycle = (int) std::floor (cycles);
        position = cycles - cycle;
        l.phase = position;     // carries on from here when the song stops
        l.cycle = cycle;
    }

    double shifted = position + s.phase;
    if (shifted >= 1.0) { shifted -= 1.0; ++cycle; }
    l.shownPhase = shifted;
    const float value = lfoShape (s, std::clamp (shifted, 0.0, 0.999999), cycle, index);
    // Smoothing in proportion to the cycle, so that it sounds alike at every rate
    const int target = Params::kFirstLfoRate + index;
    const double hz = s.sync ? clock.bpm / 60.0 / quarters
                             : Params::kLfoRate.fromNormalised (settings.controls[(size_t) target] + offsets[(size_t) target]);
    const float coef = s.smooth <= 0.0f && l.started ? 1.0f : approach (tickSeconds, 250.0 * s.smooth * s.smooth / std::max (0.01, hz));
    l.value = l.started ? l.value + coef * (value - l.value) : value;
    l.started = true;

    l.phase += hz * tickSeconds;
    if (l.phase >= 1.0)
    {
        const double whole = std::floor (l.phase);
        l.phase -= whole;
        l.cycle += (int) whole;
    }
}

void Modulation::tick (const Settings& s, const Levels& levels, const Clock& clock) noexcept
{
    for (int i = 0; i < Constants::kNumLfos; ++i)
    {
        tickLfo (i, s, clock);
        sources[(size_t) (Params::lfo1 + i)] = lfos[(size_t) i].value;
    }

    for (size_t i = 0; i < followers.size(); ++i)
    {
        const auto& f = s.followers[i];
        auto& state = followers[i];
        const float x = pick (levels, f.input) * MathUtils::dbToGain (f.gain);
        state.fast += approach (tickSeconds, x > state.fast ? f.attack : f.release) * (x - state.fast);
        state.slow += approach (tickSeconds, x > state.slow ? 60.0 : 200.0) * (x - state.slow);
        const float db = MathUtils::gainToDb (state.fast + 1.0e-5f);
        // -48 .. 0 dBFS moves it from 0 to 1; transients: how far a hit stands out
        sources[Params::follow1 + i] = std::clamp (f.transients ? (db - MathUtils::gainToDb (state.slow + 1.0e-3f)) / 12.0f
                                                                : db / 48.0f + 1.0f, 0.0f, 1.0f);
    }

    for (size_t i = 0; i < envelopes.size(); ++i)
    {
        const auto& e = s.envelopes[i];
        auto& state = envelopes[i];
        const bool midi = e.trigger == 0;
        const float level = midi ? 0.0f : pick (levels, e.trigger - 1);
        const float threshold = MathUtils::dbToGain (e.threshold);
        const bool gate = midi ? heldNotes > 0 : level > (state.gate ? 0.5f * threshold : threshold);
        if ((gate && ! state.gate) || (midi && noteStarted))
            state.stage = Envelope::attack;
        else if (! gate)
            state.stage = Envelope::idle;
        state.gate = gate;

        if (state.stage == Envelope::attack)
        {
            state.value += approach (tickSeconds, e.attack / 1.5) * (1.3f - state.value);
            if (state.value >= 1.0f)
            {
                state.value = 1.0f;
                state.stage = Envelope::decay;
            }
        }
        else
        {
            const bool falling = state.stage == Envelope::decay;
            state.value += approach (tickSeconds, (falling ? e.decay : e.release) / 3.0) * ((falling ? e.sustain : 0.0f) - state.value);
        }
        sources[Params::envelope1 + i] = state.value;
    }

    sources[Params::padX] = s.padX;
    sources[Params::padY] = s.padY;
    sources[Params::velocity] = velocityValue;
    sources[Params::modWheel] = wheel;
    sources[Params::pitchBend] = bend;
    sources[Params::aftertouch] = pressure;
    sources[Params::keyTrack] = key;
    noteStarted = false;

    std::array<float, Params::kNumTargets> wanted {};
    for (size_t i = 0; i < s.slots.size(); ++i)
        if (s.slots[i].source != lastSlots[i].source || s.slots[i].target != lastSlots[i].target)
        {
            lastSlots[i] = s.slots[i];
            reconnecting = 1.0f;
        }
    for (const auto& slot : s.slots)
        if (slot.source > 0 && slot.source < Params::numSources && slot.target >= 0 && slot.target < Params::kNumTargets)
            wanted[(size_t) slot.target] += slot.amount * sources[(size_t) slot.source];

    // Square waves move a control fast, but not in one step. New connections take their time.
    const float glide = approach (tickSeconds, reconnecting > 0.0f ? 12.0 : 1.5);
    reconnecting = std::max (0.0f, reconnecting - (float) tickSeconds / 0.06f);
    for (size_t t = 0; t < offsets.size(); ++t)
        offsets[t] += glide * (wanted[t] - offsets[t]);
}

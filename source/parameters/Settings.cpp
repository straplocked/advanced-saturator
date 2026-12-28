/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "Settings.h"

SettingsReader::SettingsReader (juce::AudioProcessorValueTreeState& state)
{
    using namespace Params;
    auto raw = [&state] (const juce::String& id)
    {
        auto* value = state.getRawParameterValue (id);
        jassert (value != nullptr);
        return value;
    };
    for (int t = 0; t < kNumTargets; ++t)
    {
        parameters[(size_t) t] = state.getParameter (targetID (t));
    }
    for (int b = 0; b < Constants::kMaxBands; ++b)
    {
        bands[(size_t) b].style = raw (band (b, kStyle));
        for (int s = 0; s < numBandSwitches; ++s)
            bands[(size_t) b].switches[(size_t) s] = raw (band (b, (BandSwitch) s));
    }
    for (int x = 0; x < Constants::kMaxCrossovers; ++x)
        slopes[(size_t) x] = raw (crossoverSlope (x));
    numBands = raw (kNumBands);
    quality = raw (kQuality);
    channelMode = raw (kChannelMode);
    autoGain = raw (kAutoGain);
    linearPhase = raw (kLinearPhase);
    delta = raw (kDelta);
    padX = raw (kPadX.id);
    padY = raw (kPadY.id);
    for (int i = 0; i < Constants::kNumLfos; ++i)
    {
        auto& l = lfos[(size_t) i];
        l.shape = raw (lfo (i, "shape"));
        l.sync = raw (lfo (i, "sync"));
        l.div = raw (lfo (i, "div"));
        l.phase = raw (lfo (i, "phase"));
        l.smooth = raw (lfo (i, "smooth"));
        l.retrigger = raw (lfo (i, "retrig"));
        for (int s = 0; s < Constants::kNumLfoSteps; ++s)
            l.steps[(size_t) s] = raw (lfoStep (i, s));
    }
    for (int i = 0; i < Constants::kNumFollowers; ++i)
        followers[(size_t) i] = { raw (follower (i, "input")), raw (follower (i, "transient")), raw (follower (i, "gain")),
                                  raw (follower (i, "attack")), raw (follower (i, "release")) };
    for (int i = 0; i < Constants::kNumEnvelopes; ++i)
        envelopes[(size_t) i] = { raw (envelope (i, "trigger")), raw (envelope (i, "threshold")), raw (envelope (i, "attack")),
                                  raw (envelope (i, "decay")), raw (envelope (i, "sustain")), raw (envelope (i, "release")) };
    for (int i = 0; i < Constants::kNumSlots; ++i)
        slots[(size_t) i] = { raw (slot (i, "source")), raw (slot (i, "target")), raw (slot (i, "amount")) };
}

void SettingsReader::read (Settings& s) const noexcept
{
    auto value = [] (Raw r) { return r->load (std::memory_order_relaxed); };
    auto on = [&] (Raw r) { return value (r) >= 0.5f; };
    auto index = [&] (Raw r) { return (int) value (r); };

    for (size_t t = 0; t < parameters.size(); ++t)
        s.controls[t] = parameters[t]->getValue();
    for (size_t b = 0; b < bands.size(); ++b)
    {
        s.bands[b].style = index (bands[b].style);
        for (size_t i = 0; i < bands[b].switches.size(); ++i)
            s.bands[b].switches[i] = on (bands[b].switches[i]);
    }
    for (size_t x = 0; x < slopes.size(); ++x)
        s.slopes[x] = index (slopes[x]);
    s.numBands = std::clamp ((int) std::lround (value (numBands)), 1, Constants::kMaxBands);
    s.quality = index (quality);
    s.channelMode = index (channelMode);
    s.autoGain = on (autoGain);
    s.linearPhase = on (linearPhase);
    s.delta = on (delta);
    s.padX = value (padX);
    s.padY = value (padY);
    for (size_t i = 0; i < lfos.size(); ++i)
    {
        const auto& l = lfos[i];
        auto& out = s.lfos[i];
        out.shape = index (l.shape);
        out.sync = on (l.sync);
        out.division = index (l.div);
        out.phase = value (l.phase) / 360.0f;
        out.smooth = value (l.smooth) * 0.01f;
        out.retrigger = on (l.retrigger);
        for (size_t k = 0; k < l.steps.size(); ++k)
            out.steps[k] = value (l.steps[k]);
    }
    for (size_t i = 0; i < followers.size(); ++i)
    {
        const auto& f = followers[i];
        s.followers[i] = { index (f[0]), on (f[1]), value (f[2]), value (f[3]), value (f[4]) };
    }
    for (size_t i = 0; i < envelopes.size(); ++i)
    {
        const auto& e = envelopes[i];
        s.envelopes[i] = { index (e[0]), value (e[1]), value (e[2]), value (e[3]), value (e[4]) * 0.01f, value (e[5]) };
    }
    for (size_t i = 0; i < slots.size(); ++i)
        s.slots[i] = { index (slots[i][0]), index (slots[i][1]) - 1, value (slots[i][2]) * 0.01f };
}

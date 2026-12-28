/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "ParameterLayout.h"
#include "ParameterIDs.h"
#include "../dsp/SaturationStyles.h"
#include <pfs_core/pfs_core.h>

namespace
{
    // juce::String shows all digits when asked for none
    juce::String fixed (float v, int decimals) { return decimals == 0 ? juce::String (juce::roundToInt (v)) : pfs::ValueText::fixed (v, decimals); }
}

juce::String Params::format (Unit unit, float v)
{
    auto sided = [&] (const char* negative, const char* positive)
    {
        const int n = juce::roundToInt (std::abs (v));
        return n == 0 ? juce::String ("0") : juce::String (n) + (v < 0 ? negative : positive);
    };
    switch (unit)
    {
        case Unit::percent:      return fixed (v, 0) + " %";
        case Unit::dB:           return fixed (v, 1) + " dB";
        case Unit::pan:          return juce::roundToInt (v) == 0 ? juce::String ("C") : sided (" L", " R");
        case Unit::bias:         return sided (" -", " +");
        case Unit::tilt:         return sided (" dark", " bright");
        case Unit::dynamics:     return sided (" gate", " comp");
        case Unit::degrees:      return fixed (v, 0) + juce::String::fromUTF8 ("\xc2\xb0");
        case Unit::milliseconds: return v >= 1000.0f ? fixed (v / 1000.0f, 2) + " s" : fixed (v, v < 10.0f ? 1 : 0) + " ms";
        case Unit::hertz:
            if (v >= 9950.0f) return fixed (v / 1000.0f, 1) + " kHz";
            if (v >= 999.5f)  return fixed (v / 1000.0f, 2) + " kHz";
            return fixed (v, v < 10.0f ? 2 : 0) + " Hz";
        case Unit::plain:        break;
    }
    return fixed (v, 2);
}

float Params::parse (Unit unit, const juce::String& text)
{
    const auto t = text.trim().toLowerCase();
    float v = t.retainCharacters ("0123456789.-").getFloatValue();
    if (unit == Unit::hertz && t.containsChar ('k'))
        v *= 1000.0f;
    if (unit == Unit::milliseconds && t.endsWithChar ('s') && ! t.endsWith ("ms"))
        v *= 1000.0f;
    const bool negative = (unit == Unit::pan && t.containsChar ('l'))
                          || (unit == Unit::tilt && t.contains ("dark"))
                          || (unit == Unit::dynamics && t.contains ("gate"));
    if (unit == Unit::bias && t.endsWithChar ('-'))
        return -std::abs (t.initialSectionContainingOnly ("0123456789.").getFloatValue());
    return negative ? -std::abs (v) : v;
}

juce::AudioProcessorValueTreeState::ParameterLayout ParameterLayout::createLayout()
{
    using namespace Params;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const juce::String& id, const juce::String& name, const Spec& spec, float def)
    {
        juce::NormalisableRange<float> range (spec.min, spec.max,
            [spec] (float, float, float t) { return spec.fromNormalised (t); },
            [spec] (float, float, float v) { return spec.toNormalised (v); });
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([unit = spec.unit] (float v, int) { return format (unit, v); })
                .withValueFromStringFunction ([unit = spec.unit] (const juce::String& t) { return parse (unit, t); })));
    };
    auto addBool = [&layout] (const juce::String& id, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    };
    auto addChoice = [&layout] (const juce::String& id, const juce::String& name, const juce::StringArray& items, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };

    // New parameters go to the end, so that hosts keep the order of the old ones.
    for (const auto& spec : kGlobal)
        addFloat (spec.id, spec.name, spec, spec.def);
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { kNumBands, 1 }, "Bands", 1, Constants::kMaxBands, 1));
    addBool (kAutoGain, "Auto Gain", true);
    addChoice (kQuality, "Quality", qualityNames(), 2);
    addBool (kLinearPhase, "Linear Phase", false);
    addChoice (kChannelMode, "Channel Mode", channelModeNames(), 0);
    addBool (kDelta, "Delta", false);
    addBool (kBypass, "Bypass", false);

    for (int b = 0; b < Constants::kMaxBands; ++b)
    {
        const auto prefix = "Band " + juce::String (b + 1) + " ";
        addChoice (band (b, kStyle), prefix + "Style", getStyleNames(), (int) StyleID::warmTube);
        for (const auto& spec : kBand)
            addFloat (band (b, spec.id), prefix + spec.name, spec, spec.def);
        for (const auto& spec : kBandSwitches)
            addBool (band (b, spec.id), prefix + spec.name, spec.def);
    }
    for (int x = 0; x < Constants::kMaxCrossovers; ++x)
    {
        const auto name = "Crossover " + juce::String (x + 1);
        addFloat (crossoverFreq (x), name, kCrossover, kCrossoverDefaults[(size_t) x]);
        addChoice (crossoverSlope (x), name + " Slope", slopeNames(), 2);
    }

    for (int i = 0; i < Constants::kNumLfos; ++i)
    {
        const auto prefix = "LFO " + juce::String (i + 1) + " ";
        addChoice (lfo (i, "shape"), prefix + "Shape", lfoShapes(), 0);
        addBool (lfo (i, "sync"), prefix + "Sync", false);
        addFloat (lfo (i, "rate"), prefix + "Rate", kLfoRate, kLfoRate.def);
        addChoice (lfo (i, "div"), prefix + "Division", lfoDivisions(), 5);
        addFloat (lfo (i, "phase"), prefix + "Phase", kLfoPhase, 0.0f);
        addFloat (lfo (i, "smooth"), prefix + "Smooth", kLfoSmooth, 0.0f);
        addBool (lfo (i, "retrig"), prefix + "Restart on Notes", false);
        for (int s = 0; s < Constants::kNumLfoSteps; ++s)
        {
            constexpr float steps[] { 1.0f, -0.5f, 0.5f, -1.0f, 0.75f, 0.0f, 0.25f, -0.75f };
            addFloat (lfoStep (i, s), prefix + "Step " + juce::String (s + 1), kPadX, steps[s]);
        }
    }
    for (int i = 0; i < Constants::kNumFollowers; ++i)
    {
        const auto prefix = "Follower " + juce::String (i + 1) + " ";
        addChoice (follower (i, "input"), prefix + "Input", followerInputs(), 0);
        addBool (follower (i, "transient"), prefix + "Transients", false);
        for (const auto* spec : { &kFollowGain, &kFollowAttack, &kFollowRelease })
            addFloat (follower (i, spec->id), prefix + spec->name, *spec, spec->def);
    }
    for (int i = 0; i < Constants::kNumEnvelopes; ++i)
    {
        const auto prefix = "Envelope " + juce::String (i + 1) + " ";
        addChoice (envelope (i, "trigger"), prefix + "Trigger", envelopeTriggers(), 1);
        for (const auto* spec : { &kEnvThreshold, &kEnvAttack, &kEnvDecay, &kEnvSustain, &kEnvRelease })
            addFloat (envelope (i, spec->id), prefix + spec->name, *spec, spec->def);
    }
    addFloat (kPadX.id, kPadX.name, kPadX, 0.0f);
    addFloat (kPadY.id, kPadY.name, kPadY, 0.0f);

    juce::StringArray targets { "None" };
    for (int t = 0; t < kNumTargets; ++t)
        targets.add (targetName (t));
    const Spec amount { "amount", "Amount", -100.0f, 100.0f, 0.0f, 1.0f, Unit::percent };
    for (int i = 0; i < Constants::kNumSlots; ++i)
    {
        const auto prefix = "Mod " + juce::String (i + 1) + " ";
        addChoice (slot (i, "source"), prefix + "Source", sourceNames(), 0);
        addChoice (slot (i, "target"), prefix + "Target", targets, 0);
        addFloat (slot (i, "amount"), prefix + "Amount", amount, 0.0f);
    }
    return layout;
}

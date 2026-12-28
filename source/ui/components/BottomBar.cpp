/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "BottomBar.h"

BottomBar::BottomBar (UiContext& c)
    : input (c, "Input", Knob::Look::inlined), mix (c, "Mix", Knob::Look::inlined), output (c, "Output", Knob::Look::inlined)
{
    auto& state = c.processor.getAPVTS();
    auto add = [this] (juce::Component& child, const char* help) { child.setComponentID (help); addAndMakeVisible (child); };
    add (input, "bottom.input");
    add (mix, "bottom.mix");
    add (output, "bottom.output");
    add (autoGain, "bottom.autogain");
    add (linearPhase, "bottom.linear");
    add (quality, "bottom.quality");
    add (channels, "bottom.channels");
    add (modulation, "bottom.modulation");
    input.attach (Params::kGlobal[Params::inputGain].id);
    mix.attach (Params::kGlobal[Params::globalMix].id);
    output.attach (Params::kGlobal[Params::outputGain].id);
    autoGain.attach (state, Params::kAutoGain);
    linearPhase.attach (state, Params::kLinearPhase);
    quality.attach (state, Params::kQuality);
    channels.attach (state, Params::kChannelMode);
    modulation.setClickingTogglesState (true);
    modulation.setColour (juce::TextButton::buttonOnColourId, ColourPalette::modulation().withAlpha (0.4f));
    modulation.onClick = [this] { if (onShowModulation) onShowModulation (modulation.getToggleState()); };
}

void BottomBar::refresh()
{
    for (auto* k : { &input, &mix, &output })
        k->refresh();
}

void BottomBar::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setGradientFill ({ ColourPalette::panelTop(), 0.0f, 0.0f, ColourPalette::panelBottom(), 0.0f, r.getBottom(), false });
    g.fillRect (r);
    g.setColour (ColourPalette::bevelLight());
    g.fillRect (r.withHeight (1.0f));
    g.setFont (pfs::Fonts::getBody (10.0f));
    g.setColour (ColourPalette::textDim());
    for (const auto& [menu, name] : { std::pair<const juce::Component*, const char*> { &quality, "Quality" }, { &channels, "Channels" } })
        g.drawText (name, menu->getX() - 62, menu->getY(), 56, menu->getHeight(), juce::Justification::centredRight, false);
}

void BottomBar::resized()
{
    auto area = getLocalBounds().reduced (10, 5);
    auto middle = [] (juce::Rectangle<int> r) { return r.withSizeKeepingCentre (r.getWidth(), 24); };
    input.setBounds (area.removeFromLeft (112));
    autoGain.setBounds (middle (area.removeFromLeft (84)));
    output.setBounds (area.removeFromRight (112));
    mix.setBounds (area.removeFromRight (100));
    area.removeFromRight (6);
    modulation.setBounds (middle (area.removeFromRight (92)));

    // The rest, in the middle of what is left
    area = area.withSizeKeepingCentre (juce::jmin (area.getWidth(), 480), area.getHeight());
    area.removeFromLeft (62);
    quality.setBounds (middle (area.removeFromLeft (100)));
    area.removeFromLeft (8);
    linearPhase.setBounds (middle (area.removeFromLeft (92)));
    area.removeFromLeft (64);
    channels.setBounds (middle (area.removeFromLeft (92)));
}

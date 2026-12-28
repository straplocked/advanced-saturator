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

#include "BandPanel.h"

BandPanel::BandPanel (UiContext& c) : context (c), style (c)
{
    using namespace Params;
    addAndMakeVisible (style);
    for (int i = 0; i < numBandControls; ++i)
    {
        juce::String name (kBand[(size_t) i].name);
        if (i == feedbackFreq) name = "Pitch";
        if (i == drivePan)     name = "Drive L/R";
        auto& k = knobs[(size_t) i];
        k = std::make_unique<Knob> (context, name, i == drive ? Knob::Look::hero : Knob::Look::normal);
        k->setComponentID (juce::String ("band.") + kBand[(size_t) i].id);
        addAndMakeVisible (*k);
    }
    slam.setComponentID ("band.slam");
    bump.setComponentID ("band.bump");
    steep.setComponentID ("band.steep");
    for (auto* b : std::initializer_list<juce::Button*> { &slam, &bump, &steep })
        addAndMakeVisible (b);
    showBand();
}

void BandPanel::showBand()
{
    using namespace Params;
    auto& state = context.processor.getAPVTS();
    for (int i = 0; i < numBandControls; ++i)
    {
        knobs[(size_t) i]->attach (band (context.band, kBand[(size_t) i].id));
        knobs[(size_t) i]->setArcColour (ColourPalette::band (context.band));
    }
    slam.attach (state, band (context.band, Params::slam));
    bump.attach (state, band (context.band, Params::bump));
    steep.attach (state, band (context.band, Params::steep));
    style.refresh();
    repaint();
}

void BandPanel::refresh (float heat)
{
    for (auto& k : knobs)
        k->refresh();
    knobs[Params::drive]->setGlow (heat);
    style.refresh();
}

void BandPanel::SlamButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool on = getToggleState();
    g.setColour (ColourPalette::knobShadow());
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f), 6.0f);
    if (down || on)
        r = r.translated (0.0f, 1.0f);
    const auto red = ColourPalette::danger();
    g.setGradientFill ({ on ? red.brighter (0.35f) : red.darker (1.3f), r.getCentreX(), r.getY(), on ? red.darker (0.2f) : red.darker (2.6f), r.getCentreX(), r.getBottom(), false });
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.35f : over ? 0.22f : 0.10f));
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    g.setFont (pfs::Fonts::getBold (12.0f));
    g.setColour (on ? juce::Colours::white : ColourPalette::textBright().withAlpha (0.8f));
    g.drawText ("SLAM  +20 dB", r, juce::Justification::centred, false);
}

void BandPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setGradientFill ({ ColourPalette::panelTop(), 0.0f, 0.0f, ColourPalette::panelBottom(), 0.0f, bounds.getBottom(), false });
    g.fillRect (bounds);
    g.setColour (ColourPalette::band (context.band).withAlpha (0.8f));
    g.fillRect (bounds.withHeight (2.0f));
    for (const auto& s : sections)
    {
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillRoundedRectangle (s.area.toFloat(), 6.0f);
        g.setColour (ColourPalette::bevelLight().withMultipliedAlpha (0.5f));
        g.drawRoundedRectangle (s.area.toFloat().reduced (0.5f), 6.0f, 1.0f);
        g.setFont (pfs::Fonts::getBold (9.5f));
        g.setColour (ColourPalette::axisText());
        g.drawText (s.name, s.area.withHeight (18).reduced (8, 0), juce::Justification::centredLeft, false);
    }
}

void BandPanel::resized()
{
    using namespace Params;
    sections.clear();
    auto area = getLocalBounds().reduced (8, 8).withTrimmedTop (2);
    const float unit = (float) (area.getWidth() - 5 * 6) / 100.0f;
    auto take = [&] (const char* name, float share)
    {
        auto section = area.removeFromLeft (juce::roundToInt (unit * share));
        area.removeFromLeft (6);
        if (name != nullptr)
            sections.push_back ({ name, section });
        return section.withTrimmedTop (name != nullptr ? 18 : 0).reduced (4, 2);
    };
    auto grid = [this] (juce::Rectangle<int> r, std::initializer_list<BandControl> controls)
    {
        const int w = r.getWidth() / 2, h = r.getHeight() / 2;
        int i = 0;
        for (auto c : controls)
        {
            knobs[(size_t) c]->setBounds (r.getX() + (i % 2) * w, r.getY() + (i / 2) * h, w, h - 2);
            ++i;
        }
    };

    style.setBounds (take (nullptr, 19.5f));

    auto big = take (nullptr, 15.5f);
    slam.setBounds (big.removeFromBottom (32).reduced (6, 0));
    big.removeFromBottom (2);
    knobs[drive]->setBounds (big);

    auto filters = take ("Filter", 23.0f);
    auto switches = filters.removeFromBottom (26);
    const int third = filters.getWidth() / 3;
    filters = filters.withSizeKeepingCentre (filters.getWidth(), juce::jmin (filters.getHeight(), 118));
    int x = filters.getX();
    for (auto c : { lowCut, tone, highCut })
    {
        knobs[(size_t) c]->setBounds (x, filters.getY(), third, filters.getHeight());
        x += third;
    }
    bump.setBounds (switches.removeFromLeft (third).withSizeKeepingCentre (54, 22));
    steep.setBounds (switches.removeFromRight (third).withSizeKeepingCentre (54, 22));

    grid (take ("Character", 14.0f), { bias, dynamics, feedback, feedbackFreq });
    grid (take ("EQ", 14.0f), { bass, mid, treble, presence });
    grid (take ("Band output", 14.0f), { mix, level, pan, drivePan });
}

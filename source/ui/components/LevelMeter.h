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

#pragma once

#include "UiContext.h"
#include "../LookAndFeel/ColourPalette.h"

/** Peak level of both channels, with the highest value in numbers. Click to forget it. */
class LevelMeter : public juce::Component
{
public:
    LevelMeter (UiContext& c, bool isOutput) : context (c), output (isOutput)
    {
        setComponentID (output ? "meter.output" : "meter.input");
    }

    void refresh()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            const float db = MathUtils::gainToDb (context.processor.takePeak (output, ch) + 1.0e-6f);
            auto& v = level[(size_t) ch];
            v = juce::jmax (db, v - 1.2f);
            highest = juce::jmax (highest, db);
        }
        if (level != shown)
        {
            shown = level;
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent&) override { highest = -100.0f; repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setFont (pfs::Fonts::getBody (9.5f));
        g.setColour (ColourPalette::axisText());
        g.drawText (output ? "Out" : "In", r.removeFromTop (13.0f), juce::Justification::centred, false);
        g.setFont (pfs::Fonts::getMono (8.5f));
        g.setColour (highest > 0.0f ? ColourPalette::danger() : ColourPalette::textDim());
        g.drawText (highest < -90.0f ? juce::String ("-") : juce::String (highest, highest <= -10.0f ? 0 : 1), r.removeFromBottom (13.0f), juce::Justification::centred, false);
        const float w = (r.getWidth() - 2.0f) * 0.5f;
        for (int ch = 0; ch < 2; ++ch)
        {
            const juce::Rectangle<float> bar (r.getX() + (float) ch * (w + 2.0f), r.getY(), w, r.getHeight());
            g.setColour (ColourPalette::background());
            g.fillRect (bar);
            const float t = juce::jlimit (0.0f, 1.0f, (shown[(size_t) ch] + 60.0f) / 66.0f);
            juce::ColourGradient fill (ColourPalette::meterLow(), 0.0f, bar.getBottom(), ColourPalette::meterHigh(), 0.0f, bar.getY(), false);
            fill.addColour (0.7, ColourPalette::meterMid());
            fill.addColour (0.905, ColourPalette::heat (0.75f));
            fill.addColour (0.91, ColourPalette::meterHigh());
            g.setGradientFill (fill);
            g.fillRect (bar.withTop (bar.getBottom() - t * bar.getHeight()));
        }
        g.setColour (ColourPalette::textDim().withAlpha (0.5f));
        g.fillRect (r.getX(), r.getY() + r.getHeight() * 6.0f / 66.0f, r.getWidth(), 1.0f);     // 0 dB
    }

private:
    UiContext& context;
    const bool output;
    std::array<float, 2> level { -100.0f, -100.0f }, shown { 0.0f, 0.0f };
    float highest = -100.0f;
};

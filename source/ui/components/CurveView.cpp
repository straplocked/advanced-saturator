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

#include "CurveView.h"
#include "../LookAndFeel/ColourPalette.h"
#include "../../dsp/StyleKernel.h"
#include "../../utils/MathUtils.h"

CurveView::CurveView (UiContext& c) : context (c) { setComponentID ("display.curve"); }

void CurveView::refresh()
{
    using namespace Params;
    auto& p = context.processor;
    auto live = [&] (BandControl control)
    {
        const int target = bandTarget (context.band, control);
        for (int i = 0; i < Constants::kNumSlots; ++i)
            if (context.isUsed (i) && context.slots[(size_t) i].target == target)
                return kBand[(size_t) control].fromNormalised (p.getEngine().getLiveControl (target));
        return p.get (band (context.band, control));
    };
    const Setup now { juce::roundToInt (p.get (band (context.band, kStyle))), context.band,
                      live (drive) + (p.get (band (context.band, slam)) > 0.5f ? 100.0f * Constants::kSlamDb / (Constants::kMaxDriveDb - Constants::kMinDriveDb) : 0.0f),
                      live (bias) };
    if (now != shown)
    {
        shown = now;
        measure();
        repaint();
    }
}

void CurveView::measure()
{
    // A slow wave, so that the filters inside a style do not turn the curve into an ellipse
    constexpr double hz = 240.0;
    StyleKernel kernel;
    kernel.prepare (hz * kPeriod);
    kernel.setStyle ((StyleID) shown.style);
    const float db = Constants::kMinDriveDb + 0.01f * shown.drive * (Constants::kMaxDriveDb - Constants::kMinDriveDb);
    kernel.setDrive (db, 0.01f * shown.bias);
    const float gain = MathUtils::dbToGain (db) * kernel.getStyleGain();

    auto run = [&] (float level, std::array<float, kPeriod>& last)
    {
        kernel.reset();
        for (int cycle = 0; cycle < 40; ++cycle)
            for (size_t i = 0; i < last.size(); ++i)
                last[i] = kernel.process (level * std::sin (juce::MathConstants<float>::twoPi * (float) i / (float) kPeriod), gain);
    };

    std::array<float, kPeriod> wave;
    run (1.0f, wave);
    float peak = 1.0e-3f;
    for (float v : wave)
        peak = juce::jmax (peak, std::abs (v));
    for (size_t i = 0; i < wave.size(); ++i)
        curve[i] = { std::sin (juce::MathConstants<float>::twoPi * (float) i / (float) kPeriod), wave[i] / peak };

    // The harmonics at the level of a normal track
    run (MathUtils::dbToGain (Constants::kReferenceDb + 3.0f), wave);
    float first = 1.0e-6f;
    for (int k = 1; k <= kHarmonics + 1; ++k)
    {
        double re = 0, im = 0;
        for (size_t i = 0; i < wave.size(); ++i)
        {
            const double a = juce::MathConstants<double>::twoPi * k * (double) i / kPeriod;
            re += wave[i] * std::cos (a);
            im += wave[i] * std::sin (a);
        }
        const auto level = (float) std::sqrt (re * re + im * im);
        if (k == 1)
            first = juce::jmax (first, level);
        else
            harmonics[(size_t) k - 2] = MathUtils::gainToDb (level / first + 1.0e-6f);
    }
}

void CurveView::paint (juce::Graphics& g)
{
    g.fillAll (ColourPalette::screen());
    const auto colour = ColourPalette::band (shown.band);
    auto area = getLocalBounds().toFloat().reduced (8.0f);
    auto bars = area.removeFromBottom (juce::jmin (84.0f, area.getHeight() * 0.36f));
    auto heading = [&g] (juce::Rectangle<float> r, const char* text)
    {
        g.setFont (pfs::Fonts::getBody (9.5f));
        g.setColour (ColourPalette::axisText());
        g.drawText (text, r, juce::Justification::topLeft, false);
    };

    // Curve
    const float side = juce::jmin (area.getWidth(), area.getHeight() - 6.0f);
    const auto box = juce::Rectangle<float> (side, side).withCentre ({ area.getCentreX(), area.getY() + side * 0.5f }).reduced (4.0f);
    g.setColour (ColourPalette::gridLine());
    g.drawRect (box, 1.0f);
    g.drawLine (box.getX(), box.getCentreY(), box.getRight(), box.getCentreY());
    g.drawLine (box.getCentreX(), box.getY(), box.getCentreX(), box.getBottom());
    const float dashes[] { 3.0f, 4.0f };
    g.setColour (ColourPalette::gridLineStrong().brighter (0.2f));
    g.drawDashedLine ({ box.getBottomLeft(), box.getTopRight() }, dashes, 2);
    juce::Path path;
    for (size_t i = 0; i < curve.size(); ++i)
    {
        const juce::Point<float> p (box.getCentreX() + curve[i].x * box.getWidth() * 0.47f, box.getCentreY() - curve[i].y * box.getHeight() * 0.45f);
        i == 0 ? path.startNewSubPath (p) : path.lineTo (p);
    }
    path.closeSubPath();
    g.setColour (colour.withAlpha (0.18f));
    g.strokePath (path, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved));
    g.setColour (colour.interpolatedWith (juce::Colours::white, 0.25f));
    g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
    heading (area.translated (0.0f, -4.0f), "Curve");

    // Harmonics: even ones warm, odd ones hard
    heading (bars, "Harmonics");
    auto legend = bars.withHeight (12.0f);
    auto entry = [&] (const char* text, float width, juce::Colour c)
    {
        auto r = legend.removeFromRight (width);
        g.setColour (c);
        g.fillEllipse (r.removeFromLeft (8.0f).withSizeKeepingCentre (5.0f, 5.0f));
        g.setColour (ColourPalette::axisText());
        g.drawText (text, r.withTrimmedLeft (2.0f), juce::Justification::centredLeft, false);
    };
    entry ("odd", 30.0f, ColourPalette::danger());
    entry ("even", 40.0f, ColourPalette::band (2));

    auto numbers = bars.removeFromBottom (11.0f);
    bars.removeFromTop (15.0f);
    const float step = bars.getWidth() / (float) kHarmonics;
    g.setFont (pfs::Fonts::getMono (8.5f));
    for (int i = 0; i < kHarmonics; ++i)
    {
        const float height = juce::jlimit (0.0f, 1.0f, (harmonics[(size_t) i] + 70.0f) / 70.0f) * bars.getHeight();
        const auto slot = juce::Rectangle<float> (bars.getX() + step * (float) i, bars.getY(), step, bars.getHeight()).reduced (step * 0.2f, 0.0f);
        g.setColour (ColourPalette::gridLine());
        g.fillRect (slot);
        g.setColour (i % 2 == 0 ? ColourPalette::band (2) : ColourPalette::danger());
        g.fillRect (slot.withTop (slot.getBottom() - height));
        g.setColour (ColourPalette::axisText());
        g.drawText (juce::String (i + 2), numbers.withX (slot.getX() - 6.0f).withWidth (slot.getWidth() + 12.0f), juce::Justification::centred, false);
    }
}

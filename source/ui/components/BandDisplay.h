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
#include "../../analyzer/SpectrumAnalyzer.h"

/**
 * The spectrum with the bands on top.
 *
 *   drag a band up or down     Drive            drag a line        move the crossover
 *   click the strip on top     split there      double-click       split there, too
 *   click a band               select it        right-click        everything else
 */
class BandDisplay : public juce::Component, public ModulationTarget
{
public:
    explicit BandDisplay (UiContext&);

    /** Once per frame. */
    void refresh();
    /** How hot a band runs, 0..1. */
    float getHeat (int band) const { return heat[(size_t) band]; }

    int getModulationTarget (juce::Point<int>) const override;
    juce::PopupMenu makeBandMenu (int band, float hz);
    juce::PopupMenu makeCrossoverMenu (int crossover);

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int kStrip = 18;           // on top, for splitting
    static constexpr int kTagHeight = 40;       // name and buttons of a band

private:
    enum class Part { none, strip, band, crossover, power, solo, mute, remove };
    struct Hit { Part part = Part::none; int index = -1; bool operator== (const Hit&) const = default; };
    Hit find (juce::Point<float>) const;
    juce::Rectangle<float> getArea (int band) const;
    juce::Rectangle<float> getButton (int band, Part) const;
    float getDriveY (float normalised) const;
    float getEdge (int crossover) const;        // in pixels
    float hzAt (float x) const;
    void toggle (int band, Params::BandSwitch);
    void setMouse (Hit, float x);
    void drawBand (juce::Graphics&, int band);

    UiContext& context;
    SpectrumAnalyzer input, output;
    std::array<float, Constants::kMaxBands> heat {};
    int numBands = 1;

    Hit hover;
    float mouseX = 0.0f;
    Hit dragged;
    juce::RangedAudioParameter* moving = nullptr;
    float startValue = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandDisplay)
};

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

/**
 * What the style of the selected band does to a wave: input against output,
 * and the harmonics it adds. Measured by running the real style on a sine.
 */
class CurveView : public juce::Component
{
public:
    explicit CurveView (UiContext&);
    void refresh();
    void paint (juce::Graphics&) override;

private:
    static constexpr int kPeriod = 256, kHarmonics = 10;
    void measure();

    UiContext& context;
    struct Setup
    {
        int style = -1, band = -1;
        float drive = 0, bias = 0;
        bool operator== (const Setup&) const = default;
    } shown;
    std::array<juce::Point<float>, kPeriod> curve {};
    std::array<float, kHarmonics> harmonics {};     // dB below the fundamental, from the second on
};

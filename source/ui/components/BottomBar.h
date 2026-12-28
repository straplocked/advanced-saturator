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

#include "Knob.h"

/** What concerns the whole plugin: levels, quality, channels. */
class BottomBar : public juce::Component
{
public:
    explicit BottomBar (UiContext&);
    void refresh();
    std::function<void (bool)> onShowModulation;
    void setModulationShown (bool shown) { modulation.setToggleState (shown, juce::dontSendNotification); }

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kHeight = 52;

private:
    Knob input, mix, output;
    ParamToggle autoGain { "Auto Gain" }, linearPhase { "Linear Phase" };
    juce::TextButton modulation { "Modulation" };
    ParamMenu quality, channels;
};

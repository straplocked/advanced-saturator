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
#include "StyleMenu.h"

/** All controls of the selected band. */
class BandPanel : public juce::Component
{
public:
    explicit BandPanel (UiContext&);
    void showBand();
    /** Once per frame, with how hot the band runs. */
    void refresh (float heat);
    Knob& getKnob (Params::BandControl c) { return *knobs[(size_t) c]; }

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kHeight = 214;

private:
    /** The big red button. */
    struct SlamButton : ParamToggle
    {
        SlamButton() : ParamToggle ("SLAM") {}
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };

    UiContext& context;
    StyleMenu style;
    std::array<std::unique_ptr<Knob>, Params::numBandControls> knobs;
    SlamButton slam;
    ParamToggle bump { "Bump" }, steep { "Steep" };
    struct Section { juce::String name; juce::Rectangle<int> area; };
    std::vector<Section> sections;
};

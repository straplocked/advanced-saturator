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
#include "../../dsp/SaturationStyles.h"

/** Picks the style of a band: its name, two arrows, and what it does. */
class StyleMenu : public juce::Component
{
public:
    explicit StyleMenu (UiContext&);
    void refresh();
    static juce::PopupMenu make (AdvancedSaturatorProcessor&, int band);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void step (int by);
    void showFamily (Family);
    juce::Rectangle<int> getBox() const { return getLocalBounds().removeFromTop (44); }

    UiContext& context;
    std::array<juce::TextButton, 7> families;               // jump to the first style of each
    juce::TextButton previous { juce::String::charToString (0x25C0) }, next { juce::String::charToString (0x25B6) };
    int shownStyle = -1, shownBand = -1;
};

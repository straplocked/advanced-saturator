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

#include "PluginProcessor.h"
#include "ui/LookAndFeel/AdvancedSaturatorLookAndFeel.h"
#include "ui/components/BandDisplay.h"
#include "ui/components/BandPanel.h"
#include "ui/components/BottomBar.h"
#include "ui/components/CurveView.h"
#include "ui/components/HeaderToolbar.h"
#include "ui/components/LevelMeter.h"
#include "ui/components/ModulationPanel.h"
#include "ui/components/PresetBrowserPanel.h"
#include "ui/help/HelpOverlay.h"

class AdvancedSaturatorEditor : public pfs::ScaledEditor,
                                public pfs::PresetDropTarget,
                                private juce::Timer
{
public:
    explicit AdvancedSaturatorEditor (AdvancedSaturatorProcessor&);
    ~AdvancedSaturatorEditor() override;

    bool keyPressed (const juce::KeyPress&) override;
    void showModulation (bool);

    // For tests
    UiContext& getContext()      { return context; }
    BandDisplay& getDisplay()    { return display; }
    BandPanel& getBandPanel()    { return bandPanel; }
    void refresh()               { timerCallback(); }

private:
    void paintContent (juce::Graphics&) override;
    void layoutContent() override;
    void timerCallback() override;

    AdvancedSaturatorProcessor& processor;
    AdvancedSaturatorLookAndFeel lookAndFeel;
    UiContext context;

    HeaderToolbar header;
    BandDisplay display;
    CurveView curve;
    LevelMeter inputMeter, outputMeter;
    BandPanel bandPanel;
    ModulationCable cable;
    ModulationPanel modulation;
    BottomBar bottom;
    PresetBrowserPanel presetBrowser;
    HelpOverlay help;
    bool sizeIsSaved = false;       // from the end of the constructor on

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdvancedSaturatorEditor)
};

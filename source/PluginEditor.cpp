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

#include "PluginEditor.h"

AdvancedSaturatorEditor::AdvancedSaturatorEditor (AdvancedSaturatorProcessor& p)
    : ScaledEditor (p), processor (p), context (p), header (p), display (context), curve (context),
      inputMeter (context, false), outputMeter (context, true), bandPanel (context), cable (context),
      modulation (context, cable), bottom (context), presetBrowser (p.getPresetManager())
{
    processor.editorOpened();
    setLookAndFeel (&lookAndFeel);

    for (auto* part : std::initializer_list<juce::Component*> { &header, &display, &curve, &inputMeter, &outputMeter, &bandPanel, &modulation, &bottom })
        content.addAndMakeVisible (part);
    content.addChildComponent (presetBrowser);
    content.addChildComponent (cable);
    content.addAndMakeVisible (help);

    context.onBandSelected = [this] { bandPanel.showBand(); };
    header.onPresetNameClicked = [this]
    {
        presetBrowser.setVisible (! presetBrowser.isVisible());
        layoutContent();
    };
    onPresetFiles = [this] (const juce::StringArray& files)
    {
        if (! presetBrowser.isVisible())
            header.onPresetNameClicked();
        presetBrowser.importFiles (files);
    };
    header.addViewItems = [this] (juce::PopupMenu& menu)
    {
        addViewItems (menu, { { "Small", Constants::kMinEditorWidth, Constants::kMinEditorHeight },
                              { "Medium", Constants::kDefaultEditorWidth, Constants::kDefaultEditorHeight },
                              { "Large", 1440, 880 } });
    };
    bottom.onShowModulation = [this] (bool show) { showModulation (show); };
    bottom.setModulationShown (processor.showModulation);
    modulation.setVisible (processor.showModulation);

    setWantsKeyboardFocus (true);
    setResizable (true, true);
    setContentLimits (Constants::kMinEditorWidth, Constants::kMinEditorHeight, Constants::kMaxEditorWidth, Constants::kMaxEditorHeight);
    const auto saved = processor.getEditorSize();
    setContentSize (saved.x > 0 ? saved.x : Constants::kDefaultEditorWidth, saved.y > 0 ? saved.y : Constants::kDefaultEditorHeight);
    sizeIsSaved = true;
    addAllPlugins (p.getTrackLink(), ColourPalette::clashColours(), header.getAllButton(), header, help);
    startTimerHz (Constants::kUITimerHz);
}

AdvancedSaturatorEditor::~AdvancedSaturatorEditor()
{
    stopTimer();
    processor.editorClosed();
    setLookAndFeel (nullptr);
}

void AdvancedSaturatorEditor::showModulation (bool show)
{
    processor.showModulation = show;
    modulation.setVisible (show);
    bottom.setModulationShown (show);
    layoutContent();
}

void AdvancedSaturatorEditor::paintContent (juce::Graphics& g) { g.fillAll (ColourPalette::background()); }

void AdvancedSaturatorEditor::layoutContent()
{
    if (sizeIsSaved)
        processor.setEditorSize (getChosenSize().x, getChosenSize().y);
    auto area = content.getLocalBounds();
    cable.setBounds (area);
    help.setBounds (area);

    header.setBounds (area.removeFromTop (40));
    bottom.setBounds (area.removeFromBottom (BottomBar::kHeight));
    if (modulation.isVisible())
        modulation.setBounds (area.removeFromBottom (ModulationPanel::kHeight));
    bandPanel.setBounds (area.removeFromBottom (BandPanel::kHeight));

    if (presetBrowser.isVisible())
    {
        // Over everything on the right, down to the bottom bar
        presetBrowser.setBounds (content.getLocalBounds().withTrimmedTop (40).withTrimmedBottom (BottomBar::kHeight).removeFromRight (370));
        presetBrowser.toFront (false);
    }
    auto right = area.removeFromRight (juce::jlimit (210, 330, area.getHeight() - 60) + 70);
    right.reduce (6, 6);
    outputMeter.setBounds (right.removeFromRight (26));
    right.removeFromRight (5);
    inputMeter.setBounds (right.removeFromRight (26));
    right.removeFromRight (5);
    curve.setBounds (right);
    display.setBounds (area);
    help.toFront (false);
}

void AdvancedSaturatorEditor::timerCallback()
{
    context.refresh();
    if (context.band >= processor.getNumBands())
        context.selectBand (processor.getNumBands() - 1);
    display.refresh();
    curve.refresh();
    bandPanel.refresh (display.getHeat (context.band));
    modulation.refresh();
    bottom.refresh();
    inputMeter.refresh();
    outputMeter.refresh();
    header.updateABText();
}

bool AdvancedSaturatorEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() && (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z'))
        return mods.isShiftDown() ? processor.getUndoManager().redo() : processor.getUndoManager().undo();
    if (key.getTextCharacter() == '[')
        processor.getPresetManager().previousPreset();
    else if (key.getTextCharacter() == ']')
        processor.getPresetManager().nextPreset();
    else if (key.getTextCharacter() >= '1' && key.getTextCharacter() <= '6' && ! mods.isAnyModifierKeyDown())
        context.selectBand (key.getTextCharacter() - '1');
    else
        return false;
    return true;
}

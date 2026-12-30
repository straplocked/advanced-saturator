/*
 * Advanced Saturator - open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "HeaderToolbar.h"
#include "../../PluginProcessor.h"
#include "../../parameters/ParameterIDs.h"
#include "../../midi/MIDILearnManager.h"
#include "UiContext.h"
#include <pfs_core/pfs_core.h>

HeaderToolbar::HeaderToolbar (AdvancedSaturatorProcessor& p)
    : processor (p),
      presetManager (p.getPresetManager())
{
    auto& apvts = processor.getAPVTS();

    auto setupIconButton = [this] (juce::TextButton& button, const juce::String& id)
    {
        button.setComponentID (id);
        button.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        button.setColour (juce::TextButton::textColourOffId, ColourPalette::textDim());
        addAndMakeVisible (button);
    };

    // Preset navigation
    setupIconButton (prevButton, "header.prevPreset");
    prevButton.onClick = [this] { presetManager.previousPreset(); };

    setupIconButton (nextButton, "header.nextPreset");
    nextButton.onClick = [this] { presetManager.nextPreset(); };

    presetNameButton.setComponentID ("header.presetName");
    presetNameButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    presetNameButton.setColour (juce::TextButton::textColourOffId, ColourPalette::textBright());
    presetNameButton.onClick = [this] { if (onPresetNameClicked) onPresetNameClicked(); };
    addAndMakeVisible (presetNameButton);

    setupIconButton (saveButton, "header.savePreset");
    saveButton.onClick = [this] { showSaveMenu(); };

    presetActions.onTitleChange ([this] (const juce::String& title) { presetNameButton.setButtonText (title); });

    // Undo / Redo
    setupIconButton (undoButton, "header.undo");
    undoButton.onClick = [this] { processor.getUndoManager().undo(); };

    setupIconButton (redoButton, "header.redo");
    redoButton.onClick = [this] { processor.getUndoManager().redo(); };

    // A/B comparison
    abButton.setComponentID ("header.abToggle");
    abButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    abButton.setColour (juce::TextButton::textColourOffId, ColourPalette::textBright());
    abButton.onClick = [this]
    {
        processor.toggleAB();
        updateABText();
    };
    addAndMakeVisible (abButton);

    copyABButton.setComponentID ("header.copyAB");
    copyABButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    copyABButton.setColour (juce::TextButton::textColourOffId, ColourPalette::textDim());
    copyABButton.onClick = [this] { processor.copyToOtherSlot(); };
    addAndMakeVisible (copyABButton);

    // Delta listen mode
    deltaButton.setComponentID ("header.delta");
    deltaButton.setClickingTogglesState (true);
    deltaButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    deltaButton.setColour (juce::TextButton::textColourOffId, ColourPalette::textDim());
    deltaButton.setColour (juce::TextButton::buttonOnColourId, ColourPalette::accent().withAlpha (0.25f));
    deltaButton.setColour (juce::TextButton::textColourOnId, ColourPalette::textBright());
    addAndMakeVisible (deltaButton);
    deltaAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, Params::kDelta, deltaButton);

    // MIDI Learn toggle
    midiLearnButton.setComponentID ("header.midiLearn");
    midiLearnButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    midiLearnButton.setColour (juce::TextButton::textColourOffId, ColourPalette::textDim());
    midiLearnButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0x40FF4444));
    midiLearnButton.onClick = [this]
    {
        auto& learnMgr = processor.getMIDILearnManager();
        juce::PopupMenu menu;
        menu.addSectionHeader ("Right-click a knob to learn a control for it");
        const auto mappings = learnMgr.getAllMappings();
        for (const auto& [cc, id] : mappings)
            if (auto* parameter = processor.getAPVTS().getParameter (id))
                menu.addItem ("Forget CC " + juce::String (cc) + ": " + parameter->getName (40), [&learnMgr, cc = cc] { learnMgr.removeCC (cc); });
        if (learnMgr.isLearning())
            menu.addItem ("Cancel learning", [&learnMgr] { learnMgr.stopLearning(); });
        menu.addSeparator();
        menu.addItem ("Forget all", ! mappings.empty(), false, [&learnMgr] { learnMgr.clearAll(); });
        showMenu (menu, midiLearnButton);
    };
    addAndMakeVisible (midiLearnButton);

    // Bypass and view
    auto setupToggle = [this] (juce::TextButton& button, const juce::String& id, juce::Colour onColour)
    {
        button.setComponentID (id);
        button.setClickingTogglesState (true);
        button.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        button.setColour (juce::TextButton::textColourOffId, ColourPalette::textDim());
        button.setColour (juce::TextButton::buttonOnColourId, onColour.withAlpha (0.35f));
        button.setColour (juce::TextButton::textColourOnId, ColourPalette::textBright());
        addAndMakeVisible (button);
    };
    setupToggle (bypassButton, "header.bypass", ColourPalette::danger());
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, Params::kBypass, bypassButton);
    setupIconButton (viewButton, "header.view");
    setupIconButton (allButton, "header.all");
    viewButton.onClick = [this]
    {
        juce::PopupMenu menu;
        if (addViewItems)
            addViewItems (menu);
        showMenu (menu, viewButton);
    };

    updateABText();
}

void HeaderToolbar::updateABText()
{
    abButton.setButtonText (processor.isStateA() ? "A" : "B");
    copyABButton.setButtonText (processor.isStateA() ? "A>B" : "B>A");
}

HeaderToolbar::~HeaderToolbar()
{
    deltaAttachment.reset();
}

void HeaderToolbar::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient grad (ColourPalette::panelTop(), 0, bounds.getY(),
                               ColourPalette::panelBottom(), 0, bounds.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRect (bounds);

    float bottomY = bounds.getBottom();
    g.setColour (ColourPalette::bevelLight());
    g.drawLine (0.0f, bottomY - 1.5f, bounds.getRight(), bottomY - 1.5f, 1.0f);
    g.setColour (ColourPalette::bevelDark());
    g.drawLine (0.0f, bottomY - 0.5f, bounds.getRight(), bottomY - 0.5f, 1.0f);

    // Title with drop shadow 
    g.setFont (pfs::Fonts::getTitle (17.5f));
    g.setColour (juce::Colour (0x40000000));
    g.drawText ("ADVANCED SATURATOR", 13, 1, 210, getHeight(), juce::Justification::centredLeft, true);
    g.setGradientFill ({ ColourPalette::heat (0.95f), 0.0f, bounds.getCentreY() - 8.0f, ColourPalette::accent(), 0.0f, bounds.getCentreY() + 8.0f, false });
    g.drawText ("ADVANCED SATURATOR", 12, 0, 210, getHeight(), juce::Justification::centredLeft, true);
}

void HeaderToolbar::resized()
{
    auto bounds = getLocalBounds().reduced (8, 4);

    int btnH = 22;
    int iconW = 36;

    // === Left side: title gap, then undo/redo, then A/B ===
    bounds.removeFromLeft (216); // title space

    auto undoArea = bounds.removeFromLeft (iconW);
    undoButton.setBounds (undoArea.withHeight (btnH).withCentre (undoArea.getCentre()));

    auto redoArea = bounds.removeFromLeft (iconW);
    redoButton.setBounds (redoArea.withHeight (btnH).withCentre (redoArea.getCentre()));

    bounds.removeFromLeft (6);

    auto abArea = bounds.removeFromLeft (22);
    abButton.setBounds (abArea.withHeight (btnH).withCentre (abArea.getCentre()));
    bounds.removeFromLeft (2);

    auto copyABArea = bounds.removeFromLeft (30);
    copyABButton.setBounds (copyABArea.withHeight (btnH).withCentre (copyABArea.getCentre()));

    bounds.removeFromLeft (8);

    // === Right side: View, All, MIDI, Delta, Bypass ===
    auto viewArea = bounds.removeFromRight (36);
    viewButton.setBounds (viewArea.withHeight (btnH).withCentre (viewArea.getCentre()));
    bounds.removeFromRight (4);
    auto allArea = bounds.removeFromRight (28);
    allButton.setBounds (allArea.withHeight (btnH).withCentre (allArea.getCentre()));
    bounds.removeFromRight (4);
    auto midiArea = bounds.removeFromRight (36);
    midiLearnButton.setBounds (midiArea.withHeight (btnH).withCentre (midiArea.getCentre()));
    bounds.removeFromRight (4);

    auto deltaArea = bounds.removeFromRight (40);
    deltaButton.setBounds (deltaArea.withHeight (btnH).withCentre (deltaArea.getCentre()));
    bounds.removeFromRight (4);

    auto bypassArea = bounds.removeFromRight (50);
    bypassButton.setBounds (bypassArea.withHeight (btnH).withCentre (bypassArea.getCentre()));
    bounds.removeFromRight (4);

    // === Center: preset navigation ===
    auto presetBounds = bounds;
    auto presetArea = presetBounds.withSizeKeepingCentre (
        juce::jmin (260, presetBounds.getWidth()), presetBounds.getHeight());

    auto prevBtnArea = presetArea.removeFromLeft (24);
    prevButton.setBounds (prevBtnArea.withHeight (btnH).withCentre (prevBtnArea.getCentre()));
    presetArea.removeFromLeft (4);

    auto saveBtnArea = presetArea.removeFromRight (38);
    saveButton.setBounds (saveBtnArea.withHeight (btnH).withCentre (saveBtnArea.getCentre()));
    presetArea.removeFromRight (4);

    auto nextBtnArea = presetArea.removeFromRight (24);
    nextButton.setBounds (nextBtnArea.withHeight (btnH).withCentre (nextBtnArea.getCentre()));
    presetArea.removeFromRight (4);

    presetNameButton.setBounds (presetArea.withHeight (btnH).withCentre (presetArea.getCentre()));
}

void HeaderToolbar::showSaveMenu()
{
    juce::PopupMenu menu;
    presetActions.addMenuItems (menu);
    menu.addSeparator();
    presetActions.addSettingsItems (menu);
    showMenu (menu, saveButton);
}

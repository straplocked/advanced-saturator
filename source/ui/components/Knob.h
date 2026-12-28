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

/**
 * A knob for one parameter, with its name and value.
 *
 *   drag / wheel    change (with Shift: finely)     double-click    type a value
 *   Cmd/Ctrl-click  back to the default             right-click     menu
 *   Alt-drag        how far the modulation moves it
 *
 * The blue arc shows where modulation can take it, the dot where it is now.
 */
class Knob : public juce::Slider, public ModulationTarget
{
public:
    enum class Look { normal, inlined, hero };

    Knob (UiContext&, const juce::String& title, Look = Look::normal);

    /** Can be called again to show the same control of another band. */
    void attach (const juce::String& parameterID);
    /** Once per frame: repaints if modulation moves the knob. */
    void refresh();
    void setArcColour (juce::Colour c) { colour = c; repaint(); }
    /** Glow in the middle, 0..1. */
    void setGlow (float);

    int getModulationTarget (juce::Point<int>) const override { return target; }
    juce::Rectangle<float> getDial() const;
    void typeValue();
    void resetToDefault();
    juce::PopupMenu makeMenu();

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { typeValue(); }

private:
    static constexpr float kStart = -2.4f, kEnd = 2.4f;     // angles, 0 is up
    void closeEditor();
    int mappedCC() const;
    int findSlot() const;

    UiContext& context;
    const juce::String title;
    const Look look;
    juce::Colour colour = ColourPalette::accent();
    float glow = 0.0f, shownLive = -1.0f;
    int target = -1;
    bool wasModulated = false;

    juce::RangedAudioParameter* parameter = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    std::unique_ptr<juce::TextEditor> editor;

    enum class Drag { none, value, depth } drag = Drag::none;
    juce::RangedAudioParameter* depth = nullptr;
    float depthStart = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Knob)
};

/** A button for an on/off parameter. */
class ParamToggle : public juce::TextButton
{
public:
    ParamToggle (const juce::String& name, juce::Colour on = ColourPalette::accent().withAlpha (0.55f))
    {
        setButtonText (name);
        setClickingTogglesState (true);
        setColour (buttonOnColourId, on);
    }
    void attach (juce::AudioProcessorValueTreeState& state, const juce::String& id)
    {
        attachment.reset();
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id, *this);
    }
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

/** A menu for a choice parameter. */
class ParamMenu : public juce::ComboBox
{
public:
    void attach (juce::AudioProcessorValueTreeState& state, const juce::String& id)
    {
        attachment.reset();
        clear (juce::dontSendNotification);
        addItemList (dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (id))->choices, 1);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, *this);
    }
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

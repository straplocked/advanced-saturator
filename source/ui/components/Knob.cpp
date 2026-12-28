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

#include "Knob.h"

namespace
{
    // Slider has uses of its own for Cmd and Alt while dragging
    juce::MouseEvent withoutModifiers (const juce::MouseEvent& e)
    {
        return { e.source, e.position, e.mods.withOnlyMouseButtons(), e.pressure, e.orientation, e.rotation, e.tiltX, e.tiltY,
                 e.eventComponent, e.originalComponent, e.eventTime, e.mouseDownPosition, e.mouseDownTime,
                 e.getNumberOfClicks(), e.mouseWasDraggedSinceMouseDown() };
    }
}

Knob::Knob (UiContext& c, const juce::String& name, Look l) : context (c), title (name), look (l)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setRotaryParameters (juce::MathConstants<float>::twoPi + kStart, juce::MathConstants<float>::twoPi + kEnd, true);
    setTitle (name);
}

void Knob::attach (const juce::String& id)
{
    auto& state = context.processor.getAPVTS();
    attachment.reset();
    parameter = state.getParameter (id);
    target = Params::findTarget (id);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, *this);
    setDoubleClickReturnValue (false, 0.0);     // the attachment turns it on
    shownLive = -1.0f;
    repaint();
}

void Knob::setGlow (float g)
{
    if (std::abs (g - glow) > 0.01f)
    {
        glow = g;
        repaint();
    }
}

int Knob::findSlot() const
{
    for (int i = Constants::kNumSlots; --i >= 0;)
        if (context.isUsed (i) && context.slots[(size_t) i].target == target)
            return i;
    return -1;
}

void Knob::refresh()
{
    const bool modulated = target >= 0 && findSlot() >= 0;
    const float live = modulated ? context.processor.getEngine().getLiveControl (target) : -1.0f;
    if (modulated != wasModulated || std::abs (live - shownLive) > 0.002f)
    {
        wasModulated = modulated;
        shownLive = live;
        repaint();
    }
}

juce::Rectangle<float> Knob::getDial() const
{
    auto area = getLocalBounds().toFloat();
    if (look == Look::inlined)
        area = area.removeFromLeft (area.getHeight());
    else
    {
        area.removeFromTop (14.0f);
        area.removeFromBottom (look == Look::hero ? 20.0f : 14.0f);
    }
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    return area.withSizeKeepingCentre (size, size).reduced (look == Look::hero ? 4.0f : 2.0f);
}

void Knob::paint (juce::Graphics& g)
{
    const auto dial = getDial();
    const auto centre = dial.getCentre();
    const float outer = dial.getWidth() * 0.5f, line = look == Look::hero ? 5.0f : 3.0f;
    const float value = (float) valueToProportionOfLength (getValue());
    auto angle = [] (float v) { return kStart + (kEnd - kStart) * juce::jlimit (0.0f, 1.0f, v); };
    auto arc = [&] (float from, float to, float radius, juce::Colour c, float width)
    {
        juce::Path p;
        p.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, juce::jmin (from, to), juce::jmax (from, to), true);
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    // Value: from zero for controls that go both ways
    const float track = outer - line * 1.6f;
    arc (kStart, kEnd, track, ColourPalette::gridLineStrong(), line);
    const float from = getMinimum() < 0.0 && getMaximum() > 0.0 ? angle ((float) valueToProportionOfLength (0.0)) : kStart;
    if (look == Look::hero)
    {
        // Heats up along the way
        const int pieces = 40;
        for (int i = 0; i < pieces; ++i)
        {
            const float a = (float) i / pieces, b = (float) (i + 1) / pieces;
            if (a < value)
                arc (angle (a), angle (juce::jmin (b, value)), track, ColourPalette::heat (0.25f + 0.75f * a), line);
        }
    }
    else if (std::abs (angle (value) - from) > 0.01f)
        arc (from, angle (value), track, isEnabled() ? colour : ColourPalette::axisText(), line);

    // Modulation
    if (target >= 0)
        for (int i = 0; i < Constants::kNumSlots; ++i)
            if (const auto& s = context.slots[(size_t) i]; context.isUsed (i) && s.target == target)
            {
                const bool oneSided = s.source == Params::follow1 || s.source == Params::follow2 || s.source == Params::envelope1
                                      || s.source == Params::envelope2 || s.source == Params::velocity || s.source == Params::modWheel
                                      || s.source == Params::aftertouch;
                arc (angle (oneSided ? value : value - std::abs (s.amount)), angle (value + (oneSided ? s.amount : std::abs (s.amount))),
                     outer - 0.5f, ColourPalette::modulation().withAlpha (0.8f), 1.6f);
            }

    // Body
    const float radius = track - line * 1.3f;
    const auto body = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre);
    g.setColour (ColourPalette::knobShadow());
    g.fillEllipse (body.translated (0.0f, radius * 0.08f + 1.0f));
    g.setGradientFill ({ ColourPalette::knobEdge(), centre.x - radius * 0.5f, body.getY(), ColourPalette::knobBackground().darker (0.4f), centre.x + radius * 0.4f, body.getBottom(), false });
    g.fillEllipse (body);
    const auto face = body.reduced (radius * 0.13f);
    g.setGradientFill ({ ColourPalette::knobBackground().brighter (0.10f), centre.x, face.getY(), ColourPalette::knobBackground().darker (0.25f), centre.x, face.getBottom(), false });
    g.fillEllipse (face);

    if (look == Look::hero)
    {
        // A window with a filament behind it
        const auto window = body.reduced (radius * 0.40f);
        const auto hot = ColourPalette::heat (0.12f + 0.88f * glow);
        juce::ColourGradient halo (hot.withAlpha (0.55f * glow), centre.x, centre.y, hot.withAlpha (0.0f), centre.x, centre.y - radius, true);
        g.setGradientFill (halo);
        g.fillEllipse (body);
        g.setColour (juce::Colour (0xff0a0605));
        g.fillEllipse (window);
        juce::ColourGradient inside (hot.withAlpha (0.15f + 0.7f * glow), centre.x, centre.y, hot.withAlpha (0.0f), centre.x, window.getY(), true);
        g.setGradientFill (inside);
        g.fillEllipse (window);
        juce::Path coil;
        const float width = window.getWidth() * 0.27f, height = window.getHeight() * 0.13f;
        for (int i = 0; i <= 60; ++i)
        {
            const float t = (float) i / 60.0f;
            const juce::Point<float> p (centre.x + (t * 2.0f - 1.0f) * width, centre.y - std::sin (t * juce::MathConstants<float>::twoPi * 4.0f) * height);
            i == 0 ? coil.startNewSubPath (p) : coil.lineTo (p);
        }
        coil.lineTo (centre.x + width, window.getBottom() - 6.0f);
        coil.startNewSubPath (centre.x - width, centre.y);
        coil.lineTo (centre.x - width, window.getBottom() - 6.0f);
        g.setColour (hot.withAlpha (0.25f + 0.2f * glow));
        g.strokePath (coil, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved));
        g.setColour (ColourPalette::heat (0.2f + 0.8f * glow));
        g.strokePath (coil, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillEllipse (window.withTrimmedBottom (window.getHeight() * 0.55f).reduced (window.getWidth() * 0.16f, 2.0f));
        g.setColour (ColourPalette::knobEdge().brighter (0.25f));
        g.drawEllipse (window, 1.2f);
    }

    // Pointer
    const auto direction = juce::Point<float> (std::sin (angle (value)), -std::cos (angle (value)));
    g.setColour (isMouseOverOrDragging() ? juce::Colours::white : ColourPalette::textBright());
    g.drawLine ({ centre + direction * radius * (look == Look::hero ? 0.72f : 0.45f), centre + direction * radius * 0.94f }, look == Look::hero ? 3.0f : 2.2f);

    if (shownLive >= 0.0f)
    {
        const float a = angle (shownLive);
        const auto dot = centre + juce::Point<float> (std::sin (a), -std::cos (a)) * (outer - 0.5f);
        g.setColour (ColourPalette::modulation());
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (dot));
    }

    // Text
    const auto text = getTextFromValue (getValue());
    auto area = getLocalBounds();
    if (look == Look::inlined)
    {
        area.removeFromLeft (area.getHeight() + 4);
        area = area.withSizeKeepingCentre (area.getWidth(), 28);
        g.setFont (pfs::Fonts::getBody (10.0f));
        g.setColour (ColourPalette::textDim());
        g.drawText (title, area.removeFromTop (14), juce::Justification::centredLeft);
        g.setFont (pfs::Fonts::getMono (10.5f));
        g.setColour (ColourPalette::textBright());
        g.drawText (text, area, juce::Justification::centredLeft);
        return;
    }
    const bool hero = look == Look::hero;
    g.setFont (hero ? pfs::Fonts::getBold (12.0f) : pfs::Fonts::getBody (10.0f));
    g.setColour (hero ? ColourPalette::textBright() : ColourPalette::textDim());
    g.drawFittedText (title, area.removeFromTop (14), juce::Justification::centred, 1, 0.8f);
    g.setFont (pfs::Fonts::getMono (hero ? 13.0f : 10.0f));
    g.setColour (hero ? ColourPalette::textBright() : ColourPalette::axisText());
    g.drawFittedText (text, area.removeFromBottom (hero ? 20 : 14), juce::Justification::centred, 1, 0.75f);
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    if (e.mods.isPopupMenu())
    {
        showMenu (makeMenu(), *this);
        return;
    }
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        resetToDefault();
        return;
    }
    if (const int slot = findSlot(); e.mods.isAltDown() && slot >= 0)
    {
        depth = context.processor.getAPVTS().getParameter (Params::slot (slot, "amount"));
        depthStart = depth->getValue();
        depth->beginChangeGesture();
        drag = Drag::depth;
        return;
    }
    drag = Drag::value;
    setMouseDragSensitivity (e.mods.isShiftDown() ? 1500 : 250);
    juce::Slider::mouseDown (withoutModifiers (e));
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::value)
        juce::Slider::mouseDrag (withoutModifiers (e));
    else if (drag == Drag::depth)
    {
        depth->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, depthStart + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 500.0f));
        context.refresh();
        repaint();
    }
}

void Knob::mouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::value)
        juce::Slider::mouseUp (withoutModifiers (e));
    else if (drag == Drag::depth)
        depth->endChangeGesture();
    drag = Drag::none;
}

void Knob::resetToDefault()
{
    if (parameter == nullptr)
        return;
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (parameter->getDefaultValue());
    parameter->endChangeGesture();
}

void Knob::typeValue()
{
    editor = std::make_unique<juce::TextEditor>();
    editor->setFont (pfs::Fonts::getMono (12.0f));
    editor->setJustification (juce::Justification::centred);
    editor->setColour (juce::TextEditor::backgroundColourId, ColourPalette::background());
    editor->setColour (juce::TextEditor::textColourId, ColourPalette::textBright());
    editor->setColour (juce::TextEditor::outlineColourId, ColourPalette::accent());
    editor->setColour (juce::TextEditor::focusedOutlineColourId, ColourPalette::accent());
    editor->setText (getTextFromValue (getValue()), false);
    editor->onReturnKey = [this]
    {
        const auto text = editor->getText().trim();
        if (text.isNotEmpty() && parameter != nullptr)
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) getValueFromText (text)));
            parameter->endChangeGesture();
        }
        closeEditor();
    };
    editor->onEscapeKey = [this] { closeEditor(); };
    editor->onFocusLost = [this] { closeEditor(); };
    addAndMakeVisible (*editor);
    editor->setBounds (getLocalBounds().withSizeKeepingCentre (juce::jmin (84, getWidth()), 22));
    editor->selectAll();
    editor->grabKeyboardFocus();
}

void Knob::closeEditor()
{
    if (editor == nullptr)
        return;
    // The editor may be calling us: let it finish first
    editor->onFocusLost = nullptr;
    juce::MessageManager::callAsync ([old = std::shared_ptr<juce::TextEditor> (std::move (editor))]
    {
        if (auto* parent = old->getParentComponent())
            parent->removeChildComponent (old.get());
    });
}

int Knob::mappedCC() const
{
    for (const auto& [cc, id] : context.processor.getMIDILearnManager().getAllMappings())
        if (id == parameter->getParameterID())
            return cc;
    return -1;
}

juce::PopupMenu Knob::makeMenu()
{
    juce::PopupMenu menu;
    if (parameter == nullptr)
        return menu;
    auto& learn = context.processor.getMIDILearnManager();
    const auto id = parameter->getParameterID();
    menu.addSectionHeader (parameter->getName (40));
    menu.addItem ("Type a value", [this] { typeValue(); });
    menu.addItem ("Reset to default", [this] { resetToDefault(); });
    if (target >= 0)
    {
        menu.addSeparator();
        context.addModulationItems (menu, target);
    }
    menu.addSeparator();
    if (learn.getLearningParamID() == id)
        menu.addItem ("Cancel MIDI learn", [&learn] { learn.stopLearning(); });
    else
        menu.addItem ("MIDI learn: move a control next", [&learn, id] { learn.startLearning (id); });
    if (const int cc = mappedCC(); cc >= 0)
        menu.addItem ("Forget MIDI CC " + juce::String (cc), [&learn, cc] { learn.removeCC (cc); });
    return menu;
}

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

#include "ModulationPanel.h"

//==============================================================================
int ModulationCable::find (juce::Point<int> position)
{
    auto* window = getParentComponent();
    for (auto* c = window->getComponentAt (position); c != nullptr && c != window; c = c->getParentComponent())
        if (auto* t = dynamic_cast<ModulationTarget*> (c))
        {
            const auto local = c->getLocalPoint (window, position);
            const int found = t->getModulationTarget (local);
            if (found >= 0)
            {
                targetArea = window->getLocalArea (c, c->getLocalBounds());
                if (targetArea.getWidth() > 250)     // in the display: around the mouse
                    targetArea = juce::Rectangle<int> (90, 40).withCentre (position);
                return found;
            }
        }
    return -1;
}

void ModulationCable::start (int s, juce::Point<int> p)
{
    source = s;
    from = to = getLocalPoint (nullptr, p);
    setVisible (true);
    toFront (false);
}

void ModulationCable::move (juce::Point<int> p)
{
    to = getLocalPoint (nullptr, p);
    target = find (to);
    repaint();
}

void ModulationCable::finish (juce::Point<int> p)
{
    move (p);
    setVisible (false);
    if (target >= 0)
        context.connect (source, target);
    target = -1;
}

void ModulationCable::paint (juce::Graphics& g)
{
    const auto a = from.toFloat(), b = to.toFloat();
    juce::Path path;
    path.startNewSubPath (a);
    const float sag = 30.0f + a.getDistanceFrom (b) * 0.15f;
    path.cubicTo (a.x, a.y + sag, b.x, b.y + sag, b.x, b.y);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.strokePath (path, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (ColourPalette::modulation().withAlpha (0.3f));
    g.strokePath (path, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (ColourPalette::modulation());
    g.strokePath (path, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (b));

    if (target >= 0)
    {
        g.setColour (ColourPalette::modulation().withAlpha (0.12f));
        g.fillRoundedRectangle (targetArea.toFloat(), 6.0f);
        g.setColour (ColourPalette::modulation());
        g.drawRoundedRectangle (targetArea.toFloat(), 6.0f, 1.5f);
    }
    const auto text = Params::sourceNames()[source] + (target >= 0 ? " to " + Params::targetName (target) : juce::String (": drop it on a knob"));
    auto box = juce::Rectangle<int> (210, 20).withCentre (to.translated (0, -24)).constrainedWithin (getLocalBounds()).toFloat();
    g.setColour (ColourPalette::background().withAlpha (0.92f));
    g.fillRoundedRectangle (box, 4.0f);
    g.setFont (pfs::Fonts::getBody (11.0f));
    g.setColour (ColourPalette::textBright());
    g.drawText (text, box, juce::Justification::centred, false);
}

//==============================================================================
ModulationPanel::Handle::Handle (ModulationPanel& o, int s, const juce::String& n) : source (s), owner (o), name (n)
{
    setComponentID ("mod.source");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void ModulationPanel::Handle::refresh()
{
    const float now = owner.context.processor.getEngine().getSourceValue (source);
    int uses = 0;
    for (int i = 0; i < Constants::kNumSlots; ++i)
        uses += owner.context.isUsed (i) && owner.context.slots[(size_t) i].source == source ? 1 : 0;
    if (std::abs (now - shown) > 0.004f || uses != count)
    {
        shown = now;
        count = uses;
        repaint();
    }
}

void ModulationPanel::Handle::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool active = owner.selected == source, over = isMouseOver();
    const auto blue = ColourPalette::modulation();
    g.setColour (active ? blue.withAlpha (0.22f) : ColourPalette::knobBackground().withAlpha (over ? 1.0f : 0.7f));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (active ? blue : over ? blue.withAlpha (0.6f) : ColourPalette::gridLineStrong());
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    // Grip
    g.setColour (blue.withAlpha (count > 0 || over ? 1.0f : 0.5f));
    for (int i = 0; i < 6; ++i)
        g.fillEllipse (r.getX() + 5.0f + (float) (i % 2) * 4.0f, r.getCentreY() - 8.0f + (float) (i / 2) * 4.0f, 2.0f, 2.0f);
    g.setFont (pfs::Fonts::getBody (10.5f));
    g.setColour (active || over ? juce::Colours::white : ColourPalette::textDim());
    g.drawFittedText (name, r.withTrimmedLeft (16.0f).withTrimmedBottom (7.0f).withTrimmedRight (3.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);

    // Level, from the middle for sources that go both ways
    auto bar = r.reduced (5.0f, 0.0f).removeFromBottom (6.0f).withHeight (2.5f);
    g.setColour (ColourPalette::background());
    g.fillRect (bar);
    g.setColour (blue);
    const bool twoSided = source <= Params::lfo4 || source == Params::padX || source == Params::padY || source == Params::pitchBend || source == Params::keyTrack;
    const float zero = twoSided ? bar.getCentreX() : bar.getX();
    const float end = juce::jlimit (bar.getX(), bar.getRight(), zero + shown * bar.getWidth() * (twoSided ? 0.5f : 1.0f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (zero, end), bar.getY(), juce::jmax (zero, end), bar.getBottom()));
}

void ModulationPanel::Handle::mouseDown (const juce::MouseEvent&)
{
    dragging = false;
    owner.select (source);
}

void ModulationPanel::Handle::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging && e.mouseWasDraggedSinceMouseDown())
    {
        dragging = true;
        owner.cable.start (source, localPointToGlobal (getLocalBounds().getCentre()));
    }
    if (dragging)
        owner.cable.move (e.getScreenPosition());
}

void ModulationPanel::Handle::mouseUp (const juce::MouseEvent& e)
{
    if (dragging)
        owner.cable.finish (e.getScreenPosition());
    dragging = false;
}

//==============================================================================
void ModulationPanel::LfoView::paint (juce::Graphics& g)
{
    using namespace Params;
    auto& p = context.processor;
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (ColourPalette::screen());
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (ColourPalette::gridLineStrong());
    g.drawHorizontalLine (juce::roundToInt (r.getCentreY()), r.getX(), r.getRight());

    Settings::Lfo lfo;
    lfo.shape = juce::roundToInt (p.get (Params::lfo (index, "shape")));
    for (int s = 0; s < Constants::kNumLfoSteps; ++s)
        lfo.steps[(size_t) s] = p.get (lfoStep (index, s));
    auto y = [&] (float v) { return r.getCentreY() - v * (r.getHeight() * 0.5f - 5.0f); };
    const auto blue = ColourPalette::modulation();
    const float phase = p.getEngine().getLfoPhase (index);

    if (isSteps())
        for (int s = 0; s < Constants::kNumLfoSteps; ++s)
        {
            const float width = r.getWidth() / Constants::kNumLfoSteps, top = y (juce::jmax (0.0f, lfo.steps[(size_t) s])), bottom = y (juce::jmin (0.0f, lfo.steps[(size_t) s]));
            const bool current = (int) (phase * Constants::kNumLfoSteps) == s;
            g.setColour (blue.withAlpha (current ? 0.85f : 0.4f));
            g.fillRect (r.getX() + width * (float) s + 1.5f, top - 1.0f, width - 3.0f, bottom - top + 2.0f);
        }
    else
    {
        // The random shapes never repeat: show a few turns
        const int turns = lfo.shape == 5 || lfo.shape == 6 ? 6 : 1;
        juce::Path wave;
        const int points = 160;
        for (int i = 0; i <= points; ++i)
        {
            const double t = (double) i / points * turns * 0.99999;
            const juce::Point<float> point (r.getX() + r.getWidth() * (float) i / (float) points, y (Modulation::lfoShape (lfo, t - std::floor (t), (int) t, index)));
            i == 0 ? wave.startNewSubPath (point) : wave.lineTo (point);
        }
        g.setColour (blue.withAlpha (0.8f));
        g.strokePath (wave, juce::PathStrokeType (1.6f));
        if (turns == 1)
        {
            g.setColour (juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ r.getX() + phase * r.getWidth(), y (Modulation::lfoShape (lfo, phase, 0, index)) }));
        }
    }
    g.setColour (ColourPalette::gridLineStrong());
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void ModulationPanel::LfoView::draw (const juce::MouseEvent& e)
{
    if (! isSteps())
        return;
    const int step = juce::jlimit (0, Constants::kNumLfoSteps - 1, (int) (e.position.x * Constants::kNumLfoSteps / (float) getWidth()));
    float value = juce::jlimit (-1.0f, 1.0f, (0.5f * (float) getHeight() - e.position.y) / (0.5f * (float) getHeight() - 6.0f));
    if (std::abs (value) < 0.05f || e.mods.isCommandDown())
        value = 0.0f;
    juce::ParameterAttachment (*context.processor.getAPVTS().getParameter (Params::lfoStep (index, step)), [] (float) {}).setValueAsCompleteGesture (value);
    repaint();
}

//==============================================================================
void ModulationPanel::Pad::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (ColourPalette::screen());
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (ColourPalette::gridLineStrong());
    g.drawHorizontalLine (juce::roundToInt (r.getCentreY()), r.getX(), r.getRight());
    g.drawVerticalLine (juce::roundToInt (r.getCentreX()), r.getY(), r.getBottom());
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    const auto inner = r.reduced (7.0f);
    const juce::Point<float> p (inner.getCentreX() + context.processor.get (Params::kPadX.id) * inner.getWidth() * 0.5f,
                                inner.getCentreY() - context.processor.get (Params::kPadY.id) * inner.getHeight() * 0.5f);
    g.setColour (ColourPalette::modulation().withAlpha (0.25f));
    g.fillEllipse (juce::Rectangle<float> (18.0f, 18.0f).withCentre (p));
    g.setColour (ColourPalette::modulation());
    g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (p));
}

void ModulationPanel::Pad::moveTo (juce::Point<float> p)
{
    auto& state = context.processor.getAPVTS();
    const auto inner = getLocalBounds().toFloat().reduced (8.0f);
    state.getParameter (Params::kPadX.id)->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (p.x - inner.getX()) / inner.getWidth()));
    state.getParameter (Params::kPadY.id)->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (inner.getBottom() - p.y) / inner.getHeight()));
    repaint();
}

void ModulationPanel::Pad::mouseDown (const juce::MouseEvent& e)
{
    for (auto* id : { Params::kPadX.id, Params::kPadY.id })
        context.processor.getAPVTS().getParameter (id)->beginChangeGesture();
    moveTo (e.position);
}
void ModulationPanel::Pad::mouseDrag (const juce::MouseEvent& e) { moveTo (e.position); }
void ModulationPanel::Pad::mouseUp (const juce::MouseEvent&)
{
    for (auto* id : { Params::kPadX.id, Params::kPadY.id })
        context.processor.getAPVTS().getParameter (id)->endChangeGesture();
}
void ModulationPanel::Pad::mouseDoubleClick (const juce::MouseEvent&) { moveTo (getLocalBounds().toFloat().getCentre()); }

//==============================================================================
ModulationPanel::Row::Row (UiContext& c, int s) : slot (s), context (c)
{
    amount.setSliderStyle (juce::Slider::LinearBar);
    amount.setColour (juce::Slider::trackColourId, ColourPalette::modulation().withAlpha (0.35f));
    amount.setColour (juce::Slider::textBoxTextColourId, ColourPalette::textBright());
    amount.setColour (juce::Slider::textBoxOutlineColourId, ColourPalette::gridLineStrong());
    amount.setComponentID ("mod.amount");
    addAndMakeVisible (amount);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (c.processor.getAPVTS(), Params::slot (slot, "amount"), amount);
    remove.setComponentID ("mod.remove");
    remove.onClick = [this] { context.processor.disconnect (slot); };
    addAndMakeVisible (remove);
}

void ModulationPanel::Row::refresh()
{
    const auto& now = context.slots[(size_t) slot];
    if (now.source != shownSource || now.target != shownTarget)
    {
        shownSource = now.source;
        shownTarget = now.target;
        repaint();
    }
}

void ModulationPanel::Row::paint (juce::Graphics& g)
{
    if (shownTarget < 0)
        return;
    auto r = getLocalBounds().withTrimmedRight (amount.getWidth() + remove.getWidth() + 8).reduced (4, 0);
    g.setFont (pfs::Fonts::getBody (10.5f));
    g.setColour (ColourPalette::modulation());
    g.drawFittedText (Params::sourceNames()[shownSource], r.removeFromLeft (64), juce::Justification::centredLeft, 1, 0.8f);
    if (shownTarget < Params::kFirstCrossover)
    {
        g.setColour (ColourPalette::band (shownTarget / Params::numBandControls));
        g.fillEllipse (r.removeFromLeft (10).toFloat().withSizeKeepingCentre (6.0f, 6.0f));
    }
    g.setColour (ColourPalette::textBright());
    g.drawFittedText (Params::targetName (shownTarget), r, juce::Justification::centredLeft, 1, 0.75f);
}

void ModulationPanel::Row::resized()
{
    auto r = getLocalBounds().reduced (0, 1);
    remove.setBounds (r.removeFromRight (20));
    r.removeFromRight (4);
    amount.setBounds (r.removeFromRight (74));
}

//==============================================================================
ModulationPanel::ModulationPanel (UiContext& c, ModulationCable& theCable) : context (c), cable (theCable), wave (c), pad (c)
{
    const auto names = Params::sourceNames();
    for (int s = 1; s < Params::numSources; ++s)
    {
        handles.push_back (std::make_unique<Handle> (*this, s, names[s]));
        addAndMakeVisible (*handles.back());
    }
    for (auto* child : std::initializer_list<juce::Component*> { &wave, &pad, &menuA, &menuB, &toggleA, &toggleB })
        addChildComponent (child);
    menuA.setComponentID ("mod.menu");
    menuB.setComponentID ("mod.division");

    for (int i = 0; i < Constants::kNumSlots; ++i)
    {
        rows.push_back (std::make_unique<Row> (context, i));
        rowHolder.addChildComponent (*rows.back());
    }
    list.setViewedComponent (&rowHolder, false);
    list.setScrollBarsShown (true, false);
    list.setScrollBarThickness (6);
    addAndMakeVisible (list);
    select (Params::lfo1);
}

void ModulationPanel::select (int source)
{
    if (source == selected && ! knobs.empty())
        return;
    selected = source;
    auto& state = context.processor.getAPVTS();
    for (auto* child : std::initializer_list<juce::Component*> { &wave, &pad, &menuA, &menuB, &toggleA, &toggleB })
        child->setVisible (false);
    knobs.clear();
    auto addKnob = [&] (const juce::String& id, const char* name, const char* help)
    {
        knobs.push_back (std::make_unique<Knob> (context, name));
        knobs.back()->setArcColour (ColourPalette::modulation());
        knobs.back()->setComponentID (help);
        knobs.back()->attach (id);
        addAndMakeVisible (*knobs.back());
    };
    auto useToggle = [&] (ParamToggle& t, const juce::String& id, const char* text, const char* help)
    {
        t.setButtonText (text);
        t.setColour (juce::TextButton::buttonOnColourId, ColourPalette::modulation().withAlpha (0.45f));
        t.setComponentID (help);
        t.attach (state, id);
        t.setVisible (true);
    };

    if (source <= Params::lfo4)
    {
        const int i = source - Params::lfo1;
        wave.show (i);
        wave.setVisible (true);
        menuA.attach (state, Params::lfo (i, "shape"));
        menuA.setVisible (true);
        menuB.attach (state, Params::lfo (i, "div"));
        useToggle (toggleA, Params::lfo (i, "sync"), "Sync", "mod.sync");
        useToggle (toggleB, Params::lfo (i, "retrig"), "Notes", "mod.retrigger");
        addKnob (Params::lfo (i, "rate"), "Rate", "mod.rate");
        addKnob (Params::lfo (i, "phase"), "Phase", "mod.phase");
        addKnob (Params::lfo (i, "smooth"), "Smooth", "mod.smooth");
    }
    else if (source <= Params::follow2)
    {
        const int i = source - Params::follow1;
        menuA.attach (state, Params::follower (i, "input"));
        menuA.setVisible (true);
        useToggle (toggleA, Params::follower (i, "transient"), "Transients", "mod.transients");
        for (const auto* spec : { &Params::kFollowGain, &Params::kFollowAttack, &Params::kFollowRelease })
            addKnob (Params::follower (i, spec->id), spec->name, "mod.follower");
    }
    else if (source <= Params::envelope2)
    {
        const int i = source - Params::envelope1;
        menuA.attach (state, Params::envelope (i, "trigger"));
        menuA.setVisible (true);
        for (const auto* spec : { &Params::kEnvThreshold, &Params::kEnvAttack, &Params::kEnvDecay, &Params::kEnvSustain, &Params::kEnvRelease })
            addKnob (Params::envelope (i, spec->id), spec->name, "mod.envelope");
    }
    else if (source <= Params::padY)
    {
        pad.setVisible (true);
        addKnob (Params::kPadX.id, "X", "mod.pad");
        addKnob (Params::kPadY.id, "Y", "mod.pad");
    }
    layoutEditor();
    repaint();
}

void ModulationPanel::refresh()
{
    if (! isVisible())
        return;
    for (auto& h : handles)
        h->refresh();
    for (auto& k : knobs)
        k->refresh();
    if (wave.isVisible())
    {
        wave.repaint();
        const bool now = toggleA.getToggleState();
        if (now != synced)
            layoutEditor();
    }
    if (pad.isVisible())
        pad.repaint();

    bool changed = false;
    for (int i = 0; i < Constants::kNumSlots; ++i)
    {
        changed = changed || shownRows[(size_t) i] != context.isUsed (i);
        shownRows[(size_t) i] = context.isUsed (i);
        rows[(size_t) i]->refresh();
    }
    if (changed)
        layoutRows();
}

juce::Rectangle<int> ModulationPanel::getEditorArea() const
{
    auto area = getLocalBounds().reduced (8, 6);
    area.removeFromLeft (juce::roundToInt ((float) getWidth() * 0.335f));
    area.removeFromRight (juce::roundToInt ((float) getWidth() * 0.29f));
    return area.reduced (8, 0);
}

void ModulationPanel::layoutEditor()
{
    auto area = getEditorArea();
    area.removeFromTop (16);
    if (wave.isVisible())
    {
        synced = toggleA.getToggleState();
        auto left = area.removeFromLeft (area.getWidth() * 45 / 100);
        auto line = left.removeFromBottom (24);
        menuA.setBounds (line.withTrimmedTop (3));
        wave.setBounds (left);
        area.removeFromLeft (8);
        auto buttons = area.removeFromBottom (24).withTrimmedTop (3);
        toggleA.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2 - 2));
        toggleB.setBounds (buttons.withTrimmedLeft (4));
        const int w = area.getWidth() / 3;
        // In sync, a menu takes the place of the Rate knob
        knobs[0]->setVisible (! synced);
        menuB.setVisible (synced);
        auto first = area.removeFromLeft (w);
        knobs[0]->setBounds (first);
        menuB.setBounds (first.withSizeKeepingCentre (w - 4, 22));
        knobs[1]->setBounds (area.removeFromLeft (w));
        knobs[2]->setBounds (area);
        return;
    }
    if (pad.isVisible())
    {
        pad.setBounds (area.removeFromLeft (area.getWidth() * 60 / 100));
        area.removeFromLeft (8);
    }
    if (menuA.isVisible())
    {
        auto line = area.removeFromTop (24).withTrimmedBottom (2);
        menuA.setBounds (line.removeFromLeft (120));
        toggleA.setBounds (line.withTrimmedLeft (6).withWidth (84));
    }
    if (! knobs.empty())
    {
        area = area.withSizeKeepingCentre (area.getWidth(), juce::jmin (84, area.getHeight()));
        const int w = juce::jmin (90, area.getWidth() / (int) knobs.size());
        area = area.withSizeKeepingCentre (w * (int) knobs.size(), area.getHeight());
        for (auto& k : knobs)
            k->setBounds (area.removeFromLeft (w));
    }
}

void ModulationPanel::layoutRows()
{
    int y = 0;
    const int w = list.getWidth() - 8;
    for (int i = 0; i < Constants::kNumSlots; ++i)
    {
        rows[(size_t) i]->setVisible (shownRows[(size_t) i]);
        if (shownRows[(size_t) i])
        {
            rows[(size_t) i]->setBounds (0, y, w, 22);
            y += 22;
        }
    }
    rowHolder.setSize (w, y);
    repaint();
}

void ModulationPanel::resized()
{
    auto area = getLocalBounds().reduced (8, 6);
    auto left = area.removeFromLeft (juce::roundToInt ((float) getWidth() * 0.335f));
    left.removeFromTop (16);
    const int columns = 4, lines = 4;
    const int w = left.getWidth() / columns, h = left.getHeight() / lines;
    // LFOs in one row; followers and envelopes; pad and velocity ...; the rest
    for (size_t i = 0; i < handles.size(); ++i)
        handles[i]->setBounds (left.getX() + (int) (i % columns) * w, left.getY() + (int) (i / columns) * h, w - 2, h - 1);

    auto right = getLocalBounds().reduced (8, 6);
    right = right.removeFromRight (juce::roundToInt ((float) getWidth() * 0.29f));
    right.removeFromTop (16);
    list.setBounds (right);
    layoutEditor();
    layoutRows();
}

void ModulationPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds();
    g.setColour (ColourPalette::controlBar());
    g.fillRect (bounds);
    g.setColour (ColourPalette::gridLineStrong());
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());

    auto heading = [&g] (juce::Rectangle<int> r, const juce::String& text)
    {
        g.setFont (pfs::Fonts::getBold (9.5f));
        g.setColour (ColourPalette::axisText());
        g.drawText (text, r.withHeight (14), juce::Justification::centredLeft, false);
    };
    heading (bounds.reduced (10, 5), "Modulation: drag a source onto any knob");
    const auto editor = getEditorArea();
    const auto name = Params::sourceNames()[selected];
    heading (editor.translated (0, -1), selected >= Params::velocity ? name : name + " settings");
    if (selected >= Params::velocity)
    {
        g.setFont (pfs::Fonts::getBody (11.0f));
        g.setColour (ColourPalette::textDim());
        g.drawFittedText ("Comes from the MIDI that your host sends to this plugin. Nothing to set here: drag it onto a knob.",
                          editor.withTrimmedTop (24).reduced (16, 0), juce::Justification::centredTop, 3, 1.0f);
    }
    heading (list.getBounds().translated (4, -17), "Connections" + (context.numSlots > 0 ? "  " + juce::String (context.numSlots) + " of 16" : juce::String()));
    if (context.numSlots == 0)
    {
        g.setFont (pfs::Fonts::getBody (10.5f));
        g.setColour (ColourPalette::axisText());
        g.drawFittedText ("Nothing connected yet", list.getBounds().withTrimmedTop (20).withHeight (20), juce::Justification::centred, 1, 1.0f);
    }
}

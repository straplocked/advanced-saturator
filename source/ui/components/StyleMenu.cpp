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

#include "StyleMenu.h"
#include "../../dsp/SaturationStyles.h"

StyleMenu::StyleMenu (UiContext& c) : context (c)
{
    setComponentID ("band.style");
    for (auto* b : { &previous, &next })
        addAndMakeVisible (*b);
    previous.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    static constexpr const char* names[] { "Desk", "Tube", "Tape", "Iron", "Amp", "Clip", "FX" };
    for (size_t f = 0; f < families.size(); ++f)
    {
        families[f].setButtonText (names[f]);
        families[f].setComponentID ("band.family");
        families[f].onClick = [this, f] { showFamily ((Family) f); };
        addAndMakeVisible (families[f]);
    }
}

void StyleMenu::refresh()
{
    const int style = juce::roundToInt (context.processor.get (Params::band (context.band, Params::kStyle)));
    if (style != shownStyle || shownBand != context.band)
    {
        shownStyle = style;
        shownBand = context.band;
        for (size_t f = 0; f < families.size(); ++f)
        {
            families[f].setColour (juce::TextButton::buttonOnColourId, ColourPalette::band (shownBand).withAlpha (0.45f));
            families[f].setToggleState ((int) f == (int) getStyle (style).family, juce::dontSendNotification);
        }
        repaint();
    }
}

void StyleMenu::step (int by)
{
    auto& p = context.processor;
    const auto id = Params::band (context.band, Params::kStyle);
    const int style = (juce::roundToInt (p.get (id)) + by + kNumStyles) % kNumStyles;
    p.edit ([&] { p.set (id, (float) style); });
    refresh();
}

void StyleMenu::showFamily (Family family)
{
    auto& p = context.processor;
    const auto id = Params::band (context.band, Params::kStyle);
    if (getStyle (juce::roundToInt (p.get (id))).family == family)
        return;
    int first = 0;
    while (getStyle (first).family != family)
        ++first;
    p.edit ([&] { p.set (id, (float) first); });
    refresh();
}

juce::PopupMenu StyleMenu::make (AdvancedSaturatorProcessor& p, int band)
{
    juce::PopupMenu menu;
    const auto id = Params::band (band, Params::kStyle);
    const int now = juce::roundToInt (p.get (id));
    int family = -1;
    for (int i = 0; i < kNumStyles; ++i)
    {
        const auto& s = getStyle (i);
        if ((int) s.family != family)
        {
            family = (int) s.family;
            if (s.family == Family::tape || s.family == Family::amp || s.family == Family::clip)
                menu.addColumnBreak();
            menu.addSectionHeader (getFamilyName (s.family));
        }
        menu.addItem (s.name, true, i == now, [&p, id, i] { p.edit ([&] { p.set (id, (float) i); }); });
    }
    return menu;
}

void StyleMenu::paint (juce::Graphics& g)
{
    const auto& style = getStyle (juce::jmax (0, shownStyle));
    const auto colour = ColourPalette::band (context.band);
    auto box = getBox().toFloat().reduced (0.5f);
    g.setGradientFill ({ colour.withAlpha (isMouseOver() ? 0.30f : 0.20f), box.getX(), box.getY(), colour.withAlpha (0.06f), box.getX(), box.getBottom(), false });
    g.fillRoundedRectangle (box, 5.0f);
    g.setColour (colour.withAlpha (0.5f));
    g.drawRoundedRectangle (box, 5.0f, 1.0f);

    auto text = getBox().reduced (30, 4);
    g.setFont (pfs::Fonts::getBody (9.5f));
    g.setColour (colour.interpolatedWith (juce::Colours::white, 0.3f));
    g.drawText (getFamilyName (style.family), text.removeFromTop (14), juce::Justification::centred, false);
    g.setFont (pfs::Fonts::getBold (15.0f));
    g.setColour (ColourPalette::textBright());
    g.drawFittedText (style.name, text, juce::Justification::centred, 1, 0.8f);

    g.setFont (pfs::Fonts::getBody (10.5f));
    g.setColour (ColourPalette::textDim());
    g.drawFittedText (juce::CharPointer_UTF8 (style.description), getLocalBounds().withTrimmedTop (50).withTrimmedBottom (58).reduced (4, 0), juce::Justification::centredTop, 5, 1.0f);
}

void StyleMenu::resized()
{
    auto box = getBox().reduced (4, 8);
    previous.setBounds (box.removeFromLeft (24));
    next.setBounds (box.removeFromRight (24));

    auto chips = getLocalBounds().removeFromBottom (52);
    const int rows[] { 4, 3 };
    size_t f = 0;
    for (int count : rows)
    {
        auto line = chips.removeFromTop (26).reduced (0, 2);
        const int w = line.getWidth() / count;
        for (int i = 0; i < count; ++i)
            families[f++].setBounds (line.removeFromLeft (w).reduced (2, 0));
    }
}

void StyleMenu::mouseUp (const juce::MouseEvent& e)
{
    if (getBox().contains (e.getPosition()) && ! e.mouseWasDraggedSinceMouseDown())
        showMenu (make (context.processor, context.band), *this);
}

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

#include "BandDisplay.h"
#include "../LookAndFeel/ColourPalette.h"
#include "StyleMenu.h"

namespace
{
    constexpr float kGrab = 6.0f;
    constexpr float kAxis = 16.0f;      // frequency numbers at the bottom
}

BandDisplay::BandDisplay (UiContext& c) : context (c)
{
    setComponentID ("display.bands");
    input.prepare (320);
    output.prepare (320);
}

void BandDisplay::refresh()
{
    const auto w = (float) getWidth(), h = (float) getHeight() - kAxis;
    input.update (context.processor.getInputSpectrum(), w, h);
    output.update (context.processor.getOutputSpectrum(), w, h);

    numBands = context.processor.getNumBands();
    for (int b = 0; b < Constants::kMaxBands; ++b)
    {
        // Glow starts 24 dB below the point where the style saturates
        const float driven = context.processor.getEngine().takeDriven (b);
        const float now = juce::jlimit (0.0f, 1.0f, (MathUtils::gainToDb (driven + 1.0e-6f) + 24.0f) / 48.0f);
        auto& v = heat[(size_t) b];
        v += (now > v ? 0.6f : 0.12f) * (now - v);
    }
    repaint();
}

float BandDisplay::hzAt (float x) const { return juce::jlimit (30.0f, 16000.0f, MathUtils::xToFrequency (x, (float) getWidth())); }

float BandDisplay::getEdge (int crossover) const
{
    auto& p = context.processor;
    const int target = Params::kFirstCrossover + crossover;
    float value = p.getAPVTS().getParameter (Params::crossoverFreq (crossover))->getValue();
    for (int i = 0; i < Constants::kNumSlots; ++i)
        if (context.isUsed (i) && context.slots[(size_t) i].target == target)
            value = p.getEngine().getLiveControl (target);
    return MathUtils::frequencyToX (Params::kCrossover.fromNormalised (value), (float) getWidth());
}

juce::Rectangle<float> BandDisplay::getArea (int band) const
{
    float left = band == 0 ? 0.0f : getEdge (band - 1);
    float right = band >= numBands - 1 ? (float) getWidth() : getEdge (band);
    return { left, (float) kStrip, juce::jmax (0.0f, right - left), (float) getHeight() - (float) kStrip - kAxis };
}

juce::Rectangle<float> BandDisplay::getButton (int band, Part part) const
{
    const auto area = getArea (band);
    const int place = part == Part::power ? 0 : part == Part::solo ? 1 : part == Part::mute ? 2 : 3;
    const int count = numBands > 1 ? 4 : 1;
    const float size = juce::jmin (18.0f, (area.getWidth() - 6.0f) / 4.0f);
    if (place >= count || size < 9.0f)
        return {};
    const float width = size * (float) count + 2.0f * (float) (count - 1);
    const float x = juce::jmax (area.getX() + 2.0f, area.getCentreX() - width * 0.5f);
    return { x + (float) place * (size + 2.0f), area.getY() + 22.0f, size, 16.0f };
}

float BandDisplay::getDriveY (float v) const
{
    const float top = (float) (kStrip + kTagHeight) + 14.0f, bottom = (float) getHeight() - kAxis - 12.0f;
    return bottom + (top - bottom) * v;
}

BandDisplay::Hit BandDisplay::find (juce::Point<float> p) const
{
    for (int x = 0; x < numBands - 1; ++x)
        if (std::abs (p.x - getEdge (x)) < kGrab)
            return { Part::crossover, x };
    if (p.y < (float) kStrip)
        return { Part::strip, 0 };
    for (int b = 0; b < numBands; ++b)
        if (getArea (b).withBottom ((float) getHeight()).contains (p))
        {
            for (auto part : { Part::power, Part::solo, Part::mute, Part::remove })
                if (getButton (b, part).contains (p))
                    return { part, b };
            return { Part::band, b };
        }
    return {};
}

int BandDisplay::getModulationTarget (juce::Point<int> p) const
{
    const auto hit = find (p.toFloat());
    if (hit.part == Part::crossover)
        return Params::kFirstCrossover + hit.index;
    return hit.part == Part::band ? Params::bandTarget (hit.index, Params::drive) : -1;
}

//==============================================================================
void BandDisplay::drawBand (juce::Graphics& g, int b)
{
    using namespace Params;
    auto& p = context.processor;
    const auto area = getArea (b);
    const auto colour = ColourPalette::band (b);
    const bool selected = b == context.band;
    const bool isOn = p.get (band (b, on)) > 0.5f, isSolo = p.get (band (b, solo)) > 0.5f, isMute = p.get (band (b, mute)) > 0.5f;
    bool anySolo = false;
    for (int i = 0; i < numBands; ++i)
        anySolo = anySolo || p.get (band (i, solo)) > 0.5f;
    const bool silent = isMute || (anySolo && ! isSolo);
    const float strength = silent ? 0.15f : isOn ? 1.0f : 0.35f;
    const float hot = heat[(size_t) b] * (isOn && ! silent ? 1.0f : 0.0f);

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (area.getSmallestIntegerContainer());

    // Backdrop
    g.setGradientFill ({ colour.withAlpha ((selected ? 0.17f : 0.07f) * strength), area.getX(), area.getY(),
                         colour.withAlpha (0.02f), area.getX(), area.getBottom(), false });
    g.fillRect (area);

    // Heat rising from below
    if (hot > 0.01f)
    {
        const float rise = area.getHeight() * (0.35f + 0.65f * hot);
        juce::ColourGradient glow (ColourPalette::heat (0.25f + 0.75f * hot).withAlpha (0.55f * hot), 0.0f, area.getBottom(),
                                   ColourPalette::heat (0.2f).withAlpha (0.0f), 0.0f, area.getBottom() - rise, false);
        glow.addColour (0.35, ColourPalette::heat (0.15f + 0.55f * hot).withAlpha (0.26f * hot));
        g.setGradientFill (glow);
        g.fillRect (area);
    }

    // Spectrum behind the plugin, in the colour of the band
    g.setGradientFill ({ colour.withAlpha (0.55f * strength), 0.0f, area.getY() + area.getHeight() * 0.2f,
                         colour.withAlpha (0.06f * strength), 0.0f, area.getBottom(), false });
    g.fillPath (output.getFillPath());
    g.setColour (colour.interpolatedWith (juce::Colours::white, 0.35f).withAlpha (0.9f * strength));
    g.strokePath (output.getPath(), juce::PathStrokeType (1.4f));

    // Drive
    const auto* parameter = p.getAPVTS().getParameter (band (b, drive));
    const float y = getDriveY (parameter->getValue());
    const bool touched = (dragged.part == Part::band ? dragged : hover) == Hit { Part::band, b };
    const float x = area.getCentreX(), half = juce::jmax (8.0f, juce::jmin (area.getWidth() * 0.5f - 10.0f, 90.0f));
    bool modulated = false;
    for (int i = 0; i < Constants::kNumSlots; ++i)
        modulated = modulated || (context.isUsed (i) && context.slots[(size_t) i].target == bandTarget (b, drive));
    if (modulated)
    {
        const float live = getDriveY (p.getEngine().getLiveControl (bandTarget (b, drive)));
        g.setColour (ColourPalette::modulation().withAlpha (0.8f));
        g.drawLine (x - half, live, x + half, live, 1.5f);
    }
    const auto lineColour = ColourPalette::heat (0.35f + 0.6f * parameter->getValue()).withMultipliedAlpha (0.35f + 0.65f * strength);
    g.setColour (lineColour.withMultipliedAlpha (0.25f));
    g.fillRoundedRectangle (x - half, y - 4.0f, 2.0f * half, 8.0f, 4.0f);
    g.setColour (lineColour);
    g.fillRoundedRectangle (x - half, y - 1.5f, 2.0f * half, 3.0f, 1.5f);
    g.fillEllipse (juce::Rectangle<float> (touched || selected ? 11.0f : 8.0f, touched || selected ? 11.0f : 8.0f).withCentre ({ x, y }));
    if ((touched || selected) && area.getWidth() > 60.0f)
    {
        g.setFont (pfs::Fonts::getMono (10.5f));
        g.setColour (ColourPalette::textBright());
        g.drawText ("Drive " + parameter->getText (parameter->getValue(), 0), juce::Rectangle<float> (140.0f, 14.0f).withCentre ({ x, y - 13.0f }), juce::Justification::centred, false);
    }

    // Tag
    const auto& style = getStyle (juce::roundToInt (p.get (band (b, kStyle))));
    auto name = area.withHeight (20.0f).reduced (4.0f, 2.0f);
    g.setFont (selected ? pfs::Fonts::getBold (11.5f) : pfs::Fonts::getBody (11.0f));
    g.setColour ((selected ? juce::Colours::white : ColourPalette::textDim()).withAlpha (0.4f + 0.6f * strength));
    g.drawFittedText (area.getWidth() > 74.0f ? juce::String (style.name) : juce::String (b + 1), name.toNearestInt(), juce::Justification::centred, 1, 0.8f);

    auto button = [&] (Part part, const juce::String& text, bool active, juce::Colour on)
    {
        const auto r = getButton (b, part);
        if (r.isEmpty())
            return;
        const bool over = hover == Hit { part, b };
        g.setColour (active ? on : ColourPalette::background().withAlpha (over ? 0.9f : 0.5f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (active ? juce::Colours::black : over ? juce::Colours::white : ColourPalette::textDim());
        if (part == Part::power)
        {
            const auto c = r.getCentre();
            juce::Path icon;
            icon.addCentredArc (c.x, c.y + 0.5f, 4.0f, 4.0f, 0.0f, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
            icon.startNewSubPath (c.x, c.y - 5.0f);
            icon.lineTo (c.x, c.y - 0.5f);
            g.strokePath (icon, juce::PathStrokeType (1.4f));
            return;
        }
        g.setFont (pfs::Fonts::getBold (9.5f));
        g.drawText (text, r, juce::Justification::centred, false);
    };
    button (Part::power, {}, isOn, colour);
    button (Part::solo, "S", isSolo, juce::Colour (0xffffd84a));
    button (Part::mute, "M", isMute, ColourPalette::danger());
    button (Part::remove, juce::String::charToString (0x00d7), false, colour);

    if (selected && numBands > 1)
    {
        g.setColour (colour.withAlpha (0.9f));
        g.fillRect (area.withHeight (2.0f));
    }
}

void BandDisplay::paint (juce::Graphics& g)
{
    const auto w = (float) getWidth(), h = (float) getHeight();
    g.fillAll (ColourPalette::screen());

    // Grid
    g.setFont (pfs::Fonts::getMono (9.0f));
    struct Line { float hz; const char* text; };
    for (const auto& l : { Line { 30, nullptr }, { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" }, { 1000, "1k" },
                           { 2000, "2k" }, { 5000, "5k" }, { 10000, "10k" }, { 15000, nullptr } })
    {
        const float x = MathUtils::frequencyToX (l.hz, w);
        g.setColour (l.text != nullptr ? ColourPalette::gridLineStrong() : ColourPalette::gridLine());
        g.drawVerticalLine (juce::roundToInt (x), (float) kStrip, h - kAxis);
        if (l.text != nullptr)
        {
            g.setColour (ColourPalette::axisText());
            g.drawText (l.text, juce::Rectangle<float> (40.0f, kAxis).withCentre ({ x, h - kAxis * 0.5f }), juce::Justification::centred, false);
        }
    }
    g.setColour (ColourPalette::gridLine());
    for (float db = -72.0f; db < 0.0f; db += 18.0f)
        g.drawHorizontalLine (juce::roundToInt (MathUtils::gainToY (db, h - kAxis, Constants::kAnalyzerMinDB, Constants::kAnalyzerMaxDB)), 0.0f, w);

    // The sound as it came in
    g.setColour (ColourPalette::spectrumInput().withAlpha (0.35f));
    g.fillPath (input.getFillPath());

    for (int b = 0; b < numBands; ++b)
        drawBand (g, b);

    g.setColour (ColourPalette::spectrumInput().withAlpha (0.55f));
    g.strokePath (input.getPath(), juce::PathStrokeType (1.0f));

    // Strip
    g.setColour (ColourPalette::controlBar());
    g.fillRect (0.0f, 0.0f, w, (float) kStrip);
    g.setColour (ColourPalette::gridLineStrong());
    g.drawHorizontalLine (kStrip - 1, 0.0f, w);
    if (numBands < Constants::kMaxBands)
    {
        const bool over = hover.part == Part::strip && dragged.part == Part::none;
        g.setFont (pfs::Fonts::getBody (10.0f));
        if (over)
        {
            g.setColour (ColourPalette::accent());
            const float dashes[] { 4.0f, 4.0f };
            g.drawDashedLine ({ mouseX, (float) kStrip, mouseX, h - kAxis }, dashes, 2);
            g.drawText ("+  split at " + Params::format (Params::Unit::hertz, hzAt (mouseX)),
                        juce::Rectangle<float> (150.0f, (float) kStrip).withCentre ({ juce::jlimit (75.0f, w - 75.0f, mouseX), (float) kStrip * 0.5f }), juce::Justification::centred, false);
        }
        else if (numBands == 1)
        {
            g.setColour (ColourPalette::axisText());
            g.drawText ("+  click up here to split the sound into bands", 0, 0, getWidth(), kStrip, juce::Justification::centred, false);
        }
    }

    // Crossovers
    for (int x = 0; x < numBands - 1; ++x)
    {
        const float edge = getEdge (x);
        const bool touched = (dragged.part != Part::none ? dragged : hover) == Hit { Part::crossover, x };
        g.setColour (touched ? juce::Colours::white : ColourPalette::textDim().withAlpha (0.7f));
        g.drawLine (edge, 4.0f, edge, h - kAxis, touched ? 2.0f : 1.2f);
        juce::Path grip;
        grip.addTriangle (edge - 5.0f, 3.0f, edge + 5.0f, 3.0f, edge, 11.0f);
        g.fillPath (grip);
        if (touched)
        {
            const auto text = Params::format (Params::Unit::hertz, context.processor.get (Params::crossoverFreq (x))) + "   "
                              + Params::slopeNames()[juce::roundToInt (context.processor.get (Params::crossoverSlope (x)))];
            auto box = juce::Rectangle<float> (140.0f, 18.0f).withCentre ({ juce::jlimit (72.0f, w - 72.0f, edge), h - kAxis - 14.0f });
            g.setColour (ColourPalette::background().withAlpha (0.9f));
            g.fillRoundedRectangle (box, 4.0f);
            g.setFont (pfs::Fonts::getMono (10.0f));
            g.setColour (ColourPalette::textBright());
            g.drawText (text, box, juce::Justification::centred, false);
        }
    }
}

//==============================================================================
void BandDisplay::setMouse (Hit hit, float x)
{
    hover = hit;
    mouseX = x;
    setMouseCursor (hit.part == Part::crossover ? juce::MouseCursor::LeftRightResizeCursor
                    : hit.part == Part::band    ? juce::MouseCursor::UpDownResizeCursor
                    : hit.part == Part::none    ? juce::MouseCursor::NormalCursor
                                                : juce::MouseCursor::PointingHandCursor);
}

void BandDisplay::mouseMove (const juce::MouseEvent& e) { setMouse (find (e.position), e.position.x); }
void BandDisplay::mouseExit (const juce::MouseEvent&)   { setMouse ({}, 0.0f); }

void BandDisplay::toggle (int band, Params::BandSwitch s)
{
    auto* p = context.processor.getAPVTS().getParameter (Params::band (band, s));
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
    p->endChangeGesture();
}

void BandDisplay::mouseDown (const juce::MouseEvent& e)
{
    numBands = context.processor.getNumBands();
    const auto hit = find (e.position);
    setMouse (hit, e.position.x);
    dragged = {};
    moving = nullptr;
    const auto options = juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 });

    if (hit.part == Part::crossover)
    {
        if (e.mods.isPopupMenu())
            showMenu (makeCrossoverMenu (hit.index), *this, options);
        else
            moving = context.processor.getAPVTS().getParameter (Params::crossoverFreq (hit.index));
    }
    else if (hit.part == Part::strip)
    {
        if (! e.mods.isPopupMenu() && context.processor.addBand (hzAt (e.position.x)))
        {
            numBands = context.processor.getNumBands();
            setMouse (find (e.position), e.position.x);
            context.selectBand (find (e.position.withY ((float) kStrip + 60.0f).translated (kGrab + 1.0f, 0.0f)).index);
        }
    }
    else if (hit.part != Part::none)
    {
        if (hit.index != context.band && hit.part != Part::remove)
            context.selectBand (hit.index);
        if (e.mods.isPopupMenu())
            showMenu (makeBandMenu (hit.index, hzAt (e.position.x)), *this, options);
        else if (hit.part == Part::power)
            toggle (hit.index, Params::on);
        else if (hit.part == Part::solo)
            toggle (hit.index, Params::solo);
        else if (hit.part == Part::mute)
            toggle (hit.index, Params::mute);
        else if (hit.part == Part::remove)
        {
            context.processor.removeBand (hit.index);
            context.selectBand (context.band > hit.index ? context.band - 1 : context.band);
        }
        else
            moving = context.processor.getAPVTS().getParameter (Params::band (hit.index, Params::drive));
    }

    if (moving != nullptr)
    {
        dragged = hit;
        startValue = moving->getValue();
        moving->beginChangeGesture();
    }
}

void BandDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (moving == nullptr)
        return;
    const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
    if (dragged.part == Part::band)
    {
        const float height = getDriveY (0.0f) - getDriveY (1.0f);
        moving->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, startValue - fine * (float) e.getDistanceFromDragStartY() / height));
        return;
    }
    const float start = MathUtils::frequencyToX (Params::kCrossover.fromNormalised (startValue), (float) getWidth());
    float hz = hzAt (start + fine * (float) e.getDistanceFromDragStartX());
    if (dragged.index > 0)
        hz = juce::jmax (hz, context.processor.get (Params::crossoverFreq (dragged.index - 1)) * Constants::kMinBandRatio);
    if (dragged.index < numBands - 2)
        hz = juce::jmin (hz, context.processor.get (Params::crossoverFreq (dragged.index + 1)) / Constants::kMinBandRatio);
    moving->setValueNotifyingHost (Params::kCrossover.toNormalised (hz));
}

void BandDisplay::mouseUp (const juce::MouseEvent& e)
{
    if (moving != nullptr)
        moving->endChangeGesture();
    moving = nullptr;
    dragged = {};
    setMouse (find (e.position), e.position.x);
}

void BandDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto hit = find (e.position);
    if (hit.part == Part::band && context.processor.addBand (hzAt (e.position.x)))
        context.selectBand (hit.index + 1);
}

void BandDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto hit = find (e.position);
    if (hit.part != Part::band || moving != nullptr)
        return;
    auto* p = context.processor.getAPVTS().getParameter (Params::band (hit.index, Params::drive));
    const float change = (wheel.isReversed ? -wheel.deltaY : wheel.deltaY) * (e.mods.isShiftDown() ? 0.05f : 0.25f);
    p->beginChangeGesture();
    p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p->getValue() + change));
    p->endChangeGesture();
}

//==============================================================================
juce::PopupMenu BandDisplay::makeBandMenu (int band, float hz)
{
    juce::PopupMenu menu;
    auto& p = context.processor;
    menu.addSectionHeader ("Band " + juce::String (band + 1));
    menu.addSubMenu ("Style", StyleMenu::make (p, band));
    context.addModulationItems (menu, Params::bandTarget (band, Params::drive));
    menu.addSeparator();
    menu.addItem ("Split at " + Params::format (Params::Unit::hertz, hz), numBands < Constants::kMaxBands, false,
                  [this, band, hz] { if (context.processor.addBand (hz)) context.selectBand (band + 1); });
    menu.addItem ("Copy its settings to all bands", numBands > 1, false, [&p, band] { p.copyToAllBands (band); });
    menu.addItem ("Remove", numBands > 1, false, [this, band]
    {
        context.processor.removeBand (band);
        context.selectBand (juce::jmax (0, band - 1));
    });
    menu.addItem ("Back to one band", numBands > 1, false, [this, band]
    {
        context.processor.keepOnly (band);
        context.selectBand (0);
    });
    return menu;
}

juce::PopupMenu BandDisplay::makeCrossoverMenu (int x)
{
    juce::PopupMenu menu;
    auto& p = context.processor;
    menu.addSectionHeader ("Crossover " + juce::String (x + 1));
    const auto id = Params::crossoverSlope (x);
    const auto names = Params::slopeNames();
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (names[i], true, juce::roundToInt (p.get (id)) == i, [&p, id, i] { p.edit ([&] { p.set (id, (float) i); }); });
    menu.addSeparator();
    context.addModulationItems (menu, Params::kFirstCrossover + x);
    menu.addSeparator();
    menu.addItem ("Remove (joins the two bands)", [this, x]
    {
        context.processor.removeBand (x + 1);
        context.selectBand (x);
    });
    return menu;
}

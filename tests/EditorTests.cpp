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

// Drives the window with the mouse, as a person would.

#include "PluginEditor.h"
#include <pfs_test/pfs_test.h>

class EditorTests : public juce::UnitTest
{
public:
    EditorTests() : juce::UnitTest ("Editor", "AdvancedSaturator") {}

    void runTest() override
    {
        testKnob();
        testBands();
        testMenus();
        testModulation();
        testLayout();
        testPainting();
    }

private:
    struct Window
    {
        Window() : editor (dynamic_cast<AdvancedSaturatorEditor*> (processor.createEditor()))
        {
            processor.setRateAndBufferSizeDetails (48000.0, 512);
            processor.prepareToPlay (48000.0, 512);
            editor->refresh();
        }
        AdvancedSaturatorProcessor processor;
        std::unique_ptr<AdvancedSaturatorEditor> editor;

        float get (const juce::String& id) const { return processor.get (id); }
        BandDisplay& display() { return editor->getDisplay(); }
        juce::Component* find (const juce::String& id, int number = 0)
        {
            std::vector<juce::Component*> found;
            collect (editor->getContent(), id, found);
            return number < (int) found.size() ? found[(size_t) number] : nullptr;
        }

    private:
        static void collect (juce::Component& c, const juce::String& id, std::vector<juce::Component*>& found)
        {
            if (c.getComponentID() == id)
                found.push_back (&c);
            for (auto* child : c.getChildren())
                collect (*child, id, found);
        }
    };

    static constexpr int left = juce::ModifierKeys::leftButtonModifier;

    static juce::MouseEvent event (juce::Component& c, juce::Point<float> p, juce::Point<float> down, int mods, bool moved, int clicks = 1)
    {
        const auto now = juce::Time::getCurrentTime();
        return { juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys (mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, clicks, moved };
    }
    static void drag (juce::Component& c, juce::Point<float> from, juce::Point<float> to, int mods = left)
    {
        c.mouseMove (event (c, from, from, 0, false));
        c.mouseDown (event (c, from, from, mods, false));
        for (int i = 1; i <= 4; ++i)
            c.mouseDrag (event (c, from + (to - from) * (float) i / 4.0f, from, mods, true));
        c.mouseUp (event (c, to, from, mods, true));
    }
    static void click (juce::Component& c, juce::Point<float> p, int mods = left)
    {
        c.mouseMove (event (c, p, p, 0, false));
        c.mouseDown (event (c, p, p, mods, false));
        c.mouseUp (event (c, p, p, mods, false));
    }

    static std::vector<juce::String> textsOf (const juce::PopupMenu& menu)
    {
        std::vector<juce::String> texts;
        for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
            texts.push_back (it.getItem().text);
        return texts;
    }
    static bool choose (const juce::PopupMenu& menu, const juce::String& text)
    {
        for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
            if (it.getItem().text.startsWith (text) && it.getItem().action && it.getItem().isEnabled)
            {
                it.getItem().action();
                return true;
            }
        return false;
    }

    void testKnob()
    {
        beginTest ("Knobs: drag, reset, undo");
        Window w;
        const auto id = Params::band (0, Params::drive);
        auto& knob = w.editor->getBandPanel().getKnob (Params::drive);
        const auto centre = knob.getDial().getCentre();
        drag (knob, centre, centre.translated (0, -100));
        const float raised = w.get (id);
        expect (raised > 50.0f, juce::String (raised));
        drag (knob, centre, centre.translated (0, 50), left | juce::ModifierKeys::shiftModifier);
        expect (w.get (id) < raised && w.get (id) > raised - 10.0f, "Shift is fine");
        click (knob, centre, left | juce::ModifierKeys::commandModifier);
        expectWithinAbsoluteError (w.get (id), 20.0f, 0.01f);
        w.processor.getUndoManager().undo();
        w.processor.getUndoManager().undo();
        expectWithinAbsoluteError (w.get (id), raised, 0.01f);
        w.processor.getUndoManager().undo();
        expectWithinAbsoluteError (w.get (id), 20.0f, 0.01f);

        expectEquals (Params::format (Params::Unit::hertz, 169.669f), juce::String ("170 Hz"));
        expectEquals (Params::format (Params::Unit::percent, 8.00001f), juce::String ("8 %"));

        auto menu = knob.makeMenu();
        expect (choose (menu, "MIDI learn"));
        expect (w.processor.getMIDILearnManager().getLearningParamID() == id);
    }

    void testBands()
    {
        beginTest ("Bands: split, move, drive, solo, remove, undo");
        Window w;
        auto& d = w.display();
        const auto width = (float) d.getWidth(), height = (float) d.getHeight();
        const float x1 = MathUtils::frequencyToX (1000.0f, width);
        auto refresh = [&w] { w.editor->refresh(); };

        w.processor.set (Params::band (0, Params::drive), 63.0f);
        click (d, { x1, 6.0f });
        refresh();
        expectEquals (w.processor.getNumBands(), 2);
        expectWithinAbsoluteError (w.get (Params::crossoverFreq (0)), 1000.0f, 20.0f);
        expectWithinAbsoluteError (w.get (Params::band (1, Params::drive)), 63.0f, 0.01f, "both halves sound the same");
        expectEquals (w.editor->getContext().band, 1, "the new band is selected");

        drag (d, { x1, height * 0.6f }, { MathUtils::frequencyToX (300.0f, width), height * 0.6f });
        expectWithinAbsoluteError (w.get (Params::crossoverFreq (0)), 300.0f, 15.0f);
        refresh();

        const juce::Point<float> inSecond (MathUtils::frequencyToX (3000.0f, width), height * 0.7f);
        drag (d, inSecond, inSecond.translated (0, -40));
        expect (w.get (Params::band (1, Params::drive)) > 75.0f);
        expectWithinAbsoluteError (w.get (Params::band (0, Params::drive)), 63.0f, 0.01f);

        // A crossover stops at its neighbour
        click (d, { MathUtils::frequencyToX (5000.0f, width), 6.0f });
        refresh();
        expectEquals (w.processor.getNumBands(), 3);
        drag (d, { MathUtils::frequencyToX (w.get (Params::crossoverFreq (0)), width), height * 0.6f }, { width - 5.0f, height * 0.6f });
        expect (w.get (Params::crossoverFreq (0)) < w.get (Params::crossoverFreq (1)));
        w.processor.getUndoManager().undo();
        refresh();

        // The buttons on the first band: power, solo, mute, remove
        const float middle = MathUtils::frequencyToX (w.get (Params::crossoverFreq (0)), width) * 0.5f;
        const float row = (float) BandDisplay::kStrip + 30.0f;
        click (d, { middle - 30.0f, row });
        expect (w.get (Params::band (0, Params::on)) < 0.5f);
        click (d, { middle - 10.0f, row });
        expect (w.get (Params::band (0, Params::solo)) > 0.5f);
        click (d, { middle + 10.0f, row });
        expect (w.get (Params::band (0, Params::mute)) > 0.5f);
        const float drive = w.get (Params::band (1, Params::drive));
        click (d, { middle + 30.0f, row });
        refresh();
        expectEquals (w.processor.getNumBands(), 2);
        expectWithinAbsoluteError (w.get (Params::band (0, Params::drive)), drive, 0.01f, "the neighbour takes its place");
        w.processor.getUndoManager().undo();
        expectEquals (w.processor.getNumBands(), 3);

        // Up to six
        for (float hz : { 60.0f, 120.0f, 9000.0f, 12000.0f, 14000.0f })
        {
            refresh();
            d.mouseDoubleClick (event (d, { MathUtils::frequencyToX (hz, width), height * 0.7f }, {}, left, false, 2));
        }
        expectEquals (w.processor.getNumBands(), Constants::kMaxBands);
        for (int x = 1; x < Constants::kMaxBands - 1; ++x)
            expect (w.get (Params::crossoverFreq (x)) > w.get (Params::crossoverFreq (x - 1)));
    }

    void testMenus()
    {
        beginTest ("Menus of bands, crossovers and styles");
        Window w;
        auto& context = w.editor->getContext();
        auto& d = w.display();
        expect (choose (d.makeBandMenu (0, 500.0f), "Split at"));
        w.editor->refresh();
        expectEquals (w.processor.getNumBands(), 2);
        expect (choose (d.makeBandMenu (1, 500.0f), "Hot Tape"));
        expectEquals ((int) w.get (Params::band (1, Params::kStyle)), (int) StyleID::hotTape);
        expect (choose (d.makeCrossoverMenu (0), "48 dB"));
        expectEquals ((int) w.get (Params::crossoverSlope (0)), 3);
        expect (choose (d.makeBandMenu (1, 500.0f), "Copy its settings"));
        expectEquals ((int) w.get (Params::band (0, Params::kStyle)), (int) StyleID::hotTape);
        w.processor.addBand (4000.0f);
        w.processor.set (Params::band (1, Params::drive), 77.0f);
        w.editor->refresh();
        context.selectBand (1);
        expect (choose (d.makeBandMenu (1, 500.0f), "Back to one band"));
        expectEquals (w.processor.getNumBands(), 1);
        expectWithinAbsoluteError (w.get (Params::band (0, Params::drive)), 77.0f, 0.01f);
        w.processor.getUndoManager().undo();
        expectEquals (w.processor.getNumBands(), 3, "one step");

        const auto styles = textsOf (StyleMenu::make (w.processor, 0));
        for (int s = 0; s < kNumStyles; ++s)
            expect (std::find (styles.begin(), styles.end(), juce::String (getStyle (s).name)) != styles.end(), getStyle (s).name);
    }

    void testModulation()
    {
        beginTest ("Modulation: drag a source onto a knob, a band and a crossover");
        Window w;
        auto& content = w.editor->getContent();
        auto& context = w.editor->getContext();
        w.processor.addBand (800.0f);
        w.editor->refresh();
        context.selectBand (1);

        auto dropOn = [&] (int source, juce::Component& target, juce::Point<int> place)
        {
            auto* handle = w.find ("mod.source", source - 1);
            const auto to = handle->getLocalPoint (&target, place).toFloat();
            drag (*handle, handle->getLocalBounds().toFloat().getCentre(), to);
            w.editor->refresh();
        };
        auto& tone = w.editor->getBandPanel().getKnob (Params::tone);
        dropOn (Params::lfo2, tone, tone.getLocalBounds().getCentre());
        expectEquals (context.numSlots, 1);
        expect (context.slots[0].source == Params::lfo2 && context.slots[0].target == Params::bandTarget (1, Params::tone));

        auto& d = w.display();
        dropOn (Params::follow1, d, { 60, d.getHeight() / 2 });
        expect (context.slots[1].source == Params::follow1 && context.slots[1].target == Params::bandTarget (0, Params::drive));
        dropOn (Params::padX, d, { juce::roundToInt (MathUtils::frequencyToX (800.0f, (float) d.getWidth())), d.getHeight() / 2 });
        expect (context.slots[2].source == Params::padX && context.slots[2].target == Params::kFirstCrossover);

        // Dropping it again, or nowhere, changes nothing
        dropOn (Params::lfo2, tone, tone.getLocalBounds().getCentre());
        dropOn (Params::lfo2, content, { 100, 5 });
        expectEquals (context.numSlots, 3);

        // Alt-drag sets the depth and leaves the knob alone
        const float value = w.get (Params::band (1, Params::tone));
        drag (tone, tone.getDial().getCentre(), tone.getDial().getCentre().translated (0, -100), left | juce::ModifierKeys::altModifier);
        expect (w.get (Params::slot (0, "amount")) > 50.0f);
        expectEquals (w.get (Params::band (1, Params::tone)), value);

        // Bands keep their connections when another one goes
        w.processor.removeBand (0);
        w.editor->refresh();
        expectEquals (context.numSlots, 2);
        expect (context.slots[0].target == Params::bandTarget (0, Params::tone));

        expect (choose (tone.makeMenu(), "Disconnect LFO 2"));
        expectEquals (context.numSlots, 1);
    }

    void testLayout()
    {
        beginTest ("Nothing overlaps or falls outside at any size");
        Window w;
        for (const auto size : { juce::Point<int> (Constants::kMinEditorWidth, Constants::kMinEditorHeight), { 1120, 700 }, { 1800, 1200 } })
            for (bool modulation : { true, false })
            {
                w.editor->setContentSize (size.x, size.y);
                w.editor->showModulation (modulation);
                for (const auto* id : { "band.", "bottom.", "header.", "mod.", "display.", "meter." })
                    check (w.editor->getContent(), id);
            }
    }
    void check (juce::Component& parent, const juce::String& prefix)
    {
        std::vector<juce::Component*> parts;
        for (auto* c : parent.getChildren())
        {
            if (! c->isVisible())
                continue;
            if (c->getComponentID().startsWith (prefix))
            {
                parts.push_back (c);
                expect (parent.getLocalBounds().contains (c->getBounds()) && ! c->getBounds().isEmpty(), c->getComponentID() + " is outside: " + c->getBounds().toString());
            }
            check (*c, prefix);
        }
        for (size_t i = 0; i < parts.size(); ++i)
            for (size_t k = 0; k < i; ++k)
                expect (! parts[i]->getBounds().intersects (parts[k]->getBounds()), parts[i]->getComponentID() + " overlaps " + parts[k]->getComponentID());
    }

    void testPainting()
    {
        beginTest ("Every source and style can be shown, and frames are quick to draw");
        Window w;
        for (int i = 0; i < 5; ++i)
            w.processor.addBand (100.0f * std::pow (3.0f, (float) i));
        juce::AudioBuffer<float> audio (w.processor.getTotalNumInputChannels(), 512);
        juce::MidiBuffer midi;
        juce::Random random (3);
        auto play = [&]
        {
            for (int ch = 0; ch < audio.getNumChannels(); ++ch)
                for (int i = 0; i < 512; ++i)
                    audio.setSample (ch, i, random.nextFloat() - 0.5f);
            w.processor.processBlock (audio, midi);
        };
        auto paint = [&]
        {
            w.editor->refresh();
            return w.editor->createComponentSnapshot (w.editor->getLocalBounds());
        };
        for (int s = 1; s < Params::numSources; ++s)
        {
            play();
            click (*w.find ("mod.source", s - 1), { 20.0f, 8.0f });
            w.processor.set (Params::band (0, Params::kStyle), (float) (s % kNumStyles));
            const auto image = paint();
            expect (image.getPixelAt (image.getWidth() / 2, 60) != juce::Colours::black);
        }
        const auto start = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 10; ++i)
        {
            play();
            paint();
        }
        const double ms = (juce::Time::getMillisecondCounterHiRes() - start) / 10.0;
        logMessage ("   " + juce::String (ms, 1) + " ms per frame");
        expect (ms < 200.0, "far too slow");
    }
};

static EditorTests editorTests;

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

#include "Knob.h"
#include "../../dsp/Modulation.h"

/** The cable between a modulation source and the control it is dragged to. Lies over the whole window. */
class ModulationCable : public juce::Component
{
public:
    explicit ModulationCable (UiContext& c) : context (c)
    {
        setInterceptsMouseClicks (false, false);
        setVisible (false);
    }
    void start (int source, juce::Point<int> screenPosition);
    void move (juce::Point<int> screenPosition);
    /** Connects if the mouse is over a control. */
    void finish (juce::Point<int> screenPosition);
    void paint (juce::Graphics&) override;

private:
    int find (juce::Point<int> position);

    UiContext& context;
    int source = 0, target = -1;
    juce::Point<int> from, to;
    juce::Rectangle<int> targetArea;
};

/** Modulation: the sources, the settings of one of them, and what is connected. */
class ModulationPanel : public juce::Component
{
public:
    ModulationPanel (UiContext&, ModulationCable&);
    void refresh();
    void select (int source);

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kHeight = 142;

private:
    /** Click to edit a source, drag to connect it. */
    class Handle : public juce::Component
    {
    public:
        Handle (ModulationPanel&, int source, const juce::String& name);
        void refresh();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }
        const int source;
    private:
        ModulationPanel& owner;
        const juce::String name;
        float shown = 0.0f;
        int count = 0;
        bool dragging = false;
    };

    /** The wave of an LFO; its steps can be drawn with the mouse. */
    class LfoView : public juce::Component
    {
    public:
        explicit LfoView (UiContext& c) : context (c) { setComponentID ("mod.wave"); }
        void show (int lfo) { index = lfo; repaint(); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent& e) override { draw (e); }
        void mouseDrag (const juce::MouseEvent& e) override { draw (e); }
        void mouseUp (const juce::MouseEvent&) override     { drawn.clear(); }
    private:
        bool isSteps() const { return juce::roundToInt (context.processor.get (Params::lfo (index, "shape"))) == 7; }
        void draw (const juce::MouseEvent&);
        UiContext& context;
        int index = 0;
        std::vector<std::unique_ptr<juce::ParameterAttachment>> drawn;
    };

    class Pad : public juce::Component
    {
    public:
        explicit Pad (UiContext& c) : context (c) { setComponentID ("mod.pad"); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
    private:
        void moveTo (juce::Point<float>);
        UiContext& context;
    };

    /** One connection: what, where, how far. */
    class Row : public juce::Component
    {
    public:
        Row (UiContext&, int slot);
        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }
        const int slot;
    private:
        UiContext& context;
        juce::Slider amount;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::TextButton remove { juce::String::charToString (0x00d7) };
        int shownSource = 0, shownTarget = -1;
    };

    void layoutEditor();
    void layoutRows();
    juce::Rectangle<int> getEditorArea() const;

    UiContext& context;
    ModulationCable& cable;
    std::vector<std::unique_ptr<Handle>> handles;
    int selected = Params::lfo1;

    // Parts of the editors; which ones show depends on the source
    LfoView wave;
    Pad pad;
    ParamMenu menuA, menuB;
    ParamToggle toggleA { "" }, toggleB { "" };
    std::vector<std::unique_ptr<Knob>> knobs;

    juce::Viewport list;
    juce::Component rowHolder;
    std::vector<std::unique_ptr<Row>> rows;
    std::array<bool, Constants::kNumSlots> shownRows {};
    bool synced = false;
};

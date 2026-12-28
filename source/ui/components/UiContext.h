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

#include "../../PluginProcessor.h"
#include <functional>

/** What the parts of the window share: the processor, the selected band and the connections. */
class UiContext
{
public:
    explicit UiContext (AdvancedSaturatorProcessor& p) : processor (p)
    {
        for (int i = 0; i < Constants::kNumSlots; ++i)
            for (int part = 0; part < 3; ++part)
                raw[(size_t) i][(size_t) part] = p.getAPVTS().getRawParameterValue (Params::slot (i, parts[part]));
        refresh();
    }

    /** Once per frame. */
    void refresh()
    {
        numSlots = 0;
        for (size_t i = 0; i < slots.size(); ++i)
        {
            slots[i] = { juce::roundToInt (raw[i][0]->load()), juce::roundToInt (raw[i][1]->load()) - 1, 0.01f * raw[i][2]->load() };
            if (isUsed ((int) i))
                ++numSlots;
        }
    }
    bool isUsed (int slot) const { return slots[(size_t) slot].source > 0 && slots[(size_t) slot].target >= 0; }

    void selectBand (int index)
    {
        band = juce::jlimit (0, processor.getNumBands() - 1, index);
        if (onBandSelected)
            onBandSelected();
    }

    /** Connects a source to a control, at a depth that is easy to hear. */
    void connect (int source, int target)
    {
        if (processor.connect (source, target, 25.0f) < 0)
            juce::NativeMessageBox::showAsync (juce::MessageBoxOptions()
                .withTitle ("All 16 connections are in use").withMessage ("Remove one in the Modulation part first.").withButton ("OK"), nullptr);
        refresh();
    }

    /** The menu entries for modulating one control. */
    void addModulationItems (juce::PopupMenu& menu, int target)
    {
        juce::PopupMenu sources;
        const auto names = Params::sourceNames();
        for (int s = 1; s < Params::numSources; ++s)
            sources.addItem (names[s], [this, s, target] { connect (s, target); });
        menu.addSubMenu ("Modulate with", sources);
        for (int i = 0; i < Constants::kNumSlots; ++i)
            if (isUsed (i) && slots[(size_t) i].target == target)
                menu.addItem ("Disconnect " + names[slots[(size_t) i].source], [this, i] { processor.disconnect (i); refresh(); });
    }

    AdvancedSaturatorProcessor& processor;
    int band = 0;
    std::array<Settings::Slot, Constants::kNumSlots> slots;
    int numSlots = 0;
    std::function<void()> onBandSelected;

private:
    static constexpr const char* parts[] { "source", "target", "amount" };
    std::array<std::array<std::atomic<float>*, 3>, Constants::kNumSlots> raw {};
};

/** Shows a menu in the colours of the window. */
inline void showMenu (juce::PopupMenu menu, juce::Component& owner, juce::PopupMenu::Options options)
{
    menu.setLookAndFeel (&owner.getLookAndFeel());
    menu.showMenuAsync (options.withDeletionCheck (owner));
}
inline void showMenu (const juce::PopupMenu& menu, juce::Component& owner)
{
    showMenu (menu, owner, juce::PopupMenu::Options().withTargetComponent (&owner));
}

/** Anything that a modulation source can be dropped on. */
struct ModulationTarget
{
    virtual ~ModulationTarget() = default;
    /** The number of the control at this place, or -1. */
    virtual int getModulationTarget (juce::Point<int> position) const = 0;
};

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

#include "PresetManager.h"
#include "FactoryPresets.h"
#include "../parameters/ParameterIDs.h"

static pfs::PresetLibrary::Info makeInfo()
{
    auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    folder = folder.getChildFile ("Application Support");
   #endif
    return { "Advanced Saturator", "AdvancedSaturator", folder.getChildFile ("Advanced Saturator").getChildFile ("User Presets"), {}, 1 };
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state)
    : pfs::PresetLibrary (state, makeInfo(), FactoryPresets::getAll())
{
}

bool PresetManager::isGlobal (const juce::String& id) const
{
    for (const auto* global : { Params::kBypass, Params::kDelta, Params::kQuality })
        if (id == global)
            return true;
    return id.endsWith ("_solo") || id.endsWith ("_mute");
}

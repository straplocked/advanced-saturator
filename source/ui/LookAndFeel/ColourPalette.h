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

#include <pfs_core/pfs_core.h>
#include <juce_graphics/juce_graphics.h>
#include <algorithm>
#include <array>

/** Warm metal in the dark: everything that glows does so because sound is driven. */
namespace ColourPalette
{
    using juce::Colour;

    inline Colour background()     { return Colour (0xff0b0807); }
    inline Colour screen()         { return Colour (0xff110c0a); }
    inline Colour gridLine()       { return Colour (0xff241a15); }
    inline Colour gridLineStrong() { return Colour (0xff35261e); }
    inline Colour axisText()       { return Colour (0xffa08d80); }

    inline Colour panelTop()       { return Colour (0xff1d1512); }
    inline Colour panelBottom()    { return Colour (0xff120d0b); }
    inline Colour controlBar()     { return Colour (0xff16100d); }
    inline Colour bevelLight()     { return Colour (0x1affe0c8); }
    inline Colour bevelDark()      { return Colour (0x60000000); }

    inline Colour textBright()     { return Colour (0xfff6ece4); }
    inline Colour textDim()        { return Colour (0xffb8a498); }

    inline Colour knobBackground() { return Colour (0xff241b17); }
    inline Colour knobEdge()       { return Colour (0xff3d2e26); }
    inline Colour knobShadow()     { return Colour (0x90000000); }
    inline Colour knobForeground() { return Colour (0xffd9c8bc); }

    inline Colour accent()         { return Colour (0xffff8a2b); }
    inline Colour danger()         { return Colour (0xffff4a30); }
    inline Colour modulation()     { return Colour (0xff4fd8e8); }     // cold, to stand out from the heat

    inline Colour meterLow()       { return Colour (0xff8c4a1e); }
    inline Colour meterMid()       { return Colour (0xffff9a34); }
    inline Colour meterHigh()      { return Colour (0xffff3c28); }

    inline Colour spectrumInput()  { return Colour (0xff8d7a6e); }
    inline Colour spectrumOutput() { return Colour (0xffffb978); }

    inline Colour band (int index)
    {
        constexpr std::array<juce::uint32, 6> colours { 0xffff5b45, 0xffff9130, 0xffffcf4a, 0xffa6d957, 0xff5cb8ff, 0xffc58bff };
        return Colour (colours[(size_t) std::clamp (index, 0, 5)]);
    }

    /** From dark embers (0) over orange to white hot (1). */
    inline Colour heat (float amount)
    {
        const float t = std::clamp (amount, 0.0f, 1.0f);
        const Colour ember (0xff4a1408), orange (0xffff7a1c), yellow (0xffffd070), white (0xfffff6e6);
        if (t < 0.5f)  return ember.interpolatedWith (orange, t * 2.0f);
        if (t < 0.85f) return orange.interpolatedWith (yellow, (t - 0.5f) / 0.35f);
        return yellow.interpolatedWith (white, (t - 0.85f) / 0.15f);
    }

    /** Colours for the shared window with the plugins of all tracks. */
    inline pfs::ClashColours clashColours()
    {
        return { panelTop(), knobBackground(), gridLineStrong(), textBright(), textDim(), accent() };
    }
}

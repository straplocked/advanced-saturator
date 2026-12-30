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

#include <juce_core/juce_core.h>
#include <unordered_map>

namespace HelpText
{

inline juce::String getHelpText (const juce::String& componentID)
{
    static const std::unordered_map<std::string, const char*> database = {
        { "header.prevPreset",   "Previous preset. Key: [" },
        { "header.nextPreset",   "Next preset. Key: ]" },
        { "header.presetName",   "The preset in use. Click to browse factory presets and your own." },
        { "header.savePreset",   "Save, rename, import and export presets, copy and paste settings, or choose what new instances start with. You can also drop preset files on the window." },
        { "header.undo",         "Undo your last change (Cmd+Z)." },
        { "header.redo",         "Redo it (Cmd+Shift+Z)." },
        { "header.abToggle",     "Compare two versions of the settings, A and B." },
        { "header.copyAB",       "Copy what you hear to the other version." },
        { "header.delta",        "Play only what the plugin adds or takes away. Good for hearing how much grit there really is." },
        { "header.midiLearn",    "Hardware controls that are tied to knobs. To add one, right-click a knob." },
        { "header.bypass",       "Play the untouched sound, still in time with the other tracks." },
        { "header.view",         "Size of the window, and of text and controls." },
        { "header.all", "All plugins: the Advanced plugins of every track in one window. Change, bypass and copy any of them from here." },
        { "all.track", "Track: click to keep it at the top." },
        { "all.card", "Plugin: drag or click a value to change it, double-click for its default. Click the name to select it, with Shift or Cmd for several: the same control then moves on all of them. Double-click the name for a large view. The arrow has presets, copy, paste and undo." },
        { "all.filter", "Filter: only shows the tracks with this in their name." },
        { "all.kind", "Type: only shows one kind of plugin." },
        { "all.size", "Size: larger cards with more controls, or more of them at once. Pinching does the same." },
        { "all.close", "Close: back to this plugin. Esc does the same." },

        { "display.bands",       "The sound by pitch: grey as it came in, coloured as it goes out. Drag a band up for more Drive. Click the strip on top to split the sound there; drag the lines between the bands. Right-click for more. It glows where the sound runs hot." },
        { "display.curve",       "Curve: how the style bends the wave. A straight line changes nothing, a flat end is clipping, a loop is the memory of tape and iron. Harmonics: the overtones it adds. Even ones sound warm, odd ones hard." },
        { "meter.input",         "Peak level coming in. The number is the highest so far; click to reset it." },
        { "meter.output",        "Peak level going out. The number is the highest so far; click to reset it." },

        { "band.style",          "What the sound is driven through. Click for the list, or step with the arrows. Each style has its own curve, tone and way of giving in." },
        { "band.family",         "Jumps to the first style of this kind." },
        { "band.drive",          "How hard the sound is pushed into the style. The filament shows how hot it runs. With Auto Gain on, the level stays about the same, so you hear the character and not the loudness." },
        { "band.slam",           "20 dB more drive at once. For when enough is not enough." },
        { "band.drivepan",       "Drives one side harder than the other (in Mid/Side: the middle or the sides). The levels stay as they are." },
        { "band.bias",           "Moves the resting point off centre, so one half of the wave is driven more. Adds even harmonics; far out, it sputters and gates." },
        { "band.lowcut",         "Takes out lows before the drive, so that the bass does not muddy the grit." },
        { "band.bump",           "Lifts the lows right above the Low Cut: tight and thick at once. Try it on kick and bass." },
        { "band.tone",           "Tilts the sound before the drive: dark on the left, bright on the right." },
        { "band.highcut",        "Takes the fizz off, behind the drive." },
        { "band.steep",          "Makes the High Cut fall off sharply (30 instead of 6 dB per octave), like a speaker cabinet." },
        { "band.dynamics",       "To the right it evens out loud and quiet before the drive, so all of it is driven. To the left it turns down what is quiet, for tight, gated grit." },
        { "band.feedback",       "Sends the output back into the input, tuned by Pitch. A little rings, a lot howls along. It stops when the music stops." },
        { "band.fbfreq",         "The note at which the feedback rings." },
        { "band.bass",           "Low shelf at 130 Hz, behind the drive." },
        { "band.mid",            "Wide bell at 650 Hz, behind the drive." },
        { "band.treble",         "Wide bell at 2.6 kHz, behind the drive." },
        { "band.presence",       "High shelf at 6.5 kHz, behind the drive." },
        { "band.mix",            "Blends this band with its untouched sound." },
        { "band.level",          "Level of this band." },
        { "band.pan",            "Moves this band to the left or right (in Mid/Side: to the middle or the sides)." },

        { "bottom.input",        "Level into the plugin. More of it also means more drive." },
        { "bottom.autogain",     "Keeps the loudness about the same while you turn Drive or change the style. It is worked out from the settings, not from the sound, so it never pumps." },
        { "bottom.quality",      "Oversampling: less harsh, unrelated tones from strong distortion, for more CPU and a small delay that the host makes up for. 4x is right for almost everything." },
        { "bottom.linear",       "Splits the bands without shifting their phase. Costs more delay and can soften hits. Leave it off unless you blend with a dry copy." },
        { "bottom.channels",     "Left/Right, or Mid/Side: then the L/R knobs of the bands balance the middle against the sides." },
        { "bottom.modulation",   "Shows or hides the modulation part of the window." },
        { "bottom.mix",          "Blends in the untouched sound, for everything at once." },
        { "bottom.output",       "Level behind the plugin." },

        { "mod.source",          "Something that moves by itself. Drag it onto a knob, a band or a crossover to let it move that. Click it for its settings." },
        { "mod.wave",            "The shape of the LFO. With Steps, draw them with the mouse." },
        { "mod.menu",            "What it follows, or its shape." },
        { "mod.division",        "Length of one turn, in time with the song." },
        { "mod.sync",            "In time with the song instead of free." },
        { "mod.retrigger",       "Starts over with every MIDI note." },
        { "mod.rate",            "Speed. Up to 200 Hz, where it stops being movement and starts being sound." },
        { "mod.phase",           "Where in its turn it starts." },
        { "mod.smooth",          "Rounds off the edges." },
        { "mod.transients",      "Follows only the hits, not the level." },
        { "mod.follower",        "The follower moves with the level of the sound: Gain sets how far, Attack and Release how fast." },
        { "mod.envelope",        "The envelope starts when the level passes the threshold, or with a MIDI note." },
        { "mod.pad",             "Two controls under one finger. Automate them, or tie them to hardware with a right-click on the knobs." },
        { "mod.amount",          "How far, and in which direction, it moves the control. Alt-drag on the knob does the same." },
        { "mod.remove",          "Removes this connection." },
    };
    const auto found = database.find (componentID.toStdString());
    return found != database.end() ? juce::String (juce::CharPointer_UTF8 (found->second)) : juce::String();
}

} // namespace HelpText

/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <juce_core/juce_core.h>
#include <array>

/** New styles go to the end, so that sessions keep the style they were saved with. */
enum class StyleID
{
    // Desks and preamps
    reelPreamp, britDesk, germaniumDesk, triode, pentode,
    // Tubes
    cleanTube, warmTube, hotTube, brokenTube,
    // Tape
    masterTape, warmTape, hotTape, cassette,
    // Transformers
    nickelIron, steelIron, heavyIron,
    // Amps
    americanClean, americanCrunch, britishCrunch, britishLead, modernGain,
    // Clippers
    softClip, hardClip,
    // Effects
    fold, rectify, crush, smear, drop,
    count
};

constexpr int kNumStyles = (int) StyleID::count;

enum class Family { desk, tube, tape, iron, amp, clip, effect };
constexpr int kNumFamilies = 7;

/** The shape of one amplifying stage: slope 1 at zero, output within about +-1. */
enum class Curve { soft, triode, pentode, transistor, germanium, tape, hard, fold };

/** What a style is made of. The signal runs through these in order; 0 switches
    a part off. */
struct StyleSpec
{
    const char* name;
    Family family;
    const char* description;

    // Voicing in front of the nonlinear part; `restore` of it is undone behind
    float bassDb = 0, trebleDb = 0, midDb = 0, midHz = 800;
    float restore = 0;
    float bassHz = 150, trebleHz = 3500;

    float gainDb = 0;           // how hot this style runs at the same Drive
    float core = 0;             // transformer core: bass saturates first (0..1)
    float hysteresis = 0;       // magnetic memory (0..1)

    Curve curve = Curve::soft;
    float asymmetry = 0;        // resting point off centre: even harmonics
    float biasShift = 0;        // loud passages push the resting point further
    float sag = 0;              // the supply gives in while it is loud

    float secondDb = 0;         // gain into a second stage (0 = none)
    Curve secondCurve = Curve::soft;
    float secondAsymmetry = 0;

    float roundingHz = 0;       // treble lost behind the stages ...
    float roundingDrive = 0;    // ... and how much sooner when driven (octaves)
};

const StyleSpec& getStyle (StyleID);
inline const StyleSpec& getStyle (int index) { return getStyle ((StyleID) juce::jlimit (0, kNumStyles - 1, index)); }
juce::StringArray getStyleNames();
const char* getFamilyName (Family);

/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "SaturationStyles.h"

namespace
{
    using enum Family;

    std::array<StyleSpec, kNumStyles> makeStyles()
    {
        std::array<StyleSpec, kNumStyles> s;
        auto set = [&s] (StyleID id, StyleSpec spec) { s[(size_t) id] = spec; };

        // ---- Desks and preamps ----
        set (StyleID::reelPreamp, { .name = "Reel Preamp", .family = desk,
            .description = "The tube preamp of an old tape machine. Smooth and round, hard to overdo.",
            .bassDb = 1.5f, .trebleDb = -1.0f, .restore = 0.5f, .gainDb = 1, .core = 0.25f,
            .curve = Curve::triode, .asymmetry = 0.12f, .biasShift = 0.12f, .roundingHz = 17000, .roundingDrive = 0.7f });
        set (StyleID::britDesk, { .name = "British Desk", .family = desk,
            .description = "A sixties studio desk. Big low end, airy top, bites when pushed.",
            .bassDb = 2.5f, .trebleDb = 2.5f, .midDb = -1.0f, .midHz = 700, .restore = 0.35f, .gainDb = 2, .core = 0.2f,
            .curve = Curve::transistor, .asymmetry = 0.08f, .biasShift = 0.05f });
        set (StyleID::germaniumDesk, { .name = "Germanium Desk", .family = desk,
            .description = "Early germanium transistors. Heavy lows, focused mids, gritty early.",
            .bassDb = 2.0f, .trebleDb = -2.0f, .midDb = 3.0f, .midHz = 1100, .restore = 0.3f, .gainDb = 2, .core = 0.45f,
            .curve = Curve::germanium, .asymmetry = 0.15f, .biasShift = 0.1f, .roundingHz = 14000, .roundingDrive = 0.5f });
        set (StyleID::triode, { .name = "Triode", .family = desk,
            .description = "One tube pushed off its resting point. Mostly even harmonics: thick, warm, punchy.",
            .gainDb = 1, .curve = Curve::triode, .asymmetry = 0.38f, .biasShift = 0.35f, .sag = 0.12f,
            .roundingHz = 16000, .roundingDrive = 0.8f });
        set (StyleID::pentode, { .name = "Pentode", .family = desk,
            .description = "A screen-grid tube. Mostly odd harmonics: forward, edgy, cuts through.",
            .trebleDb = 1.5f, .restore = 0.4f, .gainDb = 4, .curve = Curve::pentode, .asymmetry = 0.03f, .sag = 0.06f });

        // ---- Tubes ----
        set (StyleID::cleanTube, { .name = "Clean Tube", .family = tube,
            .description = "Barely there. For masters and buses that need a little weight.",
            .gainDb = -6, .curve = Curve::soft, .asymmetry = 0.08f });
        set (StyleID::warmTube, { .name = "Warm Tube", .family = tube,
            .description = "The all-rounder. Fills out vocals, bass and keys without getting harsh.",
            .bassDb = 1.0f, .restore = 0.5f, .gainDb = 0, .curve = Curve::triode, .asymmetry = 0.2f, .biasShift = 0.12f,
            .roundingHz = 18000, .roundingDrive = 0.6f });
        set (StyleID::hotTube, { .name = "Hot Tube", .family = tube,
            .description = "Two tubes in a row. Creamy overdrive that keeps the note.",
            .bassDb = -1.5f, .midDb = 2.0f, .midHz = 900, .gainDb = 3, .curve = Curve::triode, .asymmetry = 0.2f, .biasShift = 0.18f,
            .sag = 0.12f, .secondDb = 8, .secondCurve = Curve::triode, .secondAsymmetry = 0.15f,
            .roundingHz = 13000, .roundingDrive = 0.8f });
        set (StyleID::brokenTube, { .name = "Broken Tube", .family = tube,
            .description = "Starved and badly biased. It chokes on peaks and spits on the way back.",
            .bassDb = -2.0f, .gainDb = 4, .curve = Curve::triode, .asymmetry = 0.6f, .biasShift = 0.9f, .sag = 0.5f,
            .secondDb = 6, .secondCurve = Curve::pentode, .secondAsymmetry = -0.3f, .roundingHz = 11000, .roundingDrive = 0.6f });

        // ---- Tape ----
        set (StyleID::masterTape, { .name = "Master Tape", .family = tape,
            .description = "Fast, wide tape. Glues a mix and rounds the peaks.",
            .bassDb = 0.8f, .trebleDb = 4.0f, .restore = 1.0f, .bassHz = 70, .gainDb = -4, .hysteresis = 0.25f,
            .curve = Curve::tape, .roundingHz = 20000, .roundingDrive = 0.5f });
        set (StyleID::warmTape, { .name = "Warm Tape", .family = tape,
            .description = "Slower tape. A low bump, soft highs, and transients that lean back.",
            .bassDb = 2.5f, .trebleDb = 7.0f, .restore = 0.9f, .bassHz = 90, .trebleHz = 3000, .gainDb = -1, .hysteresis = 0.45f,
            .curve = Curve::tape, .roundingHz = 15000, .roundingDrive = 1.0f });
        set (StyleID::hotTape, { .name = "Hot Tape", .family = tape,
            .description = "The needles in the red. Squashed drums, thick guitars.",
            .bassDb = 2.0f, .trebleDb = 7.0f, .restore = 0.85f, .bassHz = 90, .trebleHz = 2800, .gainDb = 6, .hysteresis = 0.6f,
            .curve = Curve::tape, .asymmetry = 0.04f, .roundingHz = 13000, .roundingDrive = 1.2f });
        set (StyleID::cassette, { .name = "Cassette", .family = tape,
            .description = "A four-track from the attic. Narrow, crunchy, dull on top.",
            .bassDb = -2.0f, .trebleDb = 9.0f, .midDb = 2.0f, .midHz = 1200, .restore = 0.9f, .trebleHz = 2000, .gainDb = 3,
            .hysteresis = 0.8f, .curve = Curve::tape, .asymmetry = 0.1f, .biasShift = 0.1f, .roundingHz = 7500, .roundingDrive = 0.8f });

        // ---- Transformers ----
        set (StyleID::nickelIron, { .name = "Nickel Iron", .family = iron,
            .description = "A clean input transformer. Only the deepest notes gain colour.",
            .gainDb = -8, .core = 0.5f, .hysteresis = 0.15f, .curve = Curve::soft });
        set (StyleID::steelIron, { .name = "Steel Iron", .family = iron,
            .description = "Thickens bass and kick so that small speakers can play them.",
            .bassDb = 1.0f, .gainDb = -3, .core = 0.8f, .hysteresis = 0.35f, .curve = Curve::soft, .asymmetry = 0.04f });
        set (StyleID::heavyIron, { .name = "Heavy Iron", .family = iron,
            .description = "An overloaded transformer. Growling lows under fairly clean mids.",
            .bassDb = 4.0f, .gainDb = 0, .core = 1.0f, .hysteresis = 0.6f, .curve = Curve::germanium, .asymmetry = 0.08f,
            .roundingHz = 15000, .roundingDrive = 0.4f });

        // ---- Amps ----
        set (StyleID::americanClean, { .name = "American Clean", .family = amp,
            .description = "Scooped and sparkling, breaks up when you dig in.",
            .bassDb = 2.0f, .trebleDb = 3.0f, .midDb = -4.0f, .midHz = 500, .gainDb = 0, .curve = Curve::triode, .asymmetry = 0.15f,
            .biasShift = 0.1f, .sag = 0.2f, .secondDb = 3, .secondCurve = Curve::pentode, .roundingHz = 9000 });
        set (StyleID::americanCrunch, { .name = "American Crunch", .family = amp,
            .description = "A small tweed combo turned all the way up.",
            .bassDb = -1.0f, .midDb = 3.0f, .midHz = 700, .gainDb = 5, .curve = Curve::triode, .asymmetry = 0.3f, .biasShift = 0.3f,
            .sag = 0.4f, .secondDb = 8, .secondCurve = Curve::pentode, .secondAsymmetry = 0.1f, .roundingHz = 6500, .roundingDrive = 0.3f });
        set (StyleID::britishCrunch, { .name = "British Crunch", .family = amp,
            .description = "Upper-mid bark. Rhythm guitar that sits in front of the drums.",
            .bassDb = -3.0f, .trebleDb = 3.0f, .midDb = 4.0f, .midHz = 1200, .gainDb = 6, .curve = Curve::triode, .asymmetry = 0.2f,
            .biasShift = 0.15f, .sag = 0.2f, .secondDb = 10, .secondCurve = Curve::pentode, .roundingHz = 7000 });
        set (StyleID::britishLead, { .name = "British Lead", .family = amp,
            .description = "The same amp with the gain up: long, singing notes.",
            .bassDb = -6.0f, .trebleDb = 2.0f, .midDb = 6.0f, .midHz = 1000, .gainDb = 12, .curve = Curve::triode, .asymmetry = 0.25f,
            .biasShift = 0.2f, .sag = 0.25f, .secondDb = 14, .secondCurve = Curve::pentode, .secondAsymmetry = 0.08f, .roundingHz = 6000 });
        set (StyleID::modernGain, { .name = "Modern High Gain", .family = amp,
            .description = "Tight lows, a wall of gain, scooped enough for a dense mix.",
            .bassDb = -10.0f, .trebleDb = 4.0f, .midDb = 3.0f, .midHz = 1600, .bassHz = 180, .gainDb = 18, .curve = Curve::pentode,
            .asymmetry = 0.12f, .biasShift = 0.05f, .secondDb = 18, .secondCurve = Curve::hard, .secondAsymmetry = 0.05f, .roundingHz = 5500 });

        // ---- Clippers ----
        set (StyleID::softClip, { .name = "Soft Clip", .family = clip,
            .description = "A plain rounded clipper with no colour of its own.", .curve = Curve::soft });
        set (StyleID::hardClip, { .name = "Hard Clip", .family = clip,
            .description = "Cuts peaks flat. Loud drums, square basses.", .curve = Curve::hard });

        // ---- Effects ----
        set (StyleID::fold, { .name = "Fold", .family = effect,
            .description = "Peaks fold back instead of clipping. Metallic and vocal; try Drive with an LFO.",
            .gainDb = 2, .curve = Curve::fold });
        set (StyleID::rectify, { .name = "Rectify", .family = effect,
            .description = "Flips the lower half of the wave up: an octave above, with grit.",
            .gainDb = 2, .curve = Curve::soft });
        set (StyleID::crush, { .name = "Crush", .family = effect,
            .description = "Fewer bits and a lower sample rate, further down the more you drive it.",
            .gainDb = -6, .curve = Curve::hard });
        set (StyleID::smear, { .name = "Smear", .family = effect,
            .description = "Smudges the sound over time, like wet paint. Drive sets how far.",
            .gainDb = -4, .curve = Curve::soft, .asymmetry = 0.1f });
        set (StyleID::drop, { .name = "Drop", .family = effect,
            .description = "Adds the sound an octave down and distorts both together.",
            .gainDb = 3, .curve = Curve::transistor, .asymmetry = 0.1f, .roundingHz = 12000 });
        return s;
    }
}

const StyleSpec& getStyle (StyleID id)
{
    static const auto styles = makeStyles();
    return styles[(size_t) id];
}

juce::StringArray getStyleNames()
{
    juce::StringArray names;
    for (int i = 0; i < kNumStyles; ++i)
        names.add (getStyle (i).name);
    return names;
}

const char* getFamilyName (Family f)
{
    constexpr const char* names[] { "Desks & Preamps", "Tubes", "Tape", "Transformers", "Amps", "Clippers", "Effects" };
    return names[(int) f];
}

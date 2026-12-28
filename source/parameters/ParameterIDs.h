/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "../utils/Constants.h"
#include <juce_core/juce_core.h>
#include <algorithm>
#include <array>
#include <cmath>

/** All parameters in one place: the layout, the engine, the modulation and the
    window read their ranges, names and units from here. */
namespace Params
{
    enum class Unit { percent, dB, hertz, pan, bias, tilt, dynamics, milliseconds, degrees, plain };

    /** A continuous control. `skew` as in juce::NormalisableRange. */
    struct Spec
    {
        const char* id;
        const char* name;
        float min, max, def, skew;
        Unit unit;

        float toNormalised (float value) const noexcept
        {
            const float t = std::clamp ((value - min) / (max - min), 0.0f, 1.0f);
            return isLog() ? std::log (std::clamp (value, min, max) / min) / std::log (max / min)
                           : (skew == 1.0f ? t : std::pow (t, skew));
        }
        float fromNormalised (float t) const noexcept
        {
            t = std::clamp (t, 0.0f, 1.0f);
            return isLog() ? min * std::pow (max / min, t)
                           : min + (max - min) * (skew == 1.0f ? t : std::pow (t, 1.0f / skew));
        }
        bool isLog() const noexcept { return skew == 0.0f; }    // 0 stands for a logarithmic range
    };

    // ---- One band ----
    enum BandControl
    {
        drive, drivePan, bias, lowCut, tone, highCut, dynamics, feedback, feedbackFreq,
        bass, mid, treble, presence, mix, level, pan, numBandControls
    };

    inline constexpr std::array<Spec, numBandControls> kBand { {
        { "drive",    "Drive",          0.0f,    100.0f,   20.0f,    1.0f, Unit::percent },
        { "drivepan", "Drive Balance",  -100.0f, 100.0f,   0.0f,     1.0f, Unit::pan },
        { "bias",     "Bias",           -100.0f, 100.0f,   0.0f,     1.0f, Unit::bias },
        { "lowcut",   "Low Cut",        20.0f,   2000.0f,  20.0f,    0.0f, Unit::hertz },
        { "tone",     "Tone",           -100.0f, 100.0f,   0.0f,     1.0f, Unit::tilt },
        { "highcut",  "High Cut",       500.0f,  20000.0f, 20000.0f, 0.0f, Unit::hertz },
        { "dynamics", "Dynamics",       -100.0f, 100.0f,   0.0f,     1.0f, Unit::dynamics },
        { "feedback", "Feedback",       0.0f,    100.0f,   0.0f,     1.0f, Unit::percent },
        { "fbfreq",   "Feedback Freq",  30.0f,   5000.0f,  220.0f,   0.0f, Unit::hertz },
        { "bass",     "Bass",           -12.0f,  12.0f,    0.0f,     1.0f, Unit::dB },
        { "mid",      "Mid",            -12.0f,  12.0f,    0.0f,     1.0f, Unit::dB },
        { "treble",   "Treble",         -12.0f,  12.0f,    0.0f,     1.0f, Unit::dB },
        { "presence", "Presence",       -12.0f,  12.0f,    0.0f,     1.0f, Unit::dB },
        { "mix",      "Mix",            0.0f,    100.0f,   100.0f,   1.0f, Unit::percent },
        { "level",    "Level",          -36.0f,  24.0f,    0.0f,     1.0f, Unit::dB },
        { "pan",      "Pan",            -100.0f, 100.0f,   0.0f,     1.0f, Unit::pan },
    } };

    enum BandSwitch { on, slam, bump, steep, solo, mute, numBandSwitches };
    struct SwitchSpec { const char* id; const char* name; bool def; };
    inline constexpr std::array<SwitchSpec, numBandSwitches> kBandSwitches { {
        { "on", "On", true }, { "slam", "Slam", false }, { "bump", "Bump", false },
        { "steep", "Steep", false }, { "solo", "Solo", false }, { "mute", "Mute", false },
    } };
    inline constexpr const char* kStyle = "style";

    inline juce::String band (int index, const char* id) { return "b" + juce::String (index + 1) + "_" + id; }
    inline juce::String band (int index, BandControl c)  { return band (index, kBand[(size_t) c].id); }
    inline juce::String band (int index, BandSwitch s)   { return band (index, kBandSwitches[(size_t) s].id); }

    // ---- Crossovers ----
    inline constexpr std::array<float, Constants::kMaxCrossovers> kCrossoverDefaults { 120.0f, 400.0f, 1200.0f, 3500.0f, 9000.0f };
    inline constexpr Spec kCrossover { "freq", "Crossover", 30.0f, 16000.0f, 1000.0f, 0.0f, Unit::hertz };
    inline juce::String crossoverFreq (int index)  { return "x" + juce::String (index + 1) + "_freq"; }
    inline juce::String crossoverSlope (int index) { return "x" + juce::String (index + 1) + "_slope"; }
    inline juce::StringArray slopeNames() { return { "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct" }; }
    /** Index into the filter's own slope list. */
    inline int filterSlope (int choice) { constexpr int map[] { 0, 1, 3, 5 }; return map[std::clamp (choice, 0, 3)]; }

    // ---- Whole plugin ----
    enum GlobalControl { inputGain, outputGain, globalMix, numGlobalControls };
    inline constexpr std::array<Spec, numGlobalControls> kGlobal { {
        { "input_gain",  "Input",  -36.0f, 36.0f,  0.0f,   1.0f, Unit::dB },
        { "output_gain", "Output", -36.0f, 36.0f,  0.0f,   1.0f, Unit::dB },
        { "mix",         "Mix",    0.0f,   100.0f, 100.0f, 1.0f, Unit::percent },
    } };
    inline constexpr const char* kNumBands    = "bands";
    inline constexpr const char* kAutoGain    = "auto_gain";
    inline constexpr const char* kQuality     = "quality";
    inline constexpr const char* kLinearPhase = "linear_phase";
    inline constexpr const char* kChannelMode = "channel_mode";
    inline constexpr const char* kDelta       = "delta";
    inline constexpr const char* kBypass      = "bypass";
    inline juce::StringArray qualityNames()     { return { "Off", "2x", "4x (Good)", "8x", "16x (Superb)" }; }
    inline juce::StringArray channelModeNames() { return { "Left/Right", "Mid/Side" }; }

    // ---- Modulation sources ----
    inline constexpr Spec kLfoRate   { "rate",   "Rate",   0.01f, 200.0f, 1.0f,  0.0f, Unit::hertz };
    inline constexpr Spec kLfoPhase  { "phase",  "Phase",  0.0f,  360.0f, 0.0f,  1.0f, Unit::degrees };
    inline constexpr Spec kLfoSmooth { "smooth", "Smooth", 0.0f,  100.0f, 0.0f,  1.0f, Unit::percent };
    inline juce::String lfo (int index, const char* id) { return "lfo" + juce::String (index + 1) + "_" + id; }
    inline juce::String lfoStep (int index, int step)   { return lfo (index, "step") + juce::String (step + 1); }
    inline juce::StringArray lfoShapes()    { return { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random", "Drift", "Steps" }; }
    inline juce::StringArray lfoDivisions() { return { "8 bars", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16", "1/32",
                                                       "1/2 D", "1/4 D", "1/8 D", "1/16 D", "1/2 T", "1/4 T", "1/8 T", "1/16 T" }; }
    inline double divisionInQuarters (int choice)
    {
        constexpr double q[] { 32, 16, 8, 4, 2, 1, 0.5, 0.25, 0.125, 3, 1.5, 0.75, 0.375, 4.0 / 3, 2.0 / 3, 1.0 / 3, 1.0 / 6 };
        return q[std::clamp (choice, 0, 16)];
    }

    inline constexpr Spec kFollowAttack  { "attack",  "Attack",  0.5f, 500.0f,  5.0f,   0.0f, Unit::milliseconds };
    inline constexpr Spec kFollowRelease { "release", "Release", 5.0f, 3000.0f, 150.0f, 0.0f, Unit::milliseconds };
    inline constexpr Spec kFollowGain    { "gain",    "Gain",    -24.0f, 24.0f, 0.0f,   1.0f, Unit::dB };
    inline juce::String follower (int index, const char* id) { return "ef" + juce::String (index + 1) + "_" + id; }
    inline juce::StringArray followerInputs() { return { "Input", "Band 1", "Band 2", "Band 3", "Band 4", "Band 5", "Band 6", "Sidechain" }; }

    inline constexpr Spec kEnvThreshold { "threshold", "Threshold", -60.0f, 0.0f,    -24.0f, 1.0f, Unit::dB };
    inline constexpr Spec kEnvAttack    { "attack",    "Attack",    0.5f,   5000.0f, 5.0f,   0.0f, Unit::milliseconds };
    inline constexpr Spec kEnvDecay     { "decay",     "Decay",     1.0f,   5000.0f, 200.0f, 0.0f, Unit::milliseconds };
    inline constexpr Spec kEnvSustain   { "sustain",   "Sustain",   0.0f,   100.0f,  50.0f,  1.0f, Unit::percent };
    inline constexpr Spec kEnvRelease   { "release",   "Release",   1.0f,   5000.0f, 300.0f, 0.0f, Unit::milliseconds };
    inline juce::String envelope (int index, const char* id) { return "eg" + juce::String (index + 1) + "_" + id; }
    inline juce::StringArray envelopeTriggers() { return { "MIDI notes", "Input", "Band 1", "Band 2", "Band 3", "Band 4", "Band 5", "Band 6", "Sidechain" }; }

    inline constexpr Spec kPadX { "pad_x", "Pad X", -1.0f, 1.0f, 0.0f, 1.0f, Unit::plain };
    inline constexpr Spec kPadY { "pad_y", "Pad Y", -1.0f, 1.0f, 0.0f, 1.0f, Unit::plain };

    enum Source
    {
        noSource, lfo1, lfo2, lfo3, lfo4, follow1, follow2, envelope1, envelope2, padX, padY,
        velocity, modWheel, pitchBend, aftertouch, keyTrack, numSources
    };
    inline juce::StringArray sourceNames()
    {
        return { "None", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Follower 1", "Follower 2", "Envelope 1", "Envelope 2",
                 "Pad X", "Pad Y", "Velocity", "Mod Wheel", "Pitch Bend", "Aftertouch", "Key" };
    }

    // ---- Modulation targets: every continuous control has a fixed number ----
    inline constexpr int kFirstCrossover = Constants::kMaxBands * numBandControls;
    inline constexpr int kFirstGlobal    = kFirstCrossover + Constants::kMaxCrossovers;
    inline constexpr int kFirstLfoRate   = kFirstGlobal + numGlobalControls;
    inline constexpr int kNumTargets     = kFirstLfoRate + Constants::kNumLfos;

    inline constexpr int bandTarget (int band, int control) { return band * numBandControls + control; }

    inline const Spec& targetSpec (int target)
    {
        if (target < kFirstCrossover) return kBand[(size_t) (target % numBandControls)];
        if (target < kFirstGlobal)    return kCrossover;
        if (target < kFirstLfoRate)   return kGlobal[(size_t) (target - kFirstGlobal)];
        return kLfoRate;
    }
    inline juce::String targetID (int target)
    {
        if (target < kFirstCrossover) return band (target / numBandControls, kBand[(size_t) (target % numBandControls)].id);
        if (target < kFirstGlobal)    return crossoverFreq (target - kFirstCrossover);
        if (target < kFirstLfoRate)   return kGlobal[(size_t) (target - kFirstGlobal)].id;
        return lfo (target - kFirstLfoRate, "rate");
    }
    inline juce::String targetName (int target)
    {
        if (target < kFirstCrossover) return "Band " + juce::String (target / numBandControls + 1) + " " + targetSpec (target).name;
        if (target < kFirstGlobal)    return "Crossover " + juce::String (target - kFirstCrossover + 1);
        if (target < kFirstLfoRate)   return targetSpec (target).name;
        return "LFO " + juce::String (target - kFirstLfoRate + 1) + " Rate";
    }
    inline int findTarget (const juce::String& parameterID)
    {
        for (int t = 0; t < kNumTargets; ++t)
            if (targetID (t) == parameterID)
                return t;
        return -1;
    }

    inline juce::String slot (int index, const char* id) { return "mod" + juce::String (index + 1) + "_" + id; }

    juce::String format (Unit unit, float value);
    float parse (Unit unit, const juce::String& text);
}

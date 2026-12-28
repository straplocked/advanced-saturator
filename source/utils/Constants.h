/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

namespace Constants
{
    constexpr int kMaxBands = 6;
    constexpr int kMaxCrossovers = kMaxBands - 1;

    // Names used by the crossover code, which comes from Advanced MB
    constexpr int kMaxRegions = kMaxBands + 1;
    constexpr int kMaxRegionCrossovers = kMaxRegions - 1;

    constexpr float kMinFrequency = 20.0f;
    constexpr float kMaxFrequency = 20000.0f;
    constexpr float kMinBandRatio = 1.12f;      // neighbouring crossovers stay this far apart

    /** Controls and modulation move once per tick, on a grid that does not
        depend on the host's buffer size. Gains are ramped in between. */
    constexpr int kTickSamples = 32;

    constexpr float kMinDriveDb = -12.0f;       // Drive at 0 %
    constexpr float kMaxDriveDb = 36.0f;        // Drive at 100 %
    constexpr float kSlamDb = 20.0f;
    constexpr float kReferenceDb = -18.0f;      // level (RMS) the automatic gain is set for

    constexpr int kNumLfos = 4;
    constexpr int kNumLfoSteps = 8;
    constexpr int kNumFollowers = 2;
    constexpr int kNumEnvelopes = 2;
    constexpr int kNumSlots = 16;

    // Displays
    constexpr float kAnalyzerMinDB = -90.0f;
    constexpr float kAnalyzerMaxDB = 6.0f;
    constexpr float kDefaultAnalyzerSmoothing = 0.75f;
    constexpr int kFFTOrder = 12;
    constexpr int kFFTSize = 1 << kFFTOrder;
    constexpr int kUITimerHz = 30;
    constexpr float kMeterSilenceDB = -100.0f;
    constexpr int kMeterWidth = 20;
    constexpr int kMeterLabelHeight = 14;

    constexpr int kDefaultEditorWidth = 1120;
    constexpr int kDefaultEditorHeight = 700;
    constexpr int kMinEditorWidth = 980;
    constexpr int kMinEditorHeight = 600;
    constexpr int kMaxEditorWidth = 2400;
    constexpr int kMaxEditorHeight = 1500;
}

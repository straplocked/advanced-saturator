/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "../parameters/Settings.h"
#include "DelayLine.h"
#include "StyleKernel.h"
#include <pfs_core/pfs_core.h>
#include <array>
#include <vector>

/** A value that moves in a straight line from one tick to the next. */
struct Ramp
{
    float from = 0, to = 0;
    void aim (float target) noexcept { from = to; to = target; }
    void snap (float value) noexcept { from = to = value; }
    float at (float t) const noexcept { return from + t * (to - from); }
    bool rests() const noexcept { return from == to; }
};

/**
 * One frequency band: everything between the crossover and the sum.
 *
 *   dynamics -> low cut -> tone -> [oversampled: style + feedback] -> high cut -> EQ -> mix, level, pan
 *
 * The engine runs the oversampling for all bands at once, so the work is split
 * into before(), oversampled() and after(). All of them take at most what is
 * left of the current tick; `tickPosition` says where in the tick they start.
 */
class BandProcessor
{
public:
    void prepare (double sampleRate, int maxFactor, int maxLatency);
    void reset() noexcept;
    void setOversampling (int factor, int latencySamples) noexcept;

    struct Controls
    {
        std::array<float, Params::numBandControls> values {};       // in units
        StyleID style = StyleID::warmTube;
        bool on = true, slam = false, bump = false, steep = false, audible = true, autoGain = true;
        float referenceDb = Constants::kReferenceDb;    // level this band is expected to have
    };
    /** Start of a tick. `snap`: jump there, as after a reset. */
    void setControls (const Controls&, bool snap) noexcept;

    void before (float* const* audio, int channels, int n, int tickPosition) noexcept;
    void oversampled (float* const* audio, int channels, int n, int tickPosition) noexcept;
    /** Leaves the band's output in `audio` and its unprocessed, equally late signal in `dry`. */
    void after (float* const* audio, float* const* dry, int channels, int n, int tickPosition) noexcept;

    /** Peak in front of the band since the last call. */
    float takeInputPeak() noexcept { return std::exchange (inputPeak, 0.0f); }
    /** Peak of what went into the style; 1 is where it saturates. */
    float takeDrivenPeak() noexcept { return std::exchange (drivenPeak, 0.0f); }
    float getDynamicsDb() const noexcept { return dynamicsDb; }

private:
    /** A filter that recalculates only when a setting changes. */
    struct Filter
    {
        std::array<pfs::SVFFilter, 2> channels;
        float hz = -1, q = -1, db = -1;
        bool active = false;
        void prepare (double rate) { for (auto& f : channels) f.prepare (rate); hz = -1; }
        void reset() { for (auto& f : channels) f.reset(); }
        void set (pfs::FilterType type, float newHz, float newQ, float newDb) noexcept;
    };
    /** Short all-passes in a row: smudges transients (style "Smear"). */
    struct Smearer
    {
        std::array<std::vector<float>, 4> lines;
        std::array<int, 4> positions {};
        void prepare (double rate, float spread);
        void reset() noexcept;
        float process (float x, float feedback) noexcept;
    };
    /** Plays the last moments at half speed with two overlapping heads (style "Drop"). */
    struct OctaveDown
    {
        std::vector<float> line;
        int write = 0;
        float phase = 0;
        void prepare (double rate);
        void reset() noexcept;
        float process (float x) noexcept;
    };

    float tickPhase (int position, float step) const noexcept { return (float) position * step; }

    double rate = 48000.0;
    int factor = 1, latency = 0;
    float dynamicsAttack = 0, dynamicsRelease = 0, followRelease = 0;

    Controls now;
    std::array<StyleKernel, 2> kernels, fading;     // per channel; `fading` is the style before
    float styleFade = 1.0f, fadeStep = 0.001f;      // 1: only the new style

    Filter lowCut, tone, highCut1, highCut2, highCut3, bass, mid, treble, presence;
    std::array<Smearer, 2> smearers;
    std::array<OctaveDown, 2> octaves;
    std::array<DelayLine, 2> dryDelay;

    std::array<Ramp, 2> driveGain, oldDriveGain, levelGain;
    Ramp makeup, oldMakeup, mix, on, audible, lowCutAmount, highCutAmount, steepAmount, toneGain;
    Ramp feedbackGain, feedbackDelay, smearAmount, dropAmount, dynamicsAmount;
    float slamDb = 0, bumpQ = 0.7071f;

    std::array<std::vector<float>, 2> feedbackLine;
    std::array<float, 2> feedbackLow {}, feedbackDc {};
    int feedbackWrite = 0;
    float feedbackTone = 1, feedbackDcCoef = 0;
    float presenceEnvelope = 0;     // is anything playing?

    std::array<std::array<float, Constants::kTickSamples>, 2> waiting {};    // delayed dry signal of this segment
    float dynamicsEnvelope = 0, dynamicsDb = 0;
    float inputPeak = 0, drivenPeak = 0;
};

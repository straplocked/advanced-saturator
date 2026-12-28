/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "SaturationStyles.h"
#include <array>
#include <cmath>

/** The curves as tables, so that every stage costs the same whatever its shape. */
class CurveTable
{
public:
    explicit CurveTable (Curve);

    float operator() (float x) const noexcept
    {
        // The whole number line fits: t = x / (1 + |x|) is within -1 .. 1
        const float t = x / (1.0f + std::abs (x));
        const float p = (t + 1.0f) * (0.5f * (float) kSize);
        const int i = std::min ((int) p, kSize - 1);
        const float f = p - (float) i;
        return values[(size_t) i] + f * (values[(size_t) i + 1] - values[(size_t) i]);
    }

    /** The exact curve that the table samples. */
    static double evaluate (Curve, double x);
    static const CurveTable& get (Curve);

private:
    static constexpr int kSize = 8192;
    std::array<float, (size_t) kSize + 1> values;
};

/**
 * One saturation style for one channel, at the oversampled rate.
 *
 * Voicing -> transformer core -> magnetic memory -> stage with moving bias and
 * sagging supply -> optional second stage -> treble rounding -> voicing undone.
 *
 * Holds nothing but filter and envelope states, so it can be copied to fade
 * from one style to another. The window uses the same class to draw the curve
 * and the harmonics: what you see is what the audio goes through.
 */
class StyleKernel
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setStyle (StyleID) noexcept;
    StyleID getStyleID() const noexcept { return id; }

    /** Per tick. `gainDb`: Drive as gain; `bias`: -1 .. 1. */
    void setDrive (float gainDb, float bias) noexcept;

    /** `gain` is the linear gain into the style, including getStyleGain(). */
    float process (float x, float gain) noexcept
    {
        x *= gain;
        if (voiced)
        {
            x = preBass.process (x);
            x = preTreble.process (x);
            x = preMid.process (x);
        }
        if (coreAmount > 0.0f)
        {
            // What the core stores: mostly bass. It runs out of room first.
            flux += fluxCoef * (x - flux);
            const float drive = 1.0f + 2.5f * coreAmount;
            x += coreAmount * ((*softTable) (flux * drive) / drive - flux);
        }
        if (memory > 0.0f)
        {
            // Bouc-Wen: moves with the input, and falls behind on every turn
            const float dx = std::clamp (x - lastIn, -0.5f, 0.5f);
            lastIn = x;
            magnet += dx * (1.0f - magnet * magnet * (dx * magnet > 0.0f ? 1.0f : 0.35f));
            magnet = std::clamp (magnet, -1.0f, 1.0f);
            x += memory * 0.6f * (magnet - (*softTable) (x));
        }

        const float loud = std::abs (x);
        envelope += (loud > envelope ? envAttack : envRelease) * (loud - envelope);
        const float heat = std::min (envelope, 2.0f);
        const float shift = restingPoint + shiftAmount * heat;
        x /= 1.0f + sagAmount * heat;

        switch (special)
        {
            case Special::none:    x = (*first) (x + shift) - (*first) (shift); break;
            case Special::rectify: x = rectify (x, shift); break;
            case Special::crush:   x = crush (x); break;
        }
        if (secondGain > 0.0f)
        {
            x = coupling.process (x);
            x = secondRest - (*second) (secondShift - x * secondGain);  // turned over in between, as in a real amp, and back
        }
        x = blocker.process (x);
        if (rounding < 1.0f)
            x = rounded += rounding * (x - rounded);
        if (restored)
        {
            x = postBass.process (x);
            x = postTreble.process (x);
            x = postMid.process (x);
        }
        return x;
    }

    float getStyleGain() const noexcept { return styleGain; }
    /** Gain of a very quiet signal, without the gain into the style. */
    float getSmallSignalGain() const noexcept;

private:
    /** Low or high shelf, or bell, as a state variable filter. */
    struct Filter
    {
        float a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0, s1 = 0, s2 = 0;
        void bell (double hz, double q, double db, double rate) noexcept;
        void lowShelf (double hz, double db, double rate) noexcept;
        void highShelf (double hz, double db, double rate) noexcept;
        void reset() noexcept { s1 = s2 = 0; }
        float process (float x) noexcept
        {
            const float v3 = x - s2;
            const float v1 = a1 * s1 + a2 * v3;
            const float v2 = s2 + a2 * s1 + a3 * v3;
            s1 = 2.0f * v1 - s1;
            s2 = 2.0f * v2 - s2;
            return m0 * x + m1 * v1 + m2 * v2;
        }
    private:
        void set (double g, double k) noexcept;
    };
    struct HighPass
    {
        float coef = 0, state = 0;
        void reset() noexcept { state = 0; }
        float process (float x) noexcept
        {
            state += coef * (x - state);
            return x - state;
        }
    };
    enum class Special { none, rectify, crush };

    float rectify (float x, float shift) const noexcept
    {
        // Squaring near zero avoids the corner of |x|, which would alias
        const float flipped = std::sqrt (x * x + 1.0e-4f) - 0.01f;
        return (*softTable) (1.2f * flipped + 0.5f * x + shift) - (*softTable) (shift);
    }
    float crush (float x) noexcept
    {
        holdPhase += holdStep;
        if (holdPhase >= 1.0f)
        {
            holdPhase -= std::floor (holdPhase);
            const float limited = std::clamp (x, -1.0f, 1.0f);
            held = std::round (limited * crushLevels) / crushLevels;
        }
        return held;
    }

    const CurveTable* softTable = &CurveTable::get (Curve::soft);
    const CurveTable* first = softTable;
    const CurveTable* second = softTable;

    StyleID id = StyleID::warmTube;
    double rate = 48000.0;
    float driveDb = 0.0f, userBias = 0.0f;

    bool voiced = false, restored = false;
    Filter preBass, preTreble, preMid, postBass, postTreble, postMid;
    float styleGain = 1.0f;
    float coreAmount = 0, fluxCoef = 0, flux = 0;
    float memory = 0, magnet = 0, lastIn = 0;
    float restingPoint = 0, shiftAmount = 0, sagAmount = 0;
    float envelope = 0, envAttack = 0, envRelease = 0;
    Special special = Special::none;
    float secondGain = 0, secondShift = 0, secondRest = 0;
    HighPass coupling, blocker;
    float rounding = 1, rounded = 0;
    float holdPhase = 1, holdStep = 1, held = 0, crushLevels = 128;
};

/** How loud each style comes out for a given level going in, measured once
    with noise. Auto Gain takes its corrections from here. */
class StyleLoudness
{
public:
    static const StyleLoudness& get();

    /** dB to add behind the style so that a signal at `inputDb` (RMS), driven by
        `driveDb`, comes out as loud as it went in. */
    float makeupDb (StyleID, float inputDb, float driveDb) const noexcept;

private:
    StyleLoudness();
    static constexpr float kFirst = -60.0f, kStep = 4.0f;
    static constexpr int kPoints = 27;      // up to +44 dB
    std::array<std::array<float, kPoints>, kNumStyles> output;
};

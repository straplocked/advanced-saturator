/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "StyleKernel.h"
#include "../utils/MathUtils.h"
#include <juce_dsp/juce_dsp.h>
#include <memory>

namespace
{
    constexpr double pi = juce::MathConstants<double>::pi;

    /** Slope 1 at zero, 1 at infinity; the larger p, the later and harder it bends. */
    double knee (double x, double p) { return x / std::pow (1.0 + std::pow (std::abs (x), p), 1.0 / p); }

    float onePole (double hz, double rate) { return (float) (1.0 - std::exp (-2.0 * pi * hz / rate)); }
}

//==============================================================================
double CurveTable::evaluate (Curve curve, double x)
{
    switch (curve)
    {
        case Curve::soft:       return std::tanh (x);
        // The grid gives in gently on one side, the current runs out on the other
        case Curve::triode:     return x > 0 ? knee (x, 1.5) : 0.85 * knee (x / 0.85, 2.6);
        case Curve::pentode:    return knee (x, 3.2);
        case Curve::transistor: return x > 0 ? knee (x, 2.4) : 0.92 * knee (x / 0.92, 3.6);
        // Bends early and never quite stops
        case Curve::germanium:  return 0.5 * std::asinh (1.4 * x) / 1.4 + 0.5 * std::tanh (x) / (1.0 + 0.02 * std::abs (x));
        case Curve::tape:       return knee (x, 2.0);
        case Curve::hard:       return knee (x, 12.0);
        // Folds twice as it gets louder, then settles, so that it never turns to noise
        case Curve::fold:
        {
            const double m = std::abs (x);
            const double reach = 9.0 * std::tanh (m / 9.0);
            return std::copysign (std::sin (reach) * (m < pi / 2 ? 1.0 : 0.92), x);
        }
    }
    return x;
}

CurveTable::CurveTable (Curve curve)
{
    for (int i = 0; i <= kSize; ++i)
    {
        const double t = std::clamp (2.0 * i / kSize - 1.0, -1.0 + 1.0e-7, 1.0 - 1.0e-7);
        double y = evaluate (curve, t / (1.0 - std::abs (t)));
        if (curve == Curve::germanium)
            y = std::clamp (y, -1.6, 1.6);
        values[(size_t) i] = (float) y;
    }
}

const CurveTable& CurveTable::get (Curve curve)
{
    static const auto tables = []
    {
        std::array<std::unique_ptr<const CurveTable>, 8> all;
        for (size_t i = 0; i < all.size(); ++i)
            all[i] = std::make_unique<const CurveTable> ((Curve) i);
        return all;
    }();
    return *tables[(size_t) curve];
}

//==============================================================================
void StyleKernel::Filter::set (double g, double k) noexcept
{
    a1 = (float) (1.0 / (1.0 + g * (g + k)));
    a2 = (float) (g * a1);
    a3 = (float) (g * a2);
}

void StyleKernel::Filter::bell (double hz, double q, double db, double sampleRate) noexcept
{
    const double A = std::pow (10.0, db / 40.0), k = 1.0 / (q * A);
    set (std::tan (pi * std::min (hz, 0.45 * sampleRate) / sampleRate), k);
    m0 = 1; m1 = (float) (k * (A * A - 1.0)); m2 = 0;
}

void StyleKernel::Filter::lowShelf (double hz, double db, double sampleRate) noexcept
{
    const double A = std::pow (10.0, db / 40.0), k = 1.0 / 0.6;
    set (std::tan (pi * std::min (hz, 0.45 * sampleRate) / sampleRate) / std::sqrt (A), k);
    m0 = 1; m1 = (float) (k * (A - 1.0)); m2 = (float) (A * A - 1.0);
}

void StyleKernel::Filter::highShelf (double hz, double db, double sampleRate) noexcept
{
    const double A = std::pow (10.0, db / 40.0), k = 1.0 / 0.6;
    set (std::tan (pi * std::min (hz, 0.45 * sampleRate) / sampleRate) * std::sqrt (A), k);
    m0 = (float) (A * A); m1 = (float) (k * (1.0 - A) * A); m2 = (float) (1.0 - A * A);
}

//==============================================================================
void StyleKernel::prepare (double sampleRate) noexcept
{
    rate = sampleRate;
    envAttack = onePole (120.0, rate);      // about 1.3 ms
    envRelease = onePole (2.2, rate);       // about 70 ms
    fluxCoef = onePole (90.0, rate);
    coupling.coef = onePole (18.0, rate);
    blocker.coef = onePole (6.0, rate);
    setStyle (id);
    reset();
}

void StyleKernel::reset() noexcept
{
    for (auto* f : { &preBass, &preTreble, &preMid, &postBass, &postTreble, &postMid })
        f->reset();
    coupling.reset();
    blocker.reset();
    flux = magnet = lastIn = envelope = rounded = held = 0.0f;
    holdPhase = 1.0f;
}

void StyleKernel::setStyle (StyleID newID) noexcept
{
    id = newID;
    const auto& s = getStyle (id);

    styleGain = MathUtils::dbToGain (s.gainDb);
    voiced = s.bassDb != 0.0f || s.trebleDb != 0.0f || s.midDb != 0.0f;
    restored = voiced && s.restore > 0.0f;
    preBass.lowShelf (s.bassHz, s.bassDb, rate);
    preTreble.highShelf (s.trebleHz, s.trebleDb, rate);
    preMid.bell (s.midHz, 0.7, s.midDb, rate);
    postBass.lowShelf (s.bassHz, -s.bassDb * s.restore, rate);
    postTreble.highShelf (s.trebleHz, -s.trebleDb * s.restore, rate);
    postMid.bell (s.midHz, 0.7, -s.midDb * s.restore, rate);

    coreAmount = s.core;
    memory = s.hysteresis;
    first = &CurveTable::get (s.curve);
    second = &CurveTable::get (s.secondCurve);
    shiftAmount = s.biasShift;
    sagAmount = s.sag;
    secondGain = s.secondDb > 0.0f ? MathUtils::dbToGain (s.secondDb) : 0.0f;
    secondShift = s.secondAsymmetry;
    secondRest = (*second) (secondShift);
    special = id == StyleID::rectify ? Special::rectify : id == StyleID::crush ? Special::crush : Special::none;
    setDrive (driveDb, userBias);
}

void StyleKernel::setDrive (float gainDb, float bias) noexcept
{
    driveDb = gainDb;
    userBias = bias;
    const auto& s = getStyle (id);
    restingPoint = s.asymmetry + 0.8f * bias;
    const float amount = std::clamp ((gainDb - Constants::kMinDriveDb) / (Constants::kMaxDriveDb - Constants::kMinDriveDb), 0.0f, 1.4f);
    if (s.roundingHz > 0.0f)
    {
        const double hz = s.roundingHz * std::exp2 (-s.roundingDrive * amount);
        rounding = hz < 0.4 * rate ? onePole (hz, rate) : 1.0f;
    }
    else
        rounding = 1.0f;

    if (special == Special::crush)
    {
        holdStep = (float) std::min (1.0, 40000.0 * std::exp2 (-4.6 * amount) / rate);
        crushLevels = std::exp2 (11.0f - 7.5f * std::min (amount, 1.2f));
    }
}

float StyleKernel::getSmallSignalGain() const noexcept
{
    const float h = 0.01f;
    float slope = ((*first) (restingPoint + h) - (*first) (restingPoint - h)) / (2.0f * h);
    if (secondGain > 0.0f)
        slope *= secondGain * ((*second) (secondShift + h) - (*second) (secondShift - h)) / (2.0f * h);
    return std::abs (slope);
}

//==============================================================================
const StyleLoudness& StyleLoudness::get()
{
    static const StyleLoudness loudness;
    return loudness;
}

StyleLoudness::StyleLoudness()
{
    // Noise that falls by about 4 dB per octave, like most music
    constexpr double rate = 96000.0;
    constexpr int warmUp = 3200, length = 6400;
    std::array<float, warmUp + length> noise;
    juce::Random random (1);
    float slow = 0, slower = 0;
    double power = 0;
    for (size_t i = 0; i < noise.size(); i += 2)
    {
        const float white = random.nextFloat() * 2.0f - 1.0f;
        slow += 0.25f * (white - slow);
        slower += 0.02f * (white - slower);
        noise[i] = 0.12f * white + 0.7f * slow + 3.0f * slower;
    }
    for (size_t i = 1; i < noise.size(); i += 2)
        noise[i] = 0.5f * (noise[i - 1] + (i + 1 < noise.size() ? noise[i + 1] : 0.0f));    // twice 48 kHz
    for (size_t i = warmUp; i < noise.size(); ++i)
        power += noise[i] * noise[i];
    const float normalise = (float) (1.0 / std::sqrt (power / length));

    StyleKernel kernel;
    kernel.prepare (rate);
    for (int s = 0; s < kNumStyles; ++s)
    {
        kernel.setStyle ((StyleID) s);
        for (int p = 0; p < kPoints; ++p)
        {
            const float inDb = kFirst + kStep * (float) p;
            const float gain = MathUtils::dbToGain (inDb) * normalise * kernel.getStyleGain();
            kernel.reset();
            kernel.setDrive (inDb - Constants::kReferenceDb, 0.0f);
            // The rectifier starts with a jump in DC that takes long to settle
            for (int again = 0; again < (kernel.getStyleID() == StyleID::rectify ? 3 : 0); ++again)
                for (float x : noise)
                    kernel.process (x, gain);
            double sum = 0;
            for (size_t i = 0; i < noise.size(); ++i)
            {
                const float y = kernel.process (noise[i], gain);
                if (i >= (size_t) warmUp)
                    sum += y * y;
            }
            output[(size_t) s][(size_t) p] = (float) (10.0 * std::log10 (sum / length + 1.0e-12));
        }
    }
}

float StyleLoudness::makeupDb (StyleID id, float inputDb, float driveDb) const noexcept
{
    const float p = std::clamp ((inputDb + driveDb - kFirst) / kStep, 0.0f, (float) kPoints - 1.001f);
    const int i = (int) p;
    const auto& row = output[(size_t) id];
    return inputDb - (row[(size_t) i] + (p - (float) i) * (row[(size_t) i + 1] - row[(size_t) i]));
}

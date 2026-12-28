/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "BandProcessor.h"
#include "../utils/MathUtils.h"

using MathUtils::dbToGain;
using MathUtils::gainToDb;
using pfs::FilterType;

namespace
{
    constexpr float kTickStep = 1.0f / (float) Constants::kTickSamples;
    constexpr float kNoLowCut = 20.2f, kNoHighCut = 19800.0f;

    float timeCoef (double ms, double rate) { return (float) (1.0 - std::exp (-1000.0 / (ms * rate))); }
}

//==============================================================================
void BandProcessor::Filter::set (FilterType type, float newHz, float newQ, float newDb) noexcept
{
    if (newHz == hz && newQ == q && newDb == db)
        return;
    hz = newHz; q = newQ; db = newDb;
    for (auto& f : channels)
        f.setParameters (type, hz, q, db);
}

void BandProcessor::Smearer::prepare (double sampleRate, float spread)
{
    constexpr float ms[] { 6.1f, 13.3f, 24.7f, 41.9f };
    for (size_t i = 0; i < lines.size(); ++i)
        lines[i].assign ((size_t) std::max (1.0, sampleRate * 0.001 * ms[i] * spread), 0.0f);
    reset();
}

void BandProcessor::Smearer::reset() noexcept
{
    for (auto& l : lines)
        std::fill (l.begin(), l.end(), 0.0f);
    positions.fill (0);
}

float BandProcessor::Smearer::process (float x, float g) noexcept
{
    for (size_t i = 0; i < lines.size(); ++i)
    {
        auto& cell = lines[i][(size_t) positions[i]];
        const float delayed = cell;
        cell = x + g * delayed;
        x = delayed - g * cell;
        if (++positions[i] == (int) lines[i].size())
            positions[i] = 0;
    }
    return x;
}

void BandProcessor::OctaveDown::prepare (double sampleRate)
{
    line.assign ((size_t) std::max (16.0, sampleRate * 0.07), 0.0f);
    reset();
}

void BandProcessor::OctaveDown::reset() noexcept
{
    std::fill (line.begin(), line.end(), 0.0f);
    write = 0;
    phase = 0;
}

float BandProcessor::OctaveDown::process (float x) noexcept
{
    const int size = (int) line.size();
    line[(size_t) write] = x;
    const float window = (float) (size - 4);
    // Each head falls behind by half a sample per sample, then starts over while the other covers it
    phase += 0.5f / window;
    if (phase >= 1.0f)
        phase -= 1.0f;
    float y = 0;
    for (float offset : { 0.0f, 0.5f })
    {
        float p = phase + offset;
        p -= p >= 1.0f ? 1.0f : 0.0f;
        const float back = 1.0f + p * window;
        const int whole = (int) back;
        const float f = back - (float) whole;
        int a = write - whole;       a += a < 0 ? size : 0;
        int b = a - 1;               b += b < 0 ? size : 0;
        const float fade = p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p;
        y += fade * (line[(size_t) a] + f * (line[(size_t) b] - line[(size_t) a]));
    }
    write = write + 1 == size ? 0 : write + 1;
    return y;
}

//==============================================================================
void BandProcessor::prepare (double sampleRate, int maxFactor, int maxLatency)
{
    rate = sampleRate;
    for (auto* f : { &lowCut, &tone, &highCut1, &highCut2, &highCut3, &bass, &mid, &treble, &presence })
        f->prepare (rate);
    for (auto& f : highCut1.channels)
        f.setFirstOrder (true);
    for (size_t ch = 0; ch < 2; ++ch)
    {
        smearers[ch].prepare (rate, ch == 0 ? 1.0f : 1.07f);
        octaves[ch].prepare (rate);
        dryDelay[ch].prepare (maxLatency);
        // Long enough for the lowest feedback frequency
        feedbackLine[ch].assign ((size_t) (rate * maxFactor / Params::kBand[Params::feedbackFreq].min) + 8, 0.0f);
    }
    dynamicsAttack = timeCoef (3.0, rate);
    dynamicsRelease = timeCoef (120.0, rate);
    followRelease = timeCoef (150.0, rate);
    setOversampling (1, 0);
}

void BandProcessor::setOversampling (int newFactor, int latencySamples) noexcept
{
    factor = newFactor;
    latency = latencySamples;
    const double fast = rate * factor;
    for (auto* set : { &kernels, &fading })
        for (auto& k : *set)
            k.prepare (fast);
    fadeStep = (float) (1.0 / (0.02 * fast));
    feedbackTone = timeCoef (1000.0 / (juce::MathConstants<double>::twoPi * 6500.0), fast);
    feedbackDcCoef = timeCoef (1000.0 / (juce::MathConstants<double>::twoPi * 25.0), fast);
    reset();
}

void BandProcessor::reset() noexcept
{
    for (auto* f : { &lowCut, &tone, &highCut1, &highCut2, &highCut3, &bass, &mid, &treble, &presence })
        f->reset();
    for (size_t ch = 0; ch < 2; ++ch)
    {
        kernels[ch].reset();
        fading[ch].reset();
        smearers[ch].reset();
        octaves[ch].reset();
        dryDelay[ch].reset();
        std::fill (feedbackLine[ch].begin(), feedbackLine[ch].end(), 0.0f);
    }
    feedbackLow.fill (0.0f);
    feedbackDc.fill (0.0f);
    feedbackWrite = 0;
    styleFade = 1.0f;
    presenceEnvelope = dynamicsEnvelope = dynamicsDb = inputPeak = drivenPeak = 0.0f;
}

void BandProcessor::setControls (const Controls& c, bool snap) noexcept
{
    using namespace Params;
    now = c;
    auto move = [snap] (Ramp& r, float target) { snap ? r.snap (target) : r.aim (target); };
    // Switches glide over a few milliseconds
    auto glide = [snap] (Ramp& r, float target)
    {
        const float next = r.to + 0.12f * (target - r.to);
        snap ? r.snap (target) : r.aim (std::abs (next - target) < 0.002f ? target : next);
    };
    auto glideValue = [snap] (float& v, float target) { v = snap || std::abs (v - target) < 0.002f ? target : v + 0.12f * (target - v); };

    // ---- Style ----
    if (snap)
    {
        for (auto& k : kernels)
            if (k.getStyleID() != c.style)
                k.setStyle (c.style);
        styleFade = 1.0f;
    }
    else if (styleFade >= 1.0f && kernels[0].getStyleID() != c.style)
    {
        fading = kernels;
        oldDriveGain = driveGain;
        oldMakeup = makeup;
        for (auto& k : kernels)
        {
            k.reset();
            k.setStyle (c.style);
        }
        styleFade = 0.0f;
    }

    // ---- Drive ----
    glideValue (slamDb, c.slam ? Constants::kSlamDb : 0.0f);
    const float driveDb = Constants::kMinDriveDb + (Constants::kMaxDriveDb - Constants::kMinDriveDb) * 0.01f * c.values[drive] + slamDb;
    const float balance = 0.01f * c.values[drivePan];
    const float biasAmount = 0.01f * c.values[bias];
    auto setKernels = [&] (std::array<StyleKernel, 2>& set, std::array<Ramp, 2>& gains, Ramp& makeupGain, bool jump)
    {
        const auto id = set[0].getStyleID();
        for (size_t ch = 0; ch < 2; ++ch)
        {
            // The balance takes drive away from the other side: up to 24 dB
            const float side = ch == 0 ? std::max (0.0f, balance) : std::max (0.0f, -balance);
            const float db = driveDb - 24.0f * side;
            set[ch].setDrive (db, biasAmount);
            const float gain = dbToGain (db) * set[ch].getStyleGain();
            jump ? gains[ch].snap (gain) : gains[ch].aim (gain);
        }
        const auto& loudness = StyleLoudness::get();
        // Without Auto Gain the correction stays where it is for the lowest drive
        const float db = loudness.makeupDb (id, c.referenceDb, c.autoGain ? driveDb : Constants::kMinDriveDb);
        const float gain = dbToGain (db);
        if (jump)
            makeupGain.snap (gain);
        else if (std::abs (gain - makeupGain.to) > 0.25f * makeupGain.to)
            makeupGain.aim (makeupGain.to + 0.12f * (gain - makeupGain.to));    // the Auto Gain switch
        else
            makeupGain.aim (gain);
    };
    const bool newStyle = styleFade == 0.0f;
    setKernels (kernels, driveGain, makeup, snap || newStyle);
    if (styleFade < 1.0f)
        setKernels (fading, oldDriveGain, oldMakeup, false);

    glide (smearAmount, c.style == StyleID::smear ? 1.0f : 0.0f);
    glide (dropAmount, c.style == StyleID::drop ? 1.0f : 0.0f);

    // ---- Feedback ----
    const float loop = std::max (1.0f, driveGain[0].to * makeup.to * kernels[0].getSmallSignalGain());
    // Lets the loop die in pauses, or it could howl for ever
    const float playing = std::clamp ((presenceEnvelope - 3.0e-4f) * 500.0f, 0.0f, 1.0f);
    move (feedbackGain, playing * 0.01f * c.values[feedback] * 1.05f / std::pow (loop, 0.6f));
    move (feedbackDelay, std::clamp ((float) (rate * factor) / c.values[feedbackFreq] - 1.0f, 1.0f, (float) feedbackLine[0].size() - 3.0f));

    // ---- Filters ----
    glide (lowCutAmount, c.values[Params::lowCut] > kNoLowCut ? 1.0f : 0.0f);
    glide (highCutAmount, c.values[highCut] < kNoHighCut ? 1.0f : 0.0f);
    glide (steepAmount, c.steep ? 1.0f : 0.0f);
    glideValue (bumpQ, c.bump ? 1.9f : 0.7071f);
    lowCut.active = lowCutAmount.from + lowCutAmount.to > 0.0f;
    lowCut.set (FilterType::HighPass, c.values[Params::lowCut], bumpQ, 0.0f);

    const float tilt = 0.06f * c.values[Params::tone];      // +-6 dB at the ends
    auto shape = [] (Filter& f, FilterType type, float hz, float q, float db)
    {
        const bool wanted = std::abs (db) > 1.0e-3f;
        if (wanted && ! f.active)
            f.reset();
        f.active = wanted;
        if (wanted)
            f.set (type, hz, q, db);
    };
    shape (tone, FilterType::HighShelf, 850.0f, 0.5f, 2.0f * tilt);
    move (toneGain, dbToGain (tone.active ? -tilt : 0.0f));
    shape (bass, FilterType::LowShelf, 130.0f, 0.65f, c.values[Params::bass]);
    shape (mid, FilterType::Bell, 650.0f, 0.55f, c.values[Params::mid]);
    shape (treble, FilterType::Bell, 2600.0f, 0.6f, c.values[Params::treble]);
    shape (presence, FilterType::HighShelf, 6500.0f, 0.65f, c.values[Params::presence]);

    highCut1.active = highCutAmount.from + highCutAmount.to > 0.0f;
    // Fifth-order Butterworth; the first section alone is the gentle slope
    const float hc = std::min (c.values[highCut], (float) (0.45 * rate));
    highCut1.set (FilterType::LowPass, hc, 0.7071f, 0.0f);
    highCut2.set (FilterType::LowPass, hc, 0.6180f, 0.0f);
    highCut3.set (FilterType::LowPass, hc, 1.6180f, 0.0f);

    // ---- Levels ----
    move (dynamicsAmount, 0.01f * c.values[dynamics]);
    move (mix, 0.01f * c.values[Params::mix]);
    glide (on, c.on ? 1.0f : 0.0f);
    glide (audible, c.audible ? 1.0f : 0.0f);
    const float level = std::abs (c.values[Params::level]) < 1.0e-4f ? 1.0f : dbToGain (c.values[Params::level]);
    const float panning = 0.01f * c.values[pan];
    move (levelGain[0], level * std::min (1.0f, 1.0f - panning));
    move (levelGain[1], level * std::min (1.0f, 1.0f + panning));
}

//==============================================================================
void BandProcessor::before (float* const* audio, int channels, int n, int position) noexcept
{
    for (int ch = 0; ch < channels; ++ch)
    {
        float peak = 0;
        for (int i = 0; i < n; ++i)
            peak = std::max (peak, std::abs (audio[ch][i]));
        inputPeak = std::max (inputPeak, peak);
        // The dry signal waits for the oversampling
        auto& dry = waiting[(size_t) ch];
        std::copy (audio[ch], audio[ch] + n, dry.begin());
        dryDelay[(size_t) ch].process (dry.data(), n, latency);
    }

    const bool usesDynamics = ! (dynamicsAmount.rests() && dynamicsAmount.to == 0.0f);
    for (int i = 0; i < n; ++i)
    {
        float peak = 0;
        for (int ch = 0; ch < channels; ++ch)
            peak = std::max (peak, std::abs (audio[ch][i]));
        presenceEnvelope = std::max (peak, presenceEnvelope - followRelease * presenceEnvelope);

        dynamicsEnvelope += (peak > dynamicsEnvelope ? dynamicsAttack : dynamicsRelease) * (peak - dynamicsEnvelope);
        if (! usesDynamics)
            continue;
        const float amount = dynamicsAmount.at (tickPhase (position + i, kTickStep));
        // Peaks around here stay as they are
        const float distance = gainToDb (dynamicsEnvelope + 1.0e-6f) - (now.referenceDb + 8.0f);
        dynamicsDb = amount >= 0.0f ? std::clamp (-0.85f * amount * distance, -24.0f, 20.0f * amount)       // evens out both ways
                                    : std::max (-60.0f, -amount * 3.0f * std::min (0.0f, distance + 6.0f)); // turns down the quiet
        if (amount > 0.0f && distance < -34.0f)     // leave noise in pauses alone
            dynamicsDb *= std::max (0.0f, 1.0f + (distance + 34.0f) / 14.0f);
        const float gain = dbToGain (dynamicsDb);
        for (int ch = 0; ch < channels; ++ch)
            audio[ch][i] *= gain;
    }
    if (! usesDynamics)
        dynamicsDb = 0.0f;

    const bool usesSmear = smearAmount.from + smearAmount.to > 0.0f, usesDrop = dropAmount.from + dropAmount.to > 0.0f;
    const float smearing = 0.35f + 0.0042f * now.values[Params::drive];
    for (int ch = 0; ch < channels; ++ch)
    {
        const auto c = (size_t) ch;
        float* a = audio[ch];
        for (int i = 0; i < n; ++i)
        {
            const float t = tickPhase (position + i, kTickStep);
            float v = a[i];
            if (lowCut.active)
                v += lowCutAmount.at (t) * (lowCut.channels[c].processSample (v) - v);
            if (tone.active)
                v = tone.channels[c].processSample (v);
            v *= toneGain.at (t);
            if (usesSmear)
                v += smearAmount.at (t) * (smearers[c].process (v, std::min (0.78f, smearing)) - v);
            if (usesDrop)
                v += dropAmount.at (t) * (1.1f * octaves[c].process (v) - 0.35f * v);
            a[i] = v;
        }
    }
}

void BandProcessor::oversampled (float* const* audio, int channels, int n, int position) noexcept
{
    if (on.from + on.to <= 0.0f)
        return;

    const float step = kTickStep / (float) factor;
    const int start = position * factor;
    const int size = (int) feedbackLine[0].size();
    const bool loops = feedbackGain.from + feedbackGain.to > 0.0f;
    const float fadeStart = styleFade;
    const int writeStart = feedbackWrite;

    for (int ch = 0; ch < channels; ++ch)
    {
        const auto c = (size_t) ch;
        auto& kernel = kernels[c];
        auto& old = fading[c];
        float* a = audio[ch];
        float* line = feedbackLine[c].data();
        float fade = fadeStart;
        int write = writeStart;
        for (int i = 0; i < n; ++i)
        {
            const float t = tickPhase (start + i, step);
            float x = a[i];
            if (loops)
            {
                const float back = feedbackDelay.at (t);
                const int whole = (int) back;
                const float f = back - (float) whole;
                int r0 = write - whole;  r0 += r0 < 0 ? size : 0;
                int r1 = r0 - 1;         r1 += r1 < 0 ? size : 0;
                x += feedbackGain.at (t) * (line[r0] + f * (line[r1] - line[r0]));
            }
            const float gain = driveGain[c].at (t);
            drivenPeak = std::max (drivenPeak, std::abs (x * gain));
            float y = kernel.process (x, gain) * makeup.at (t);
            if (fade < 1.0f)
            {
                const float before = old.process (x, oldDriveGain[c].at (t)) * oldMakeup.at (t);
                y = before + fade * (y - before);
                fade = std::min (1.0f, fade + fadeStep);
            }
            feedbackLow[c] += feedbackTone * (y - feedbackLow[c]);
            feedbackDc[c] += feedbackDcCoef * (feedbackLow[c] - feedbackDc[c]);
            write = write + 1 == size ? 0 : write + 1;
            line[write] = feedbackLow[c] - feedbackDc[c];
            a[i] = y;
        }
        if (ch == channels - 1)
        {
            styleFade = fade;
            feedbackWrite = write;
        }
    }
}

void BandProcessor::after (float* const* audio, float* const* dry, int channels, int n, int position) noexcept
{
    const bool off = on.from + on.to <= 0.0f;
    const bool untouched = on.rests() && on.to >= 1.0f;
    for (int ch = 0; ch < channels; ++ch)
    {
        const auto c = (size_t) ch;
        for (int i = 0; i < n; ++i)
        {
            const float t = tickPhase (position + i, kTickStep);
            const float d = waiting[c][(size_t) i];
            float out = d;
            if (! off)
            {
                float v = audio[ch][i];
                if (highCut1.active)
                {
                    const float gentle = highCut1.channels[c].processSample (v);
                    const float steep = highCut3.channels[c].processSample (highCut2.channels[c].processSample (gentle));
                    v += highCutAmount.at (t) * (gentle + steepAmount.at (t) * (steep - gentle) - v);
                }
                for (auto* f : { &bass, &mid, &treble, &presence })
                    if (f->active)
                        v = f->channels[c].processSample (v);
                v = (d + mix.at (t) * (v - d)) * levelGain[c].at (t);
                out = untouched ? v : d + on.at (t) * (v - d);
            }
            const float heard = audible.at (t);
            audio[ch][i] = out * heard;
            dry[ch][i] = d * heard;
        }
    }
}

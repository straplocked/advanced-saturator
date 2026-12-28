/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "SaturatorEngine.h"
#include "../utils/MathUtils.h"

namespace
{
    constexpr int kTick = Constants::kTickSamples;
    constexpr float kTickStep = 1.0f / (float) kTick;
}

SaturatorEngine::Structure SaturatorEngine::structureOf (const Settings& s) noexcept
{
    Structure out { s.numBands, std::clamp (s.quality, 0, kMaxQuality), s.channelMode, s.linearPhase && s.numBands > 1, {} };
    for (int x = 0; x + 1 < s.numBands; ++x)
        out.slopes[(size_t) x] = s.slopes[(size_t) x];
    return out;
}

int SaturatorEngine::getMaxLatencySamples() const noexcept
{
    return oversampler.getMaxLatencySamples() + LinearPhaseCrossover::latencyForSampleRate (rate);
}

void SaturatorEngine::prepare (double sampleRate, int numChannels, const Settings& settings)
{
    rate = sampleRate;
    channels = juce::jlimit (1, 2, numChannels);
    StyleLoudness::get();       // measures once per process; not on the audio thread

    const int wide = Constants::kMaxBands * channels;
    oversampler.prepare (kTick, wide);
    for (auto& b : bands)
        b.prepare (rate, 1 << kMaxQuality, oversampler.getMaxLatencySamples());
    crossovers.prepare (rate, kTick, channels);
    linearCrossovers.prepare (rate, channels);

    for (auto* buffer : { &bandAudio, &bandDry })
        buffer->setSize (wide, kTick);
    splitInput.setSize (channels, kTick);
    for (auto& b : regions)    b.setSize (channels, kTick);
    for (auto& b : keyOutputs) b.setSize (channels, kTick);

    modulation.prepare (rate);
    smoothing = (float) (1.0 - std::exp (-kTick / (0.012 * rate)));
    fadeStep = (float) (1.0 / (0.005 * rate));
    applyStructure (structureOf (settings), true);
    reset();
}

void SaturatorEngine::reset() noexcept
{
    oversampler.reset();
    crossovers.reset();
    linearCrossovers.reset();
    for (auto& b : bands)
        b.reset();
    modulation.reset();
    levels = {};
    tickPosition = 0;
    snapControls = true;
    fade = 1.0f;
    holdSamples = 0;
}

void SaturatorEngine::applyStructure (const Structure& s, bool force) noexcept
{
    const bool newRate = force || s.quality != oversampler.getFactorIndex();
    structure = s;
    oversampler.setFactor (s.quality);
    for (auto& b : bands)
    {
        if (newRate)
            b.setOversampling (oversampler.getFactor(), oversampler.getLatencySamples());
        else
            b.reset();
    }
    crossovers.reset();
    linearCrossovers.reset();
    latency = oversampler.getLatencySamples() + (s.linearPhase ? linearCrossovers.getLatencySamples() : 0);
    snapControls = true;
}

void SaturatorEngine::startTick (const Settings& s) noexcept
{
    using namespace Params;

    if (fade <= 0.0f && structureOf (s) != structure)
    {
        applyStructure (structureOf (s), false);
        holdSamples = latency.load() + kTick;
    }

    for (size_t b = 0; b < bands.size(); ++b)
        levels.bands[b] = bands[b].takeInputPeak();
    modulation.tick (s, levels, clock);
    levels.input = levels.sidechain = 0.0f;

    for (size_t t = 0; t < smoothed.size(); ++t)
    {
        const float target = s.controls[t];
        const float next = smoothed[t] + smoothing * (target - smoothed[t]);
        smoothed[t] = snapControls || std::abs (target - next) < 1.0e-5f ? target : next;
    }
    auto normalised = [&] (int target)
    {
        const float v = std::clamp (smoothed[(size_t) target] + modulation.getOffset (target), 0.0f, 1.0f);
        live[(size_t) target].store (v, std::memory_order_relaxed);
        return v;
    };
    auto control = [&] (int target) { return targetSpec (target).fromNormalised (normalised (target)); };
    auto move = [this] (Ramp& r, float target) { snapControls ? r.snap (target) : r.aim (target); };
    // Turning a value into 0..1 and back leaves 0 dB a hair off on some machines
    auto gain = [] (float db) { return std::abs (db) < 1.0e-4f ? 1.0f : MathUtils::dbToGain (db); };

    // ---- Crossovers: in order, and never on top of each other ----
    std::array<float, Constants::kMaxRegionCrossovers> frequencies;
    std::array<int, Constants::kMaxRegionCrossovers> slopes {};
    frequencies.fill (Constants::kMaxFrequency);
    const int numBands = structure.numBands;
    const float highest = std::min (kCrossover.max, (float) (0.45 * rate));
    for (int x = 0; x + 1 < numBands; ++x)
    {
        float hz = control (kFirstCrossover + x);
        if (x > 0)
            hz = std::max (hz, frequencies[(size_t) x - 1] * Constants::kMinBandRatio);
        frequencies[(size_t) x] = std::min (hz, highest);
        slopes[(size_t) x] = filterSlope (structure.slopes[(size_t) x]);
    }
    if (structure.linearPhase)
    {
        std::array<int, Constants::kMaxRegions> slots;
        for (int r = 0; r < Constants::kMaxRegions; ++r)
            slots[(size_t) r] = r < numBands ? r : -1;
        linearCrossovers.configure (numBands, slots, frequencies.data(), slopes.data());
    }
    else
        crossovers.configure (numBands, frequencies.data(), slopes.data());

    // ---- Bands ----
    bool anySolo = false;
    for (int b = 0; b < numBands; ++b)
        anySolo = anySolo || s.bands[(size_t) b].switches[solo];
    for (int b = 0; b < numBands; ++b)
    {
        const auto& in = s.bands[(size_t) b];
        BandProcessor::Controls c;
        for (int k = 0; k < numBandControls; ++k)
            c.values[(size_t) k] = control (bandTarget (b, k));
        c.style = (StyleID) std::clamp (in.style, 0, kNumStyles - 1);
        c.on = in.switches[Params::on];
        c.slam = in.switches[slam];
        c.bump = in.switches[bump];
        c.steep = in.switches[steep];
        c.audible = ! in.switches[mute] && (! anySolo || in.switches[solo]);
        c.autoGain = s.autoGain;
        // Of music at the reference level, a band gets about its share of the ten octaves
        const float low = b == 0 ? Constants::kMinFrequency : frequencies[(size_t) b - 1];
        const float high = b == numBands - 1 ? Constants::kMaxFrequency : frequencies[(size_t) b];
        const float share = std::log (std::max (1.05f, high / low)) / std::log (Constants::kMaxFrequency / Constants::kMinFrequency);
        c.referenceDb = Constants::kReferenceDb + 10.0f * std::log10 (std::clamp (share, 0.01f, 1.0f));

        auto& band = bands[(size_t) b];
        const float driven = band.takeDrivenPeak();
        auto& meter = meters[(size_t) b];
        if (driven > meter.driven.load (std::memory_order_relaxed))
            meter.driven.store (driven, std::memory_order_relaxed);
        meter.dynamicsDb.store (band.getDynamicsDb(), std::memory_order_relaxed);
        band.setControls (c, snapControls);
    }

    move (inputGain, gain (control (kFirstGlobal + Params::inputGain)));
    move (outputGain, gain (control (kFirstGlobal + Params::outputGain)));
    move (mix, 0.01f * control (kFirstGlobal + globalMix));
    const float wanted = s.delta ? 1.0f : 0.0f;
    const float next = delta.to + 0.12f * (wanted - delta.to);
    move (delta, snapControls || std::abs (next - wanted) < 0.002f ? wanted : next);
    for (int i = 0; i < Constants::kNumLfos; ++i)
    {
        normalised (kFirstLfoRate + i);
        livePhases[(size_t) i].store (modulation.getLfoPhase (i), std::memory_order_relaxed);
    }
    for (int i = 0; i < numSources; ++i)
        liveSources[(size_t) i].store (modulation.getSource (i), std::memory_order_relaxed);
    snapControls = false;
}

void SaturatorEngine::splitBands (float* const* audio, int n) noexcept
{
    const int numBands = structure.numBands;
    if (numBands == 1)
    {
        for (int ch = 0; ch < channels; ++ch)
            bandAudio.copyFrom (ch, 0, audio[ch], n);
        return;
    }
    juce::AudioBuffer<float> input (const_cast<float**> (audio), channels, n);
    if (structure.linearPhase)
        linearCrossovers.process (input, keyOutputs);
    else
        crossovers.process (input, regions, n);
    for (int b = 0; b < numBands; ++b)
        for (int ch = 0; ch < channels; ++ch)
            bandAudio.copyFrom (b * channels + ch, 0,
                                structure.linearPhase ? keyOutputs[(size_t) b] : regions[(size_t) b], ch, 0, n);
}

void SaturatorEngine::processPiece (float* const* audio, int n) noexcept
{
    const int position = tickPosition, numBands = structure.numBands;
    const bool midSide = structure.channelMode == 1 && channels == 2;

    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < n; ++i)
        {
            audio[ch][i] *= inputGain.at ((float) (position + i) * kTickStep);
            levels.input = std::max (levels.input, std::abs (audio[ch][i]));
        }
    if (midSide)
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (audio[0][i] + audio[1][i]), s = 0.5f * (audio[0][i] - audio[1][i]);
            audio[0][i] = m;
            audio[1][i] = s;
        }

    splitBands (audio, n);

    auto* const* wide = bandAudio.getArrayOfWritePointers();
    auto* const* wideDry = bandDry.getArrayOfWritePointers();
    for (int b = 0; b < numBands; ++b)
        bands[(size_t) b].before (wide + b * channels, channels, n, position);

    auto* const* fast = oversampler.upsample (wide, numBands * channels, n);
    for (int b = 0; b < numBands; ++b)
        bands[(size_t) b].oversampled (fast + b * channels, channels, n * oversampler.getFactor(), position);
    oversampler.downsample (wide, numBands * channels, n);

    for (int b = 0; b < numBands; ++b)
        bands[(size_t) b].after (wide + b * channels, wideDry + b * channels, channels, n, position);

    // ---- Sum. Written so that a band without effect adds exactly nothing ----
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (position + i) * kTickStep;
            float dry = 0, change = 0;
            for (int b = 0; b < numBands; ++b)
            {
                const float d = wideDry[b * channels + ch][i];
                dry += d;
                change += wide[b * channels + ch][i] - d;
            }
            audio[ch][i] = dry * (1.0f - delta.at (t)) + mix.at (t) * change;
        }
    if (midSide)
        for (int i = 0; i < n; ++i)
        {
            const float m = audio[0][i], s = audio[1][i];
            audio[0][i] = m + s;
            audio[1][i] = m - s;
        }
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < n; ++i)
            audio[ch][i] *= outputGain.at ((float) (position + i) * kTickStep);
}

void SaturatorEngine::process (juce::AudioBuffer<float>& audio, const juce::AudioBuffer<float>* sidechain,
                               const juce::MidiBuffer& midi, juce::AudioPlayHead* playHead, const Settings& settings) noexcept
{
    const int total = audio.getNumSamples();
    const int used = std::min (channels, audio.getNumChannels());
    if (total == 0 || used < channels)
        return;

    clock.quarters = -1.0;
    double startQuarters = -1.0;
    if (playHead != nullptr)
        if (const auto info = playHead->getPosition())
        {
            clock.bpm = info->getBpm().orFallback (120.0);
            if (info->getIsPlaying())
                startQuarters = info->getPpqPosition().orFallback (-1.0);
        }
    quartersPerSample = clock.bpm / 60.0 / rate;

    const auto wantedStructure = structureOf (settings);
    auto event = midi.begin();
    std::array<float*, 2> pointers {};
    for (int done = 0; done < total;)
    {
        for (; event != midi.end() && (*event).samplePosition <= done; ++event)
            modulation.handleMidi ((*event).getMessage());
        if (tickPosition == 0)
        {
            clock.quarters = startQuarters >= 0.0 ? startQuarters + done * quartersPerSample : -1.0;
            startTick (settings);
        }

        const int n = std::min (total - done, kTick - tickPosition);
        for (int ch = 0; ch < channels; ++ch)
            pointers[(size_t) ch] = audio.getWritePointer (ch, done);
        if (sidechain != nullptr)
            levels.sidechain = std::max (levels.sidechain, sidechain->getMagnitude (done, n));
        processPiece (pointers.data(), n);

        // ---- Fade around a change of structure ----
        const bool changing = wantedStructure != structure;
        if (changing || fade < 1.0f)
            for (int i = 0; i < n; ++i)
            {
                if (changing)
                    fade = std::max (0.0f, fade - fadeStep);
                else if (holdSamples > 0)
                    --holdSamples;
                else
                    fade = std::min (1.0f, fade + fadeStep);
                for (int ch = 0; ch < channels; ++ch)
                    pointers[(size_t) ch][i] *= fade;
            }

        done += n;
        tickPosition = (tickPosition + n) % kTick;
    }
    for (; event != midi.end(); ++event)
        modulation.handleMidi ((*event).getMessage());
}

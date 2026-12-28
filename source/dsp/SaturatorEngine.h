/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "BandProcessor.h"
#include "CrossoverFilterBank.h"
#include "FastOversampler.h"
#include "LinearPhaseCrossover.h"
#include "Modulation.h"
#include <pfs_core/pfs_core.h>

/**
 * The whole signal path:
 *
 *   input -> (mid/side) -> crossovers -> up to six BandProcessors -> sum -> mix -> output
 *
 * Everything runs in pieces of at most one tick (32 samples) on a grid that
 * does not depend on the host's buffer size. At the start of a tick the
 * modulation moves and every control gets its next target.
 *
 * What changes the delay or the split (quality, linear phase, number of bands,
 * slopes, mid/side) is switched while the output is faded out for a moment.
 */
class SaturatorEngine
{
public:
    static constexpr int kMaxQuality = FastOversampler::kMaxFactorIndex;

    void prepare (double sampleRate, int numChannels, const Settings&);
    void reset() noexcept;
    void process (juce::AudioBuffer<float>& audio, const juce::AudioBuffer<float>* sidechain,
                  const juce::MidiBuffer&, juce::AudioPlayHead*, const Settings&) noexcept;

    int getLatencySamples() const noexcept { return latency.load (std::memory_order_relaxed); }
    int getMaxLatencySamples() const noexcept;

    // ---- For the window ----
    struct BandMeter { std::atomic<float> driven { 0 }, dynamicsDb { 0 }; };
    /** Peak into the style since the last call; 1 is where it saturates. */
    float takeDriven (int band) noexcept { return meters[(size_t) band].driven.exchange (0.0f); }
    float getDynamicsDb (int band) const noexcept { return meters[(size_t) band].dynamicsDb.load(); }
    /** A control with its modulation, 0..1. */
    float getLiveControl (int target) const noexcept { return live[(size_t) target].load (std::memory_order_relaxed); }
    float getSourceValue (int source) const noexcept { return liveSources[(size_t) source].load (std::memory_order_relaxed); }
    float getLfoPhase (int lfo) const noexcept { return livePhases[(size_t) lfo].load (std::memory_order_relaxed); }

private:
    struct Structure
    {
        int numBands = 1, quality = 0, channelMode = 0;
        bool linearPhase = false;
        std::array<int, Constants::kMaxCrossovers> slopes {};
        bool operator== (const Structure&) const = default;
    };
    static Structure structureOf (const Settings&) noexcept;
    void applyStructure (const Structure&, bool force) noexcept;
    void startTick (const Settings&) noexcept;
    void processPiece (float* const* audio, int n) noexcept;
    void splitBands (float* const* audio, int n) noexcept;

    double rate = 48000.0;
    int channels = 2;

    Structure structure;
    std::atomic<int> latency { 0 };
    float fade = 1.0f, fadeStep = 0.01f;    // of the output, around a change of structure
    int holdSamples = 0;                    // silence until the new filters are full

    Modulation modulation;
    Modulation::Levels levels;
    Modulation::Clock clock;
    double quartersPerSample = 0;
    int tickPosition = 0;
    bool snapControls = true;

    std::array<float, Params::kNumTargets> smoothed {};     // the knobs, without modulation
    float smoothing = 1.0f;

    CrossoverFilterBank crossovers;
    LinearPhaseCrossover linearCrossovers;
    std::array<BandProcessor, Constants::kMaxBands> bands;
    FastOversampler oversampler;

    // One stereo pair per band
    juce::AudioBuffer<float> bandAudio, bandDry;
    juce::AudioBuffer<float> splitInput;
    std::array<juce::AudioBuffer<float>, Constants::kMaxRegions> regions;
    std::array<juce::AudioBuffer<float>, LinearPhaseCrossover::kNumKeys> keyOutputs;

    Ramp inputGain, outputGain, mix, delta;

    std::array<BandMeter, Constants::kMaxBands> meters;
    std::array<std::atomic<float>, Params::kNumTargets> live {};
    std::array<std::atomic<float>, Params::numSources> liveSources {};
    std::array<std::atomic<float>, Constants::kNumLfos> livePhases {};
};

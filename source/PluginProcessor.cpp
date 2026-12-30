/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "parameters/ParameterLayout.h"
#include "parameters/ParameterIDs.h"

AdvancedSaturatorProcessor::AdvancedSaturatorProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                      .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "AdvancedSaturatorState", ParameterLayout::createLayout()),
      presetManager (apvts),
      settingsReader (apvts),
      midiLearnManager (apvts)
{
    trackLink.setChangeHandler ([this] { updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); });
    rawBypass = apvts.getRawParameterValue (Params::kBypass);
    presetManager.applyUserDefault();
    parameterUndo = std::make_unique<ParameterUndo> (*this, undoManager);
    presetManager.setUndoableChangeHandler ([this] (const std::function<void()>& change)
    {
        parameterUndo->performAsOneStep (change);
    });

    pfs::SettingsPublisher::Plugin plugin;
    plugin.controls = { Params::band (0, "drive"), "output_gain", Params::band (0, Params::kStyle), "mix",
                        Params::band (0, "tone"), Params::band (0, "dynamics"), Params::band (0, "lowcut"),
                        Params::band (0, "highcut"), "input_gain", Params::kAutoGain, Params::kQuality,
                        Params::band (0, "bias") };
    plugin.shortNames = { "Drive", "Output", "Style", "Mix", "Tone", "Dynamics", "Low Cut", "High Cut", "Input", "Auto Gain",
                          "Quality", "Bias" };
    plugin.bypass = Params::kBypass;
    plugin.hostTrack = &hostTrack;
    settingsPublisher = std::make_unique<pfs::SettingsPublisher> (trackLink, apvts, undoManager, presetManager, plugin);
}

AdvancedSaturatorProcessor::~AdvancedSaturatorProcessor()
{
    settingsPublisher.reset();
    presetManager.setUndoableChangeHandler (nullptr);
    parameterUndo.reset();
}

const juce::String AdvancedSaturatorProcessor::getName() const
{
    return JucePlugin_Name;
}

void AdvancedSaturatorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int numChannels = juce::jlimit (1, 2, getMainBusNumOutputChannels());

    settingsReader.read (settings);
    engine.prepare (sampleRate, numChannels, settings);
    trackLink.prepare (sampleRate);

    hostBypass.prepare (sampleRate, samplesPerBlock, numChannels, engine.getMaxLatencySamples());

    // Report latency before the first block so the host can compensate.
    setLatencySamples (engine.getLatencySamples());

    inputSpectrum.prepare (sampleRate, samplesPerBlock);
    outputSpectrum.prepare (sampleRate, samplesPerBlock);
}

void AdvancedSaturatorProcessor::releaseResources()
{
    engine.reset();
    inputSpectrum.reset();
    outputSpectrum.reset();
}

bool AdvancedSaturatorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto mainOutput = layouts.getMainOutputChannelSet();
    auto mainInput = layouts.getMainInputChannelSet();

    if (mainOutput != juce::AudioChannelSet::mono()
        && mainOutput != juce::AudioChannelSet::stereo())
        return false;

    if (mainOutput != mainInput)
        return false;

    // Sidechain can be disabled or stereo
    if (layouts.inputBuses.size() > 1)
    {
        auto sc = layouts.getChannelSet (true, 1);
        if (!sc.isDisabled() && sc != juce::AudioChannelSet::mono()
            && sc != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

void AdvancedSaturatorProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                  juce::MidiBuffer& midiMessages)
{
    process (buffer, midiMessages, false);
}

void AdvancedSaturatorProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer,
                                                          juce::MidiBuffer& midiMessages)
{
    process (buffer, midiMessages, true);
}

void AdvancedSaturatorProcessor::process (juce::AudioBuffer<float>& buffer,
                                             juce::MidiBuffer& midiMessages, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    pfs::removeInvalidSamples (buffer);

    auto mainBuffer = getBusBuffer (buffer, true, 0);
    hostBypass.process (mainBuffer, getLatencySamples(), bypassed || rawBypass->load() >= 0.5f,
                        [&] (juce::AudioBuffer<float>&) { render (buffer, midiMessages); });

    // After the bypass: other tracks see what actually leaves this one
    trackLink.pushOutput (mainBuffer);
}

void AdvancedSaturatorProcessor::render (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Clear unused output channels
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    settingsReader.read (settings);

    // Only the main bus is processed. When the host enables the sidechain bus,
    // `buffer` also carries its channels (main inputs first, then sidechain).
    auto mainBuffer = getBusBuffer (buffer, true, 0);

    // The sidechain only drives the modulation (a view into `buffer`, no copy)
    const juce::AudioBuffer<float>* sidechainBuffer = nullptr;
    juce::AudioBuffer<float> scBuf;
    if (auto* scBus = getBusCount (true) > 1 ? getBus (true, 1) : nullptr)
        if (scBus->isEnabled() && scBus->getNumberOfChannels() > 0)
        {
            scBuf = getBusBuffer (buffer, true, 1);
            sidechainBuffer = &scBuf;
        }

    midiLearnManager.processMidi (midiMessages);

    pushMeters (mainBuffer, false);
    engine.process (mainBuffer, sidechainBuffer, midiMessages, getPlayHead(), settings);
    pushMeters (mainBuffer, true);

    setLatencySamples (engine.getLatencySamples());
}

void AdvancedSaturatorProcessor::pushMeters (const juce::AudioBuffer<float>& audio, bool output)
{
    if (! isEditorOpen())
        return;
    for (int ch = 0; ch < 2; ++ch)
    {
        auto& peak = peaks[output ? 1 : 0][(size_t) ch];
        const float now = audio.getMagnitude (juce::jmin (ch, audio.getNumChannels() - 1), 0, audio.getNumSamples());
        if (now > peak.load (std::memory_order_relaxed))
            peak.store (now, std::memory_order_relaxed);
    }
    (output ? outputSpectrum : inputSpectrum).pushSamples (audio, audio.getNumSamples());
}

juce::AudioProcessorEditor* AdvancedSaturatorProcessor::createEditor()
{
    return new AdvancedSaturatorEditor (*this);
}

void AdvancedSaturatorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    midiLearnManager.saveToState (state);
    presetManager.writeSelection (state);
    state.setProperty ("editorWidth", editorWidth.load(), nullptr);
    state.setProperty ("editorHeight", editorHeight.load(), nullptr);
    state.setProperty ("showModulation", showModulation.load(), nullptr);

    // The inactive A/B slot (and the active one, if stored) travel with the
    // session, so A/B comparisons survive save/reload.
    if (auto old = state.getChildWithName (kABTreeType); old.isValid())
        state.removeChild (old, nullptr);
    {
        const juce::ScopedLock sl (abLock);
        if (stateA.isValid() || stateB.isValid())
        {
            juce::ValueTree ab (kABTreeType);
            ab.setProperty ("current", currentIsA ? "A" : "B", nullptr);
            for (auto [name, tree] : { std::pair<const char*, const juce::ValueTree*> { "A", &stateA }, { "B", &stateB } })
            {
                if (! tree->isValid())
                    continue;
                juce::ValueTree slot (name);
                auto copy = tree->createCopy();
                if (auto nested = copy.getChildWithName (kABTreeType); nested.isValid())
                    copy.removeChild (nested, nullptr);
                slot.addChild (copy, -1, nullptr);
                ab.addChild (slot, -1, nullptr);
            }
            state.addChild (ab, -1, nullptr);
        }
    }
    state.appendChild (trackLink.toValueTree(), nullptr);

    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AdvancedSaturatorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr)
        return;

    if (xml->hasTagName (apvts.state.getType()))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        editorWidth = state.getProperty ("editorWidth", 0);
        editorHeight = state.getProperty ("editorHeight", 0);
        showModulation = state.getProperty ("showModulation", true);
        midiLearnManager.loadFromState (state);

        // Name and priority on the track link
        auto linkTree = state.getChildWithName (pfs::TrackLink::stateType);
        trackLink.fromValueTree (linkTree);
        if (linkTree.isValid())
            state.removeChild (linkTree, nullptr);


        {
            const juce::ScopedLock sl (abLock);
            stateA = {};
            stateB = {};
            currentIsA = true;
            if (auto ab = state.getChildWithName (kABTreeType); ab.isValid())
            {
                if (auto a = ab.getChildWithName ("A"); a.isValid() && a.getNumChildren() > 0)
                    stateA = a.getChild (0).createCopy();
                if (auto b = ab.getChildWithName ("B"); b.isValid() && b.getNumChildren() > 0)
                    stateB = b.getChild (0).createCopy();
                currentIsA = ab.getProperty ("current", "A").toString() != "B";
                state.removeChild (ab, nullptr);
            }
        }

        apvts.replaceState (state);
        presetManager.readSelection (state);
    }
}

void AdvancedSaturatorProcessor::toggleAB()
{
    const juce::ScopedLock sl (abLock);
    if (currentIsA)
    {
        stateA = apvts.copyState();
        if (stateB.isValid())
            apvts.replaceState (stateB);
    }
    else
    {
        stateB = apvts.copyState();
        if (stateA.isValid())
            apvts.replaceState (stateA);
    }
    currentIsA = !currentIsA;
}

void AdvancedSaturatorProcessor::copyToOtherSlot()
{
    const juce::ScopedLock sl (abLock);
    (currentIsA ? stateB : stateA) = apvts.copyState();
}

//==============================================================================
void AdvancedSaturatorProcessor::set (const juce::String& id, float value)
{
    auto* p = apvts.getParameter (id);
    const float target = p->convertTo0to1 (value);
    if (p->getValue() != target)
        p->setValueNotifyingHost (target);
}

float AdvancedSaturatorProcessor::get (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

int AdvancedSaturatorProcessor::getNumBands() const
{
    return juce::jlimit (1, Constants::kMaxBands, juce::roundToInt (get (Params::kNumBands)));
}

void AdvancedSaturatorProcessor::copyBand (int from, int to)
{
    set (Params::band (to, Params::kStyle), get (Params::band (from, Params::kStyle)));
    for (const auto& spec : Params::kBand)
        set (Params::band (to, spec.id), get (Params::band (from, spec.id)));
    for (const auto& spec : Params::kBandSwitches)
        set (Params::band (to, spec.id), get (Params::band (from, spec.id)));
}

namespace
{
    /** Calls `change (slot, targetBand, control)` for every connection to a band. */
    template <typename Get, typename Change>
    void forEachBandConnection (Get&& get, Change&& change)
    {
        for (int i = 0; i < Constants::kNumSlots; ++i)
        {
            const int target = juce::roundToInt (get (Params::slot (i, "target"))) - 1;
            if (target >= 0 && target < Params::kFirstCrossover)
                change (i, target / Params::numBandControls, target % Params::numBandControls);
        }
    }
}

bool AdvancedSaturatorProcessor::addBand (float hz)
{
    const int n = getNumBands();
    if (n >= Constants::kMaxBands)
        return false;
    parameterUndo->performAsOneStep ([&]
    {
        int index = 0;      // the band that is split
        while (index < n - 1 && get (Params::crossoverFreq (index)) < hz)
            ++index;
        for (int b = n - 1; b >= index; --b)
            copyBand (b, b + 1);
        for (int x = n - 2; x >= index; --x)
        {
            set (Params::crossoverFreq (x + 1), get (Params::crossoverFreq (x)));
            set (Params::crossoverSlope (x + 1), get (Params::crossoverSlope (x)));
        }
        set (Params::crossoverFreq (index), hz);
        forEachBandConnection ([this] (const juce::String& id) { return get (id); }, [&] (int slot, int band, int control)
        {
            if (band > index)
                set (Params::slot (slot, "target"), (float) Params::bandTarget (band + 1, control) + 1.0f);
        });
        set (Params::kNumBands, (float) (n + 1));
    });
    return true;
}

void AdvancedSaturatorProcessor::removeBand (int index)
{
    if (getNumBands() > 1 && index >= 0 && index < getNumBands())
        parameterUndo->performAsOneStep ([&] { joinBand (index); });
}

void AdvancedSaturatorProcessor::keepOnly (int index)
{
    if (index >= 0 && index < getNumBands())
        parameterUndo->performAsOneStep ([&]
        {
            while (getNumBands() > index + 1)
                joinBand (getNumBands() - 1);
            while (getNumBands() > 1)
                joinBand (0);
        });
}

void AdvancedSaturatorProcessor::copyToAllBands (int index)
{
    parameterUndo->performAsOneStep ([&]
    {
        for (int b = 0; b < getNumBands(); ++b)
            if (b != index)
                copyBand (index, b);
    });
}

void AdvancedSaturatorProcessor::joinBand (int index)
{
    const int n = getNumBands();
    for (int b = index; b < n - 1; ++b)
        copyBand (b + 1, b);
    for (int x = juce::jmax (0, index - 1); x < n - 2; ++x)
    {
        set (Params::crossoverFreq (x), get (Params::crossoverFreq (x + 1)));
        set (Params::crossoverSlope (x), get (Params::crossoverSlope (x + 1)));
    }
    forEachBandConnection ([this] (const juce::String& id) { return get (id); }, [&] (int slot, int band, int control)
    {
        if (band == index)
            set (Params::slot (slot, "target"), 0.0f);
        else if (band > index)
            set (Params::slot (slot, "target"), (float) Params::bandTarget (band - 1, control) + 1.0f);
    });
    set (Params::kNumBands, (float) (n - 1));
}

int AdvancedSaturatorProcessor::connect (int source, int target, float amount)
{
    int free = -1;
    for (int i = Constants::kNumSlots; --i >= 0;)
    {
        const int s = juce::roundToInt (get (Params::slot (i, "source"))), t = juce::roundToInt (get (Params::slot (i, "target"))) - 1;
        if (s == source && t == target)
            return i;
        if (s == 0 || t < 0)
            free = i;
    }
    if (free >= 0)
        parameterUndo->performAsOneStep ([&]
        {
            set (Params::slot (free, "amount"), amount);
            set (Params::slot (free, "target"), (float) (target + 1));
            set (Params::slot (free, "source"), (float) source);
        });
    return free;
}

void AdvancedSaturatorProcessor::disconnect (int slot)
{
    parameterUndo->performAsOneStep ([&]
    {
        set (Params::slot (slot, "source"), 0.0f);
        set (Params::slot (slot, "target"), 0.0f);
        set (Params::slot (slot, "amount"), 0.0f);
    });
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AdvancedSaturatorProcessor();
}

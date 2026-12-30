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

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <pfs_core/pfs_core.h>
#include "dsp/SaturatorEngine.h"
#include "analyzer/FFTProcessor.h"
#include "parameters/Settings.h"
#include "presets/PresetManager.h"
#include "midi/MIDILearnManager.h"
#include "parameters/ParameterUndo.h"
#include "utils/Constants.h"

class AdvancedSaturatorProcessor : public juce::AudioProcessor
{
public:
    AdvancedSaturatorProcessor();
    ~AdvancedSaturatorProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // The feedback rings for a moment, and delayed audio still comes out
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    void updateTrackProperties (const TrackProperties& properties) override { trackLink.setTrackProperties (properties); }

    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (Params::kBypass); }

    pfs::TrackLink& getTrackLink() { return trackLink; }
    pfs::SettingsPublisher& getSettingsPublisher() { return *settingsPublisher; }
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return &hostTrack; }

    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }

    // ---- Editing that touches several parameters at once, each as one undo step ----
    int getNumBands() const;
    /** Splits the band at this frequency in two that sound alike. False if there are six already. */
    bool addBand (float hz);
    /** Removes a band; its neighbour takes over the space. */
    void removeBand (int index);
    /** Gives all bands the settings of this one. */
    void copyToAllBands (int index);
    /** Removes all other bands. */
    void keepOnly (int index);
    /** Connects a modulation source to a control. Returns the slot, or -1 if all are in use. */
    int connect (int source, int target, float amount);
    void disconnect (int slot);
    /** Anything else that changes several parameters: one undo step. */
    void edit (const std::function<void()>& change) { parameterUndo->performAsOneStep (change); }
    void set (const juce::String& id, float value);
    float get (const juce::String& id) const;
    SaturatorEngine& getEngine() { return engine; }
    const Settings& getSettings() const { return settings; }
    /** Editor lifetime hooks. The spectrum analyzer FFTs only run while at
        least one editor is open, so closed instances cost no analyzer CPU. */
    void editorOpened() noexcept { openEditorCount.fetch_add (1, std::memory_order_relaxed); }
    void editorClosed() noexcept { openEditorCount.fetch_sub (1, std::memory_order_relaxed); }
    bool isEditorOpen() const noexcept { return openEditorCount.load (std::memory_order_relaxed) > 0; }

    FFTProcessor& getInputSpectrum()  { return inputSpectrum; }
    FFTProcessor& getOutputSpectrum() { return outputSpectrum; }
    /** Peak since the last call, for the meters. */
    float takePeak (bool output, int channel) { return peaks[output ? 1 : 0][(size_t) channel].exchange (0.0f); }
    PresetManager& getPresetManager()   { return presetManager; }
    juce::UndoManager& getUndoManager() { return undoManager; }
    MIDILearnManager& getMIDILearnManager() { return midiLearnManager; }

    // A/B comparison
    bool isStateA() const { return currentIsA; }
    void toggleAB();
    /** Copies the state you hear to the other slot. */
    void copyToOtherSlot();

    /** Editor size, kept with the session (0 = never set). */
    juce::Point<int> getEditorSize() const { return { editorWidth.load(), editorHeight.load() }; }
    void setEditorSize (int w, int h) { editorWidth = w; editorHeight = h; }
    std::atomic<bool> showModulation { true };      // that part of the window, kept in the same way

private:
    void process (juce::AudioBuffer<float>&, juce::MidiBuffer&, bool bypassed);
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&);
    void joinBand (int index);
    void copyBand (int from, int to);

    juce::UndoManager undoManager { 30000, 30 };
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presetManager;
    SaturatorEngine engine;
    SettingsReader settingsReader;
    Settings settings;      // audio thread
    MIDILearnManager midiLearnManager;

    // Host bypass: delayed by the reported latency and crossfaded, so
    // switching it never shifts the track in time or clicks.
    pfs::HostBypass hostBypass;

    std::atomic<int> openEditorCount { 0 };
    FFTProcessor inputSpectrum, outputSpectrum;
    std::array<std::array<std::atomic<float>, 2>, 2> peaks {};
    void pushMeters (const juce::AudioBuffer<float>&, bool output);
    std::atomic<int> editorWidth { 0 }, editorHeight { 0 };
    std::atomic<float>* rawBypass = nullptr;

    // Undo history of user edits only (gestures and preset loads), never
    // host automation or MIDI CC. Created in the constructor body, after the
    // parameters exist.
    std::unique_ptr<ParameterUndo> parameterUndo;

    // A/B state storage (saved with the session). Guarded because hosts may
    // call get/setStateInformation off the message thread.
    static constexpr const char* kABTreeType = "ABCompare";
    juce::CriticalSection abLock;
    bool currentIsA = true;
    juce::ValueTree stateA;
    juce::ValueTree stateB;

    // Shares this track's spectrum, so that the EQ and the multiband can show
    // where it clashes with others. Never touches the audio.
    pfs::TrackLink trackLink { pfs::link::PluginKind::saturator };

    // Lets the windows of the other Advanced plugins show and change the settings
    // of this one. Goes first, because it uses everything above.
    pfs::HostTrack hostTrack;
    std::unique_ptr<pfs::SettingsPublisher> settingsPublisher;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdvancedSaturatorProcessor)
};

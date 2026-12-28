/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "PluginProcessor.h"
#include "TestHelpers.h"
#include <pfs_test/Host.h>

/** What the plugin is for: the sound of the styles, bands and modulation. */
class SaturatorTests : public juce::UnitTest
{
public:
    SaturatorTests() : juce::UnitTest ("Saturation", "AdvancedSaturator") {}

    void runTest() override
    {
        testStyles();
        testAutoGain();
        testAliasing();
        testOversampler();
        testPolarity();
        testSplit();
        testBandEditing();
        testModulation();
        testFeedback();
        testDynamics();
        testDelta();
        testListening();
    }

private:
    using Processor = AdvancedSaturatorProcessor;
    using Audio = juce::AudioBuffer<float>;
    static constexpr double rate = 48000.0;

    static std::unique_ptr<Processor> make (std::initializer_list<std::pair<juce::String, float>> values)
    {
        auto p = std::make_unique<Processor>();
        for (const auto& [id, value] : values)
            pfs::test::setParam (*p, id, value);
        p->setRateAndBufferSizeDetails (rate, 512);
        p->prepareToPlay (rate, 512);
        return p;
    }

    static void run (Processor& p, Audio& audio, const std::function<void (int, juce::MidiBuffer&)>& atBlock = {})
    {
        for (int start = 0; start < audio.getNumSamples(); start += 512)
        {
            const int n = std::min (512, audio.getNumSamples() - start);
            Audio block (audio.getArrayOfWritePointers(), audio.getNumChannels(), start, n);
            juce::MidiBuffer midi;
            if (atBlock)
                atBlock (start, midi);
            p.processBlock (block, midi);
        }
    }

    static Audio sine (double hz, float amp, double seconds)
    {
        Audio a (2, (int) (seconds * rate));
        int phase = 0;
        TestHelpers::fillSine (a, hz, rate, amp, phase);
        return a;
    }

    static Audio noise (float rmsDb, double seconds)
    {
        Audio a (2, (int) (seconds * rate));
        juce::Random random (3);
        float slow = 0, slower = 0;
        for (int i = 0; i < a.getNumSamples(); ++i)
        {
            const float w = random.nextFloat() * 2.0f - 1.0f;
            slow += 0.25f * (w - slow);
            slower += 0.02f * (w - slower);
            for (int ch = 0; ch < 2; ++ch)
                a.setSample (ch, i, 0.12f * w + 0.7f * slow + 3.0f * slower);
        }
        a.applyGain (juce::Decibels::decibelsToGain (rmsDb) / a.getRMSLevel (0, 0, a.getNumSamples()));
        return a;
    }

    /** Level of one frequency in the second half, in dBFS (peak). */
    static double toneDb (const Audio& a, double hz)
    {
        const int start = a.getNumSamples() / 2, n = a.getNumSamples() - start;
        double re = 0, im = 0, sum = 0;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / n);
            const double phase = juce::MathConstants<double>::twoPi * hz * i / rate;
            re += w * a.getSample (0, start + i) * std::cos (phase);
            im += w * a.getSample (0, start + i) * std::sin (phase);
            sum += w;
        }
        return 20.0 * std::log10 (2.0 * std::hypot (re, im) / sum + 1.0e-12);
    }

    static double levelDb (const Audio& a)
    {
        return TestHelpers::rmsDB (a, 0, a.getNumSamples() / 2, a.getNumSamples() - a.getNumSamples() / 2);
    }

    //==========================================================================
    void testStyles()
    {
        beginTest ("Styles: each one adds harmonics, more with more drive, and they differ from each other");
        std::vector<std::array<double, 4>> fingerprints;
        for (int s = 0; s < kNumStyles; ++s)
        {
            std::array<double, 2> distortion {};
            std::array<double, 4> fingerprint {};
            for (int step = 0; step < 2; ++step)
            {
                auto p = make ({ { "b1_style", (float) s }, { "b1_drive", step == 0 ? 10.0f : 70.0f } });
                auto a = sine (200.0, 0.2f, 0.6);
                run (*p, a);
                expect (TestHelpers::allFinite (a), getStyle (s).name);
                const double total = levelDb (a), fundamental = toneDb (a, 200.0) - 3.01;
                distortion[(size_t) step] = std::sqrt (std::max (0.0, std::pow (10.0, total / 10) - std::pow (10.0, fundamental / 10)))
                                            / std::pow (10.0, total / 20);
                if (step == 1)
                    for (int h = 0; h < 4; ++h)
                        fingerprint[(size_t) h] = std::max (-80.0, toneDb (a, 200.0 * (h + 1)));
            }
            expect (distortion[1] > 0.05, juce::String (getStyle (s).name) + ": hardly does anything at 70 % drive");
            if (s != (int) StyleID::rectify && s != (int) StyleID::smear)
                expect (distortion[1] > distortion[0], juce::String (getStyle (s).name) + ": not dirtier with more drive");
            for (size_t other = 0; other < fingerprints.size(); ++other)
            {
                double distance = 0;
                for (size_t h = 0; h < 4; ++h)
                    distance = std::max (distance, std::abs (fingerprints[other][h] - fingerprint[h]));
                expect (distance > 0.5, juce::String (getStyle (s).name) + " sounds just like " + getStyle ((int) other).name);
            }
            fingerprints.push_back (fingerprint);
        }

        // The two sides of the same coin
        auto harmonics = [&] (StyleID id)
        {
            auto p = make ({ { "b1_style", (float) (int) id }, { "b1_drive", 45.0f } });
            auto a = sine (200.0, 0.2f, 0.6);
            run (*p, a);
            return std::pair { toneDb (a, 400.0), toneDb (a, 600.0) };
        };
        const auto [triode2, triode3] = harmonics (StyleID::triode);
        const auto [pentode2, pentode3] = harmonics (StyleID::pentode);
        expect (triode2 > triode3 + 6.0, "Triode should be mostly even");
        expect (pentode3 > pentode2 + 6.0, "Pentode should be mostly odd");
    }

    void testAutoGain()
    {
        beginTest ("Auto Gain: turning Drive up does not turn the music up");
        for (int s = 0; s < kNumStyles; ++s)
            for (float drive : { 0.0f, 35.0f, 70.0f, 100.0f })
                for (float slam : { 0.0f, 1.0f })
                {
                    auto p = make ({ { "b1_style", (float) s }, { "b1_drive", drive }, { "b1_slam", slam } });
                    auto a = noise (-18.0f, 0.8);
                    run (*p, a);
                    const double change = levelDb (a) + 18.0;
                    // Rectified and then squashed, little is left but the gaps between the peaks
                    expect (std::abs (change) < (s == (int) StyleID::rectify ? 6.0 : 2.5), juce::String (getStyle (s).name) + " at " + juce::String (drive)
                                                         + (slam > 0 ? " % + slam: " : " %: ") + juce::String (change, 1) + " dB");
                }
        for (int bands : { 2, 4, 6 })
        {
            auto p = make ({ { "bands", (float) bands } });
            for (int b = 0; b < bands; ++b)
                pfs::test::setParam (*p, Params::band (b, "drive"), 60.0f);
            auto a = noise (-18.0f, 0.8);
            run (*p, a);
            expect (std::abs (levelDb (a) + 18.0) < 4.0, juce::String (bands) + " bands: " + juce::String (levelDb (a) + 18.0, 1) + " dB");
        }

        auto p = make ({ { "auto_gain", 0.0f }, { "b1_drive", 60.0f } });
        auto a = noise (-24.0f, 0.8);
        run (*p, a);
        expect (levelDb (a) > -20.0, "without Auto Gain, Drive should make it louder");
    }

    void testAliasing()
    {
        beginTest ("Quality: higher settings leave less aliasing");
        double before = 0;
        for (int quality = 0; quality <= SaturatorEngine::kMaxQuality; ++quality)
        {
            auto p = make ({ { "quality", (float) quality }, { "b1_style", (float) (int) StyleID::softClip }, { "b1_drive", 60.0f } });
            auto a = sine (5000.0, 0.3f, 0.5);
            run (*p, a);
            // Harmonics of 5 kHz above 24 kHz come back at 1, 6 and 11 kHz ... below 48 kHz there is room for these only
            double worst = -200;
            for (double hz : { 3000.0, 7000.0, 8000.0, 13000.0, 2000.0, 1000.0 })
                worst = std::max (worst, toneDb (a, hz) - toneDb (a, 5000.0));
            logMessage ("  " + Params::qualityNames()[quality] + ": " + juce::String (worst, 1) + " dB");
            if (quality > 0)
                expect (worst < std::max (before + 0.5, -115.0), "no better than the step below");
            before = worst;
        }
        expect (before < -90.0, "16x should be clean");
    }

    void testOversampler()
    {
        beginTest ("Oversampling: flat up to 19.5 kHz at 44.1 kHz, exact delay, no images");
        for (int index = 0; index <= FastOversampler::kMaxFactorIndex; ++index)
        {
            FastOversampler os;
            os.prepare (32, 2);
            os.setFactor (index);
            for (double hz : { 50.0, 1000.0, 15000.0, 19500.0 })
            {
                const double w = juce::MathConstants<double>::twoPi * hz / 44100.0;
                double worst = 0, image = 0;
                const int factor = os.getFactor();
                for (int start = 0; start < 3200; start += 32)
                {
                    Audio a (2, 32);
                    for (int i = 0; i < 32; ++i)
                        for (int ch = 0; ch < 2; ++ch)
                            a.setSample (ch, i, (float) std::sin (w * (start + i)));
                    auto* const* fast = os.upsample (a.getArrayOfWritePointers(), 2, 32);
                    // In between two samples the wave must go on as if it had been there all along
                    if (start >= 320)
                        for (int i = 2; i < 32 * factor; ++i)
                            image = std::max (image, (double) std::abs (fast[0][i] - 2.0 * std::cos (w / factor) * fast[0][i - 1] + fast[0][i - 2]));
                    os.downsample (a.getArrayOfWritePointers(), 2, 32);
                    if (start >= 320)
                        for (int i = 0; i < 32; ++i)
                            worst = std::max (worst, std::abs (a.getSample (1, i) - std::sin (w * (start + i - os.getLatencySamples()))));
                }
                expect (worst < 2.0e-3, juce::String (factor) + "x, " + juce::String (hz) + " Hz: off by " + juce::String (worst, 6));
                expect (image < 2.0e-3, juce::String (factor) + "x, " + juce::String (hz) + " Hz: image " + juce::String (image, 6));
            }
        }
    }

    void testPolarity()
    {
        beginTest ("No style turns the wave upside down, or Mix would cancel");
        for (int style = 0; style < kNumStyles; ++style)
        {
            if (style == (int) StyleID::rectify || style == (int) StyleID::drop || style == (int) StyleID::smear)
                continue;       // these are not a bent copy of the wave
            auto p = make ({ { "b1_style", (float) style }, { "b1_drive", 30.0f } });
            const auto dry = sine (300.0, 0.2f, 0.3);
            auto wet = dry;
            run (*p, wet);
            const int late = p->getLatencySamples();
            double sum = 0;
            for (int i = 4800; i < dry.getNumSamples() - late; ++i)
                sum += dry.getSample (0, i) * wet.getSample (0, i + late);
            expect (sum > 0.0, getStyle (style).name);
        }
    }

    void testSplit()
    {
        beginTest ("Bands: a clean split adds up again, and each band works on its own range");
        for (float linear : { 0.0f, 1.0f })
            for (float slope : { 0.0f, 1.0f, 2.0f, 3.0f })
            {
                auto p = make ({ { "bands", 4.0f }, { "linear_phase", linear }, { "quality", 0.0f } });
                for (int b = 0; b < 4; ++b)
                    pfs::test::setParam (*p, Params::band (b, "on"), 0.0f);
                for (int x = 0; x < 3; ++x)
                    pfs::test::setParam (*p, Params::crossoverSlope (x), slope);
                for (double hz : { 60.0, 120.0, 400.0, 900.0, 1200.0, 5000.0 })
                {
                    auto a = sine (hz, 0.25f, 0.8);
                    run (*p, a);
                    expectWithinAbsoluteError (toneDb (a, hz), 20 * std::log10 (0.25), 0.1, juce::String (hz) + " Hz");
                }
            }

        auto p = make ({ { "bands", 2.0f }, { "x1_freq", 1000.0f }, { "x1_slope", 3.0f }, { "b1_on", 0.0f }, { "b2_drive", 80.0f } });
        auto low = sine (150.0, 0.3f, 0.6), high = sine (4000.0, 0.3f, 0.6);
        run (*p, low);
        run (*p, high);
        expect (toneDb (low, 450.0) < -75.0, "the low band is off: no harmonics there");
        expect (toneDb (high, 12000.0) > -35.0, "the high band distorts");
    }

    void testBandEditing()
    {
        beginTest ("Editing bands: add, remove, undo; modulation follows its band");
        auto p = make ({ { "b1_drive", 33.0f }, { "b1_style", 9.0f } });
        auto value = [&] (const juce::String& id) { return p->getAPVTS().getRawParameterValue (id)->load(); };
        expect (p->addBand (1000.0f));
        expectEquals (p->getNumBands(), 2);
        expectWithinAbsoluteError (value ("b2_drive"), 33.0f, 0.01f);
        expectEquals ((int) value ("b2_style"), 9);
        expectWithinAbsoluteError (value ("x1_freq"), 1000.0f, 0.5f);

        pfs::test::setParam (*p, "b2_drive", 80.0f);
        const int slot = p->connect (Params::lfo2, Params::bandTarget (1, Params::drive), 40.0f);
        expectEquals (slot, 0);
        expect (p->addBand (200.0f));
        expectWithinAbsoluteError (value ("x1_freq"), 200.0f, 0.5f);
        expectWithinAbsoluteError (value ("x2_freq"), 1000.0f, 0.5f);
        expectWithinAbsoluteError (value ("b3_drive"), 80.0f, 0.01f);
        expectEquals ((int) value ("mod1_target") - 1, Params::bandTarget (2, Params::drive));

        p->removeBand (0);
        expectEquals (p->getNumBands(), 2);
        expectWithinAbsoluteError (value ("b2_drive"), 80.0f, 0.01f);
        expectWithinAbsoluteError (value ("x1_freq"), 1000.0f, 0.5f);
        expectEquals ((int) value ("mod1_target") - 1, Params::bandTarget (1, Params::drive));
        p->removeBand (1);
        expectEquals ((int) value ("mod1_target"), 0);

        p->getUndoManager().undo();
        expectEquals (p->getNumBands(), 2);
        expectWithinAbsoluteError (value ("b2_drive"), 80.0f, 0.01f);
        for (int i = 0; i < 4; ++i)
            expect (p->addBand (3000.0f + 1000.0f * (float) i));
        expect (! p->addBand (500.0f), "six bands at most");
    }

    void testModulation()
    {
        beginTest ("Modulation: every source moves its target");
        auto swing = [&] (Processor& p, const std::function<void (int, juce::MidiBuffer&)>& atBlock = {}, bool pulses = false)
        {
            auto a = sine (300.0, 0.4f, 1.5);
            if (pulses)
                for (int i = 0; i < a.getNumSamples(); ++i)
                    if ((i / 12000) % 2 == 1)
                        for (int ch = 0; ch < 2; ++ch)
                            a.setSample (ch, i, 0.0f);
            float low = 1, high = 0;
            for (int start = 0; start < a.getNumSamples(); start += 512)
            {
                const int n = std::min (512, a.getNumSamples() - start);
                Audio block (a.getArrayOfWritePointers(), 2, start, n);
                juce::MidiBuffer midi;
                if (atBlock)
                    atBlock (start, midi);
                p.processBlock (block, midi);
                const float live = p.getEngine().getLiveControl (Params::bandTarget (0, Params::drive));
                low = std::min (low, live);
                high = std::max (high, live);
            }
            return high - low;
        };
        auto connected = [&] (int source)
        {
            auto p = make ({ { "b1_drive", 50.0f } });
            p->connect (source, Params::bandTarget (0, Params::drive), 40.0f);
            return p;
        };
        for (int shape = 0; shape < Params::lfoShapes().size(); ++shape)
        {
            auto p = connected (Params::lfo1);
            pfs::test::setParam (*p, "lfo1_shape", (float) shape);
            pfs::test::setParam (*p, "lfo1_rate", 4.0f);
            const bool random = shape == 5 || shape == 6;
            expect (swing (*p) > (random ? 0.1f : 0.35f), Params::lfoShapes()[shape]);
        }
        {
            auto p = connected (Params::follow1);
            pfs::test::setParam (*p, "ef1_release", 25.0f);
            expect (swing (*p, {}, true) > 0.25f, "follower");
        }
        expect (swing (*connected (Params::envelope1), {}, true) > 0.35f, "envelope on audio");
        {
            auto p = connected (Params::follow2);
            pfs::test::setParam (*p, "ef2_transient", 1.0f);
            expect (swing (*p, {}, true) > 0.2f, "transients");
        }
        {
            auto p = connected (Params::envelope2);
            pfs::test::setParam (*p, "eg2_trigger", 0.0f);
            expect (swing (*p) < 0.001f, "no notes, no envelope");
            expect (swing (*p, [] (int start, juce::MidiBuffer& m)
            {
                if (start == 512 * 40) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 100);
                if (start == 512 * 80) m.addEvent (juce::MidiMessage::noteOff (1, 60), 100);
            }) > 0.35f, "envelope on notes");
        }
        auto midiMoves = [&] (int source, const juce::MidiMessage& message)
        {
            return swing (*connected (source), [&] (int start, juce::MidiBuffer& m) { if (start == 512 * 40) m.addEvent (message, 0); });
        };
        expect (midiMoves (Params::velocity, juce::MidiMessage::noteOn (1, 60, 1.0f)) > 0.35f, "velocity");
        expect (midiMoves (Params::keyTrack, juce::MidiMessage::noteOn (1, 96, 1.0f)) > 0.25f, "key");
        expect (midiMoves (Params::modWheel, juce::MidiMessage::controllerEvent (1, 1, 127)) > 0.35f, "mod wheel");
        expect (midiMoves (Params::pitchBend, juce::MidiMessage::pitchWheel (1, 16383)) > 0.35f, "bend");
        expect (midiMoves (Params::aftertouch, juce::MidiMessage::channelPressureChange (1, 127)) > 0.35f, "aftertouch");
        {
            auto p = connected (Params::padX);
            expect (swing (*p, [&p] (int start, juce::MidiBuffer&) { if (start == 512 * 40) pfs::test::setParam (*p, "pad_x", 1.0f); }) > 0.35f, "pad");
        }
        expect (swing (*make ({ { "b1_drive", 50.0f } })) < 0.001f, "nothing connected");
    }

    void testFeedback()
    {
        beginTest ("Feedback: rings at its frequency, stays bounded, and dies when the music stops");
        for (float hz : { 100.0f, 700.0f, 3000.0f })
        {
            auto p = make ({ { "b1_feedback", 95.0f }, { "b1_fbfreq", hz }, { "b1_drive", 60.0f } });
            auto a = noise (-30.0f, 1.0);
            run (*p, a);
            expect (a.getMagnitude (0, a.getNumSamples()) < 4.0f, "runs away at " + juce::String (hz));
            double near = -200, away = -200;
            for (double f = 0.85; f < 1.15; f += 0.01)
                near = std::max (near, toneDb (a, hz * f));
            for (double f = 0.6; f < 0.75; f += 0.01)
                away = std::max (away, toneDb (a, hz * f));
            expect (near > away + 6.0, juce::String (hz) + " Hz: " + juce::String (near - away, 1) + " dB above its surroundings");
            Audio silence (2, 144000);
            silence.clear();
            run (*p, silence);
            expect (silence.getMagnitude (120000, 24000) < 1.0e-5f, "howls on in silence");
        }
    }

    void testDynamics()
    {
        beginTest ("Dynamics: right evens out, left turns down the quiet parts");
        auto spread = [&] (float dynamics)
        {
            auto p = make ({ { "b1_dynamics", dynamics }, { "b1_drive", 0.0f }, { "b1_style", (float) (int) StyleID::softClip } });
            auto loud = sine (300.0, 0.4f, 1.0), quiet = sine (300.0, 0.04f, 1.0);
            run (*p, loud);
            run (*p, quiet);
            return levelDb (loud) - levelDb (quiet);
        };
        expectWithinAbsoluteError (spread (0.0f), 20.0, 0.5);
        expect (spread (100.0f) < 8.0);
        expect (spread (-60.0f) > 30.0);
    }

    void testDelta()
    {
        beginTest ("Delta: plays only what the plugin adds");
        auto p = make ({ { "delta", 1.0f }, { "b1_on", 0.0f } });
        auto a = sine (300.0, 0.4f, 0.5);
        run (*p, a);
        expect (levelDb (a) < -120.0);
        auto q = make ({ { "delta", 1.0f }, { "b1_drive", 40.0f }, { "b1_style", (float) (int) StyleID::softClip } });
        a = sine (300.0, 0.4f, 0.5);
        run (*q, a);
        expect (toneDb (a, 900.0) > toneDb (a, 600.0) + 20.0);
        expect (levelDb (a) > -60.0);
    }

    void testListening()
    {
        beginTest ("Solo and mute: only the chosen bands are heard");
        auto p = make ({ { "bands", 2.0f }, { "x1_freq", 1000.0f }, { "x1_slope", 3.0f }, { "b1_on", 0.0f }, { "b2_on", 0.0f }, { "b1_solo", 1.0f } });
        auto high = sine (6000.0, 0.4f, 0.4), low = sine (100.0, 0.4f, 0.4);
        run (*p, high);
        run (*p, low);
        expect (levelDb (high) < -70.0 && levelDb (low) > -13.0, "solo");
        auto q = make ({ { "bands", 2.0f }, { "x1_freq", 1000.0f }, { "x1_slope", 3.0f }, { "b1_mute", 1.0f }, { "b2_on", 0.0f } });
        high = sine (6000.0, 0.4f, 0.4);
        low = sine (100.0, 0.4f, 0.4);
        run (*q, high);
        run (*q, low);
        expect (levelDb (low) < -70.0 && levelDb (high) > -13.0, "mute");
    }
};

static SaturatorTests saturatorTests;

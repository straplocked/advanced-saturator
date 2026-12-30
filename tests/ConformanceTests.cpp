/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Runs the shared conformance tests (pfs-core/test) on this plugin.
 */
#define PFS_TEST_IMPLEMENTATION 1
#include <pfs_test/pfs_test.h>
#include <pfs_test/Presets.h>
#include <pfs_test/TrackLink.h>
#include <pfs_test/Window.h>
#include <pfs_test/AllPlugins.h>
#include "PluginProcessor.h"

namespace
{
    using juce::AudioProcessor;
    using pfs::test::setParam;

    void setBand (AudioProcessor& p, int b, const char* id, float value) { setParam (p, Params::band (b, id), value); }

    /** Switched off, so the audio passes untouched apart from the delay. */
    pfs::test::Setup idle (const char* name, int quality, int bands = 1, bool linearPhase = false, bool midSide = false)
    {
        return { name, [=] (AudioProcessor& p)
        {
            for (int b = 0; b < bands; ++b)
                setBand (p, b, "on", 0.0f);
            setParam (p, Params::kNumBands, (float) bands);
            setParam (p, Params::kQuality, (float) quality);
            setParam (p, Params::kLinearPhase, linearPhase ? 1.0f : 0.0f);
            setParam (p, Params::kChannelMode, midSide ? 1.0f : 0.0f);
        } };
    }

    void work (AudioProcessor& p, int bands, int quality, bool linearPhase)
    {
        constexpr StyleID styles[] { StyleID::steelIron, StyleID::hotTube, StyleID::warmTape, StyleID::britishCrunch, StyleID::smear, StyleID::crush };
        setParam (p, Params::kNumBands, (float) bands);
        setParam (p, Params::kQuality, (float) quality);
        setParam (p, Params::kLinearPhase, linearPhase ? 1.0f : 0.0f);
        for (int b = 0; b < bands; ++b)
        {
            setBand (p, b, Params::kStyle, (float) (int) styles[b]);
            setBand (p, b, "drive", 45.0f);
            setBand (p, b, "feedback", b == 1 ? 40.0f : 0.0f);
            setBand (p, b, "dynamics", b == 0 ? 40.0f : b == 2 ? -30.0f : 0.0f);
            setBand (p, b, "highcut", 9000.0f);
            setBand (p, b, "lowcut", 60.0f);
            setBand (p, b, "bump", 1.0f);
            setBand (p, b, "bass", 3.0f);
        }
    }

    pfs::test::Setup busy (const char* name, int bands, int quality, bool linearPhase = false)
    {
        return { name, [=] (AudioProcessor& p) { work (p, bands, quality, linearPhase); } };
    }

    pfs::test::Config makeConfig()
    {
        pfs::test::Config c;
        c.category = "AdvancedSaturator";
        c.create = [] { return std::make_unique<AdvancedSaturatorProcessor>(); };
        c.neutral = { idle ("quality off", 0), idle ("2x", 1), idle ("4x", 2), idle ("16x", 4),
                      idle ("linear phase", 0, 4, true), idle ("linear phase, 4x, mid/side", 2, 3, true, true) };
        c.busy = { busy ("one band", 1, 2), busy ("six bands", 6, 1), busy ("linear phase", 3, 0, true),
                   { "modulated", [] (AudioProcessor& p)
                     {
                         work (p, 2, 0, false);
                         constexpr float targets[] { 0, 5, 8, 14 };      // drive, high cut, feedback frequency, level
                         for (int i = 0; i < 4; ++i)
                         {
                             setParam (p, Params::slot (i, "source"), (float) (Params::lfo1 + 2 * i));
                             setParam (p, Params::slot (i, "target"), targets[i] + 1.0f);
                             setParam (p, Params::slot (i, "amount"), 30.0f);
                         }
                         setParam (p, Params::lfo (0, "rate"), 7.0f);
                     } } };

        // All bands run the same code: sweep the first one, and one of each modulation source
        c.sweepBase = [] (AudioProcessor& p)
        {
            setParam (p, Params::kNumBands, 2.0f);
            setBand (p, 0, "drive", 50.0f);
            setParam (p, Params::slot (0, "source"), (float) Params::lfo1);
            setParam (p, Params::slot (0, "target"), 1.0f);
            setParam (p, Params::slot (0, "amount"), 25.0f);
        };
        c.sweepParam = [] (const juce::String& id)
        {
            if (id.startsWith ("b") && id[2] == '_')       return id.startsWith ("b1_");
            if (id.startsWith ("x") && id[2] == '_')       return id.startsWith ("x1_");
            if (id.startsWith ("lfo"))                     return id.startsWith ("lfo1_");
            if (id.startsWith ("ef") || id.startsWith ("eg")) return id[2] == '1';
            if (id.startsWith ("mod"))                     return id.startsWith ("mod1_");
            return true;
        };
        // At +36 dB any wave comes out square, and its edges are jumps
        c.mayClick = { "input_gain" };
        pfs::test::addFactoryPresets<AdvancedSaturatorProcessor> (c);
        return c;
    }
}

static pfs::test::ConformanceTests conformanceTests (makeConfig());
static pfs::test::TrackLinkTests<AdvancedSaturatorProcessor> trackLinkTests ("AdvancedSaturator");
static pfs::test::PresetTests<AdvancedSaturatorProcessor> presetTests ("AdvancedSaturator", "mix");
static pfs::test::WindowTests<AdvancedSaturatorProcessor> windowTests ("AdvancedSaturator");
static pfs::test::AllPluginsTests<AdvancedSaturatorProcessor> allPluginsTests ("AdvancedSaturator");

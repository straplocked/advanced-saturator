/*
 * Advanced Saturator - open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <pfs_test/Presets.h>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const pfs::test::TemporaryPresetFolder presets;

    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);

    // An argument runs only the tests whose name contains it, e.g. "Saturation"
    juce::Array<juce::UnitTest*> tests;
    for (auto* test : juce::UnitTest::getTestsInCategory ("AdvancedSaturator"))
        if (argc < 2 || test->getName().containsIgnoreCase (argv[1]))
            tests.add (test);
    runner.runTests (tests);

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        failures += runner.getResult (i)->failures;

    std::printf ("\n%d test group(s), %d failure(s)\n", runner.getNumResults(), failures);
    return failures > 0 ? 1 : 0;
}

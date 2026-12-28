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

#include "FactoryPresets.h"
#include "../dsp/SaturationStyles.h"
#include "../parameters/ParameterIDs.h"

namespace
{

using Setting = std::pair<juce::String, float>;
using S = StyleID;

/** One band. What is left out keeps its default. */
struct Band
{
    StyleID style = S::warmTube;
    float drive = 20;
    float mix = 100, level = 0;
    float lowCut = 20, tone = 0, highCut = 20000;
    float bias = 0, dynamics = 0, feedback = 0, pitch = 220;
    float bass = 0, mid = 0, treble = 0, presence = 0;
    float drivePan = 0, pan = 0;
    bool slam = false, bump = false, steep = false, off = false;
};

struct Connection
{
    int source, band;       // bands count from 0
    Params::BandControl control;
    float amount;
};

struct Sound
{
    std::vector<Band> bands;
    std::vector<float> crossovers {};
    float mix = 100, output = 0;
    std::vector<Connection> modulation {};
    std::vector<Setting> more {};
};

enum LfoShape { sine, triangle, sawUp, sawDown, square, sampleHold, drift, steps };
enum Division { bars8, bars4, bars2, bar, half, quarter, eighth, sixteenth, thirtySecond, dottedHalf, dottedQuarter, dottedEighth };

std::vector<Setting> freeLfo (int index, LfoShape shape, float hz, float smooth = 0)
{
    return { { Params::lfo (index, "shape"), (float) shape }, { Params::lfo (index, "rate"), hz }, { Params::lfo (index, "smooth"), smooth } };
}
std::vector<Setting> syncedLfo (int index, LfoShape shape, Division division, float smooth = 0)
{
    return { { Params::lfo (index, "shape"), (float) shape }, { Params::lfo (index, "sync"), 1.0f },
             { Params::lfo (index, "div"), (float) division }, { Params::lfo (index, "smooth"), smooth } };
}
std::vector<Setting> pattern (int index, std::array<float, Constants::kNumLfoSteps> values)
{
    std::vector<Setting> s;
    for (int i = 0; i < Constants::kNumLfoSteps; ++i)
        s.emplace_back (Params::lfoStep (index, i), values[(size_t) i]);
    return s;
}
std::vector<Setting> follower (int index, float gain, float attack, float release, bool transients = false)
{
    return { { Params::follower (index, "gain"), gain }, { Params::follower (index, "attack"), attack },
             { Params::follower (index, "release"), release }, { Params::follower (index, "transient"), transients ? 1.0f : 0.0f } };
}
std::vector<Setting> operator+ (std::vector<Setting> a, const std::vector<Setting>& b)
{
    a.insert (a.end(), b.begin(), b.end());
    return a;
}
std::vector<Setting> midSide()     { return { { Params::kChannelMode, 1.0f } }; }
std::vector<Setting> linearPhase() { return { { Params::kLinearPhase, 1.0f } }; }

pfs::Preset makePreset (const char* name, const char* category, const char* hint, const Sound& sound)
{
    using namespace Params;
    pfs::Preset preset { name, category, hint, true, {}, {} };
    auto& v = preset.values;
    v.emplace_back (kNumBands, (float) sound.bands.size());
    v.emplace_back (kGlobal[globalMix].id, sound.mix);
    v.emplace_back (kGlobal[outputGain].id, sound.output);
    for (size_t i = 0; i < sound.crossovers.size(); ++i)
        v.emplace_back (crossoverFreq ((int) i), sound.crossovers[i]);
    for (size_t i = 0; i < sound.bands.size(); ++i)
    {
        const auto& b = sound.bands[i];
        const int n = (int) i;
        v.emplace_back (band (n, kStyle), (float) (int) b.style);
        for (const auto& [control, value] : std::initializer_list<std::pair<BandControl, float>> {
                 { drive, b.drive }, { drivePan, b.drivePan }, { bias, b.bias }, { lowCut, b.lowCut }, { tone, b.tone }, { highCut, b.highCut },
                 { dynamics, b.dynamics }, { feedback, b.feedback }, { feedbackFreq, b.pitch }, { bass, b.bass }, { mid, b.mid },
                 { treble, b.treble }, { presence, b.presence }, { Params::mix, b.mix }, { level, b.level }, { pan, b.pan } })
            v.emplace_back (band (n, control), value);
        for (const auto& [control, value] : std::initializer_list<std::pair<BandSwitch, bool>> { { on, ! b.off }, { slam, b.slam }, { bump, b.bump }, { steep, b.steep } })
            v.emplace_back (band (n, control), value ? 1.0f : 0.0f);
    }
    for (size_t i = 0; i < sound.modulation.size(); ++i)
    {
        const auto& m = sound.modulation[i];
        v.emplace_back (slot ((int) i, "source"), (float) m.source);
        v.emplace_back (slot ((int) i, "target"), (float) bandTarget (m.band, m.control) + 1.0f);
        v.emplace_back (slot ((int) i, "amount"), m.amount);
    }
    for (const auto& setting : sound.more)
        v.push_back (setting);
    return preset;
}

} // namespace

std::vector<pfs::Preset> FactoryPresets::getAll()
{
    using namespace Params;
    std::vector<pfs::Preset> presets;
    auto add = [&presets] (const char* name, const char* category, const char* hint, const Sound& s) { presets.push_back (makePreset (name, category, hint, s)); };

    //==========================================================================
    add ("Vocal Warmth", "Vocals", "A tube that you feel more than hear. More Drive for more body.",
         { .bands = { { .style = S::warmTube, .drive = 32, .lowCut = 90, .dynamics = 15 } } });
    add ("Vocal Up Front", "Vocals", "Grit in the mids only: words cut through, lows and air stay clean.",
         { .bands = { { .style = S::masterTape, .drive = 25 }, { .style = S::britDesk, .drive = 55, .level = 1, .dynamics = 25 }, { .style = S::cleanTube, .drive = 25 } }, .crossovers = { 250, 4500 } });
    add ("Vocal Tape Double", "Vocals", "Thick and a little soft on top, like a good reel machine.",
         { .bands = { { .style = S::warmTape, .drive = 45, .lowCut = 80, .dynamics = 20, .presence = 2 } } });
    add ("Vocal Parallel Crunch", "Vocals", "Heavy dirt under the clean voice. Mix sets how much.",
         { .bands = { { .style = S::americanCrunch, .drive = 60, .lowCut = 180, .highCut = 7000, .dynamics = 50 } }, .mix = 35 });
    add ("Vocal Rock Edge", "Vocals", "A preamp turned up too far, for choruses.",
         { .bands = { { .style = S::britDesk, .drive = 66, .lowCut = 110, .tone = 12, .highCut = 12000 } }, .mix = 80 });
    add ("Vocal Megaphone", "Vocals", "Narrow, loud and rude.",
         { .bands = { { .style = S::hardClip, .drive = 62, .lowCut = 600, .highCut = 3600, .dynamics = 40, .mid = 4, .bump = true, .steep = true } } });
    add ("Vocal Telephone", "Vocals", "The other end of a bad line.",
         { .bands = { { .style = S::germaniumDesk, .drive = 45, .lowCut = 420, .highCut = 3300, .dynamics = 35, .steep = true } } });
    add ("Scream Glue", "Vocals", "Holds loud vocals together and gives them teeth.",
         { .bands = { { .style = S::steelIron, .drive = 35 }, { .style = S::hotTube, .drive = 55, .dynamics = 45 }, { .style = S::hotTape, .drive = 40 } }, .crossovers = { 200, 3500 } });
    add ("Whisper Closer", "Vocals", "Brings up what is quiet and warms it. Great for close, soft singing.",
         { .bands = { { .style = S::triode, .drive = 42, .lowCut = 100, .dynamics = 65, .presence = 2 } } });

    //==========================================================================
    add ("Podcast Body", "Talk & Comedy", "Fuller, closer speech without sounding processed.",
         { .bands = { { .style = S::steelIron, .drive = 38, .lowCut = 70 }, { .style = S::warmTube, .drive = 28, .dynamics = 30 } }, .crossovers = { 260 } });
    add ("Old Newsreel", "Talk & Comedy", "A cinema speaker in 1938. Slight wobble included.",
         { .bands = { { .style = S::cassette, .drive = 58, .lowCut = 350, .highCut = 3800, .dynamics = 45, .mid = 3, .steep = true } },
           .modulation = { { lfo1, 0, level, 3 } }, .more = freeLfo (0, drift, 5.0f) });
    add ("Walkie-Talkie", "Talk & Comedy", "Over. It clips, it hisses back, it cuts out when you stop.",
         { .bands = { { .style = S::crush, .drive = 48, .lowCut = 500, .highCut = 3500, .dynamics = -40, .mid = 4, .steep = true } } });
    add ("Drive-Through Speaker", "Talk & Comedy", "Would you like to understand anything with that?",
         { .bands = { { .style = S::brokenTube, .drive = 62, .lowCut = 450, .highCut = 4200, .dynamics = 40, .feedback = 25, .pitch = 780, .steep = true } } });
    add ("Demon Voice", "Talk & Comedy", "Adds the voice an octave down. Speak slowly.",
         { .bands = { { .style = S::drop, .drive = 42, .lowCut = 60, .tone = -30, .dynamics = 30, .bass = 3 } } });
    add ("Robot Announcer", "Talk & Comedy", "A buzzing, metallic tone on every word.",
         { .bands = { { .style = S::fold, .drive = 45, .lowCut = 200, .highCut = 7000, .dynamics = 40, .feedback = 45, .pitch = 130 } } });
    add ("Angry Neighbour", "Talk & Comedy", "Through the wall: only lows, and they are upset.",
         { .bands = { { .style = S::heavyIron, .drive = 65, .highCut = 520, .dynamics = 45, .bass = 3, .steep = true } } });

    //==========================================================================
    add ("Drum Bus Glue", "Drums", "Tape on the whole kit. Rounds the peaks, fills the gaps.",
         { .bands = { { .style = S::masterTape, .drive = 45, .dynamics = 15 } } });
    add ("Drum Bus Three Ways", "Drums", "Iron for the kick, desk for the snare, tape for the cymbals.",
         { .bands = { { .style = S::steelIron, .drive = 45 }, { .style = S::britDesk, .drive = 52, .dynamics = 20 }, { .style = S::warmTape, .drive = 40, .level = -1 } }, .crossovers = { 130, 4500 } });
    add ("Drums Smashed", "Drums", "Everything at once, blended under the clean kit.",
         { .bands = { { .style = S::pentode, .drive = 48, .lowCut = 60, .highCut = 9000, .dynamics = 70, .slam = true } }, .mix = 30 });
    add ("Kick Weight", "Drums", "More low end by overtones, not by level. The bump sits right above the cut.",
         { .bands = { { .style = S::steelIron, .drive = 55, .lowCut = 48, .treble = 1.5f, .bump = true } } });
    add ("Kick Click", "Drums", "Leaves the lows alone and sharpens the beater.",
         { .bands = { { .off = true }, { .style = S::hardClip, .drive = 50, .level = 2, .presence = 2 } }, .crossovers = { 900 } });
    add ("Snare Crack", "Drums", "Bites on the hit and lets go. The follower opens the drive.",
         { .bands = { { .style = S::britDesk, .drive = 42, .lowCut = 120, .tone = 20, .treble = 2 } },
           .modulation = { { follow1, 0, drive, 30 } }, .more = follower (0, 6, 1, 90, true) });
    add ("Snare Fat", "Drums", "Pads out a thin snare around 200 Hz.",
         { .bands = { { .style = S::hotTape, .drive = 40, .lowCut = 130, .bass = 1.5f, .bump = true } } });
    add ("Tom Growl", "Drums", "Low, round and a bit mean.",
         { .bands = { { .style = S::heavyIron, .drive = 50, .lowCut = 60, .presence = 2, .bump = true } } });
    add ("Cymbals Tamed", "Drums", "Tape takes the edge off the top. The rest stays as it is.",
         { .bands = { { .off = true }, { .style = S::warmTape, .drive = 60, .level = -1 } }, .crossovers = { 3500 } });
    add ("E-Drums Alive", "Drums", "Electronic drums hit harder and vary a little from hit to hit.",
         { .bands = { { .style = S::reelPreamp, .drive = 44, .dynamics = -12 } },
           .modulation = { { lfo1, 0, tone, 8 }, { lfo2, 0, drive, 5 } }, .more = freeLfo (0, sampleHold, 7.3f, 20) + freeLfo (1, drift, 3.1f) });
    add ("Room Mics Explode", "Drums", "Huge and crushed. Put it on the room pair.",
         { .bands = { { .style = S::pentode, .drive = 78, .lowCut = 70, .highCut = 10000, .dynamics = 75 } } });
    add ("Loop Dusty", "Drums", "An old sampler and a worn tape.",
         { .bands = { { .style = S::cassette, .drive = 50, .tone = -10 }, { .style = S::crush, .drive = 34, .mix = 60, .highCut = 9500 } }, .crossovers = { 1200 } });
    add ("808 On Small Speakers", "Drums", "Overtones for the sub, so that a phone can play it.",
         { .bands = { { .style = S::triode, .drive = 60, .highCut = 5000, .bias = 25, .dynamics = 25 } }, .mix = 70 });

    //==========================================================================
    add ("DI To Clean Amp", "Guitars", "Turns a direct guitar into something you want to play.",
         { .bands = { { .style = S::americanClean, .drive = 40, .lowCut = 80, .highCut = 5200, .steep = true } } });
    add ("Small Combo", "Guitars", "Breaks up when you dig in.",
         { .bands = { { .style = S::americanCrunch, .drive = 40, .lowCut = 100, .highCut = 5000, .mid = 1.5f, .steep = true } } });
    add ("Rhythm Bark", "Guitars", "Upper mids that stay in front of the drums.",
         { .bands = { { .style = S::britishCrunch, .drive = 48, .lowCut = 110, .highCut = 5400, .steep = true } } });
    add ("Singing Lead", "Guitars", "Long notes. Hold one and the feedback joins in.",
         { .bands = { { .style = S::britishLead, .drive = 50, .lowCut = 130, .highCut = 5000, .feedback = 18, .pitch = 440, .steep = true } } });
    add ("Modern Wall", "Guitars", "Tight and heavy, with the pauses cut clean.",
         { .bands = { { .style = S::modernGain, .drive = 46, .lowCut = 95, .highCut = 5200, .dynamics = -35, .bass = 2, .steep = true } } });
    add ("Velcro Fuzz", "Guitars", "A dying battery: it sputters and chokes.",
         { .bands = { { .style = S::germaniumDesk, .drive = 58, .lowCut = 90, .highCut = 6000, .bias = 80, .slam = true } } });
    add ("Amp Track Thicker", "Guitars", "For guitars that already went through an amp.",
         { .bands = { { .style = S::steelIron, .drive = 25 }, { .style = S::hotTape, .drive = 38 } }, .crossovers = { 300 } });
    add ("Acoustic Wood", "Guitars", "Warms the body and leaves the strings clear.",
         { .bands = { { .style = S::warmTube, .drive = 38 }, { .style = S::cleanTube, .drive = 25, .presence = 1 } }, .crossovers = { 1500 } });

    //==========================================================================
    add ("Bass Audible", "Bass", "You hear the notes on any speaker, and the low end stays put.",
         { .bands = { { .style = S::nickelIron, .drive = 35 }, { .style = S::hotTube, .drive = 45, .dynamics = 25 } }, .crossovers = { 180 } });
    add ("Bass Tube Amp", "Bass", "Round, warm and full.",
         { .bands = { { .style = S::hotTube, .drive = 36, .lowCut = 35, .highCut = 5500 } } });
    add ("Bass Clean Lows Dirty Top", "Bass", "Amp grit above 250 Hz over untouched lows.",
         { .bands = { { .off = true }, { .style = S::britishCrunch, .drive = 52, .level = -2, .highCut = 5000, .dynamics = 30, .steep = true } }, .crossovers = { 250 } });
    add ("Bass Fuzz Safe", "Bass", "Full fuzz that does not eat the sub.",
         { .bands = { { .style = S::softClip, .drive = 30, .dynamics = 30 }, { .style = S::modernGain, .drive = 48, .level = -3, .highCut = 4500 } }, .crossovers = { 140 } });
    add ("Bass Growl", "Bass", "Digs in with your playing: harder notes, more teeth.",
         { .bands = { { .style = S::steelIron, .drive = 35 }, { .style = S::pentode, .drive = 38, .mid = 2 } }, .crossovers = { 160 },
           .modulation = { { follow1, 1, drive, 35 } }, .more = follower (0, 6, 8, 160) });
    add ("Bass Octave Below", "Bass", "Adds a floor under a thin bass or a guitar.",
         { .bands = { { .style = S::drop, .drive = 30, .highCut = 2500, .bass = 2 } }, .mix = 55 });

    //==========================================================================
    add ("Synth Analog Warmer", "Synths", "Takes the glass out of a digital synth.",
         { .bands = { { .style = S::reelPreamp, .drive = 42, .tone = -8 } },
           .modulation = { { lfo1, 0, bias, 10 } }, .more = freeLfo (0, drift, 0.6f) });
    add ("Pad In Motion", "Synths", "Each band breathes at its own speed.",
         { .bands = { { .style = S::warmTube, .drive = 30 }, { .style = S::warmTape, .drive = 40 }, { .style = S::triode, .drive = 35 } }, .crossovers = { 350, 2500 },
           .modulation = { { lfo1, 0, drive, 20 }, { lfo2, 1, pan, 35 }, { lfo3, 2, drive, 25 }, { lfo3, 2, pan, -35 } },
           .more = freeLfo (0, sine, 0.13f) + freeLfo (1, sine, 0.21f) + freeLfo (2, triangle, 0.34f) });
    add ("Fold Wobble", "Synths", "The wave folds in time with the song. For bass and leads.",
         { .bands = { { .style = S::fold, .drive = 48, .highCut = 9000 } },
           .modulation = { { lfo1, 0, drive, 28 }, { lfo1, 0, highCut, 25 } }, .more = syncedLfo (0, sine, quarter) });
    add ("Lead Edge", "Synths", "Hard and bright, but not thin.",
         { .bands = { { .style = S::pentode, .drive = 55, .tone = 15, .highCut = 13000 } } });
    add ("Game Console", "Synths", "Few bits, big smile.",
         { .bands = { { .style = S::crush, .drive = 58 } } });
    add ("Step Crusher", "Synths", "The bits change on every eighth note.",
         { .bands = { { .style = S::crush, .drive = 45 } },
           .modulation = { { lfo1, 0, drive, 38 } }, .more = syncedLfo (0, steps, bar, 5) + pattern (0, { -1.0f, 0.2f, -0.4f, 1.0f, -1.0f, 0.6f, -0.2f, 0.8f }) });
    add ("Wide Grit", "Synths", "Only the sides get dirty. The middle stays firm.",
         { .bands = { { .style = S::britDesk, .drive = 60, .drivePan = -100 } }, .more = midSide() });

    //==========================================================================
    add ("Jam Rough Mix", "Jams", "On the whole jam: a bit of tape and iron, so it sounds like a record sooner.",
         { .bands = { { .style = S::steelIron, .drive = 32 }, { .style = S::masterTape, .drive = 40, .dynamics = 15 } }, .crossovers = { 150 } });
    add ("Jam Room Mic", "Jams", "Makes one mic in the room sound big on purpose.",
         { .bands = { { .style = S::hotTape, .drive = 52, .lowCut = 50, .dynamics = 55, .presence = 1.5f } } });
    add ("Jam On Cassette", "Jams", "The band demo from the glove box.",
         { .bands = { { .style = S::cassette, .drive = 50, .lowCut = 60, .highCut = 9500 } },
           .modulation = { { lfo1, 0, level, 2 }, { lfo2, 0, highCut, 5 } }, .more = freeLfo (0, drift, 2.0f) + freeLfo (1, drift, 0.7f) });
    add ("Jam Boombox", "Jams", "Loud, boxy and proud, for an intro before the full mix drops in.",
         { .bands = { { .style = S::hardClip, .drive = 48, .lowCut = 170, .highCut = 5500, .dynamics = 40, .mid = 2, .bump = true, .steep = true } } });

    //==========================================================================
    add ("Mix Bus Iron", "Buses", "Transformer weight in the lows. Hardly any grit.",
         { .bands = { { .style = S::nickelIron, .drive = 48 } } });
    add ("Desk Sum", "Buses", "The sound of many channels through one desk.",
         { .bands = { { .style = S::britDesk, .drive = 26 } } });
    add ("Low End Thicker", "Buses", "Works below 200 Hz only.",
         { .bands = { { .style = S::steelIron, .drive = 52 }, { .off = true } }, .crossovers = { 200 } });
    add ("Synth Bus Together", "Buses", "Tube and tape hold a stack of synths in one place.",
         { .bands = { { .style = S::warmTube, .drive = 30 }, { .style = S::warmTape, .drive = 38, .dynamics = 15 } }, .crossovers = { 500 } });
    add ("Parallel Dirt", "Buses", "Put it on a send, or turn up Mix here.",
         { .bands = { { .style = S::americanCrunch, .drive = 55, .lowCut = 150, .highCut = 8000, .dynamics = 40 } }, .mix = 20 });

    //==========================================================================
    add ("Master Tape Pass", "Mastering", "One pass through a clean machine. Raise Drive until you hear it, then back off.",
         { .bands = { { .style = S::masterTape, .drive = 30 } } });
    add ("Master Tube Touch", "Mastering", "A little more even harmonics, a little more depth.",
         { .bands = { { .style = S::cleanTube, .drive = 34 } }, .mix = 70 });
    add ("Master Three Bands", "Mastering", "Iron below, tube in the middle, tape on top. All of it gentle.",
         { .bands = { { .style = S::nickelIron, .drive = 36 }, { .style = S::cleanTube, .drive = 32 }, { .style = S::masterTape, .drive = 34 } }, .crossovers = { 140, 5000 } });
    add ("Master Clip Peaks", "Mastering", "Shaves the peaks before the limiter. Watch how often it glows.",
         { .bands = { { .style = S::softClip, .drive = 26 } } });
    add ("Master Side Sparkle", "Mastering", "Air on the sides, nothing in the middle.",
         { .bands = { { .off = true }, { .style = S::triode, .drive = 45, .presence = 1, .drivePan = -100 } }, .crossovers = { 4000 }, .more = midSide() + linearPhase() });

    //==========================================================================
    add ("Howling Follower", "Creative", "Feedback that rises with your playing and falls silent when you stop.",
         { .bands = { { .style = S::hotTube, .drive = 45, .highCut = 7000, .dynamics = 20, .feedback = 30, .pitch = 330 } },
           .modulation = { { follow1, 0, feedback, 45 }, { lfo1, 0, feedbackFreq, 6 } }, .more = follower (0, 3, 40, 500) + freeLfo (0, triangle, 0.2f) });
    add ("Pad Destroyer", "Creative", "The XY pad: right is more, up is brighter. Record the moves.",
         { .bands = { { .style = S::fold, .drive = 45, .highCut = 5000, .feedback = 10, .pitch = 180 } },
           .modulation = { { padX, 0, drive, 45 }, { padX, 0, feedback, 30 }, { padY, 0, highCut, 35 }, { padY, 0, feedbackFreq, 30 } } });
    add ("Haunted Radio", "Creative", "It never stays on the station.",
         { .bands = { { .style = S::brokenTube, .drive = 50, .lowCut = 350, .highCut = 3500, .dynamics = 30, .steep = true } },
           .modulation = { { lfo1, 0, lowCut, 15 }, { lfo1, 0, highCut, 15 }, { lfo2, 0, drive, 30 }, { lfo2, 0, level, -8 } },
           .more = freeLfo (0, drift, 0.8f) + freeLfo (1, sampleHold, 4.0f, 30) });
    add ("Rhythm Gates", "Creative", "Three bands take turns in time with the song.",
         { .bands = { { .style = S::steelIron, .drive = 50 }, { .style = S::hotTape, .drive = 55, .level = -6 }, { .style = S::pentode, .drive = 50, .level = -6 } }, .crossovers = { 200, 2000 },
           .modulation = { { lfo1, 1, level, 14 }, { lfo2, 2, level, 14 }, { lfo2, 1, drive, 15 } },
           .more = syncedLfo (0, steps, bar, 8) + pattern (0, { 1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, 1.0f })
                 + syncedLfo (1, steps, bar, 8) + pattern (1, { -1.0f, 1.0f, -1.0f, 0.5f, 1.0f, -1.0f, 1.0f, -1.0f }) });
    add ("Wet Paint", "Creative", "Smears the sound. The harder you play, the further it runs.",
         { .bands = { { .style = S::smear, .drive = 45, .highCut = 9000 } },
           .modulation = { { follow1, 0, drive, 40 } }, .more = follower (0, 4, 20, 400) });
    add ("Octave Ghost", "Creative", "An octave above, with grit. Single notes work best.",
         { .bands = { { .style = S::rectify, .drive = 42, .lowCut = 80, .highCut = 6500 } }, .mix = 60 });
    add ("Audio-Rate Buzz", "Creative", "The LFO runs so fast that it becomes a tone of its own.",
         { .bands = { { .style = S::warmTube, .drive = 45, .level = -6 } },
           .modulation = { { lfo1, 0, level, 25 }, { lfo2, 0, drive, 20 } }, .more = freeLfo (0, sine, 82.0f) + freeLfo (1, sine, 0.3f) });
    return presets;
}

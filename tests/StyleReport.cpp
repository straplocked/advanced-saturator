/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Prints what every style does to a sine: harmonics (dB below the fundamental),
 * level with Auto Gain and CPU time. Not a test; for tuning styles.
 */
#include "dsp/StyleKernel.h"
#include "utils/MathUtils.h"
#include <chrono>

int main()
{
    constexpr double rate = 192000.0;
    const auto& loudness = StyleLoudness::get();
    for (float hz : { 60.0f, 1000.0f })
        for (float drive : { 0.0f, 20.0f, 50.0f, 100.0f })
        {
            std::printf ("\n%.0f Hz, drive %.0f %%          level    H2    H3    H4    H5    H6    H7   thd%%   ns\n", hz, drive);
            for (int s = 0; s < kNumStyles; ++s)
            {
                StyleKernel k;
                k.prepare (rate);
                k.setStyle ((StyleID) s);
                const float db = -12.0f + 0.48f * drive;
                k.setDrive (db, 0);
                const float gain = MathUtils::dbToGain (db) * k.getStyleGain(), amp = MathUtils::dbToGain (-15.0f);
                const float makeup = MathUtils::dbToGain (loudness.makeupDb ((StyleID) s, -18.0f, db));
                const int skip = (int) rate / 2, n = (int) (rate / 10) * 2;
                std::array<double, 9> re {}, im {};
                const auto t0 = std::chrono::steady_clock::now();
                for (int i = 0; i < skip + n; ++i)
                {
                    const double w = 6.283185307179586 * hz * i / rate;
                    const float y = k.process (amp * (float) std::sin (w), gain) * makeup;
                    if (i >= skip)
                        for (size_t h = 1; h < re.size(); ++h) { re[h] += y * std::cos (w * (double) h); im[h] += y * std::sin (w * (double) h); }
                }
                const double ns = std::chrono::duration<double, std::nano> (std::chrono::steady_clock::now() - t0).count() / (skip + n);
                auto mag = [&] (size_t h) { return 2.0 * std::hypot (re[h], im[h]) / n; };
                double sum = 0;
                std::printf ("%-18s %8.1f", getStyle (s).name, 20 * std::log10 (mag (1) / amp + 1e-9));
                for (size_t h = 2; h < 9; ++h) { sum += mag (h) * mag (h); if (h < 8) std::printf (" %5.0f", 20 * std::log10 (mag (h) / mag (1) + 1e-9)); }
                std::printf (" %6.2f %4.0f\n", 100 * std::sqrt (sum) / mag (1), ns);
            }
        }
}

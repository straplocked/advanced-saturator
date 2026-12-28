/*
 * Advanced Saturator - Open-source saturation plugin
 * Copyright (C) 2026 Advanced Saturator contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

/**
 * Linear-phase oversampling, 1x to 16x, for many channels and short blocks.
 *
 * Does the same as pfs::Oversampler, several times faster: one instance per
 * plugin carries up to six stereo bands in pieces of 32 samples, where JUCE's
 * filters spend most of their time moving their history around.
 *
 * Each doubling is a half-band filter. Every other tap of those is zero, so one
 * of the two output phases is a plain delay. The first doubling is steep (flat
 * to 0.45 of the host's rate); the later ones only see the empty space above.
 * The latency is a whole number of host samples, exact at every frequency.
 */
class FastOversampler
{
public:
    static constexpr int kMaxFactorIndex = 4;

    void prepare (int maxBlock, int numChannels)
    {
        for (int s = 0; s < kMaxFactorIndex; ++s)
            stages[(size_t) s].prepare (kHalfLengths[(size_t) s], maxBlock << s, numChannels);
        aligned.assign ((size_t) numChannels, std::vector<float> (kMaxAlign, 0.0f));
        setFactor (factorIndex);
    }

    void reset() noexcept
    {
        for (auto& s : stages)
            s.reset();
        for (auto& line : aligned)
            std::fill (line.begin(), line.end(), 0.0f);
        alignPosition = 0;
    }

    void setFactor (int index) noexcept
    {
        factorIndex = std::clamp (index, 0, kMaxFactorIndex);
        latency = latencyFor (factorIndex, alignLength);
        reset();
    }

    int getFactor() const noexcept          { return 1 << factorIndex; }
    int getFactorIndex() const noexcept     { return factorIndex; }
    int getLatencySamples() const noexcept  { return latency; }
    static int getMaxLatencySamples() noexcept
    {
        int unused = 0;
        return latencyFor (kMaxFactorIndex, unused);
    }

    /** Pointers to the oversampled audio, valid until the next call. At 1x this is `audio` itself. */
    float* const* upsample (float* const* audio, int used, int n) noexcept
    {
        float* const* current = audio;
        for (int s = 0; s < factorIndex; ++s, n *= 2)
            current = stages[(size_t) s].up (current, used, n);
        if (alignLength > 0)
        {
            int p = alignPosition;
            for (int ch = 0; ch < used; ++ch)
            {
                p = alignPosition;
                for (int i = 0; i < n; ++i)
                {
                    std::swap (aligned[(size_t) ch][(size_t) p], current[ch][i]);
                    p = p + 1 == alignLength ? 0 : p + 1;
                }
            }
            alignPosition = p;
        }
        return current;
    }

    /** Takes what upsample() returned back to the host's rate. `n`: host samples. */
    void downsample (float* const* audio, int used, int n) noexcept
    {
        for (int s = factorIndex; --s >= 0;)
            stages[(size_t) s].down (s == 0 ? audio : stages[(size_t) s - 1].getOutput(), used, n << s);
    }

private:
    // M: a filter has 2 M + 1 taps and delays by M samples at its fast rate
    static constexpr std::array<int, kMaxFactorIndex> kHalfLengths { 63, 15, 9, 7 };
    static constexpr int kMaxAlign = 16;

    static int latencyFor (int index, int& align) noexcept
    {
        double samples = 0;
        for (int s = 0; s < index; ++s)
            samples += (double) kHalfLengths[(size_t) s] / (double) (1 << s);
        const int whole = (int) std::ceil (samples - 1.0e-9);
        align = (int) std::lround ((whole - samples) * (double) (1 << index));
        return whole;
    }

    class Stage
    {
    public:
        void prepare (int halfLength, int maxInput, int numChannels)
        {
            M = halfLength;
            taps.resize ((size_t) M + 1);
            // Kaiser window for 110 dB; only the taps at even positions are kept
            constexpr double beta = 0.1102 * (110.0 - 8.7);
            double sum = 0;
            for (int j = 0; j <= M; ++j)
            {
                const double x = 2.0 * j - M, r = x / (M + 1.0);
                const double sinc = std::sin (0.5 * 3.14159265358979323846 * x) / (3.14159265358979323846 * x);
                const double h = sinc * bessel (beta * std::sqrt (1.0 - r * r)) / bessel (beta);
                taps[(size_t) j] = (float) h;
                sum += h;
            }
            for (auto& t : taps)
                t = (float) (t * 0.5 / sum);    // both phases with the same gain, exactly
            const auto size = (size_t) (M + maxInput + 1);
            low.assign ((size_t) numChannels, std::vector<float> (size, 0.0f));
            even = odd = low;
            fast.assign ((size_t) numChannels, std::vector<float> ((size_t) maxInput * 2, 0.0f));
            pointers.clear();
            for (auto& f : fast)
                pointers.push_back (f.data());
        }

        void reset() noexcept
        {
            for (auto* set : { &low, &even, &odd })
                for (auto& line : *set)
                    std::fill (line.begin(), line.end(), 0.0f);
        }

        float* const* getOutput() const noexcept { return pointers.data(); }

        float* const* up (float* const* in, int used, int n) noexcept
        {
            for (int ch = 0; ch < used; ++ch)
            {
                float* h = low[(size_t) ch].data();     // M old samples, then the new ones
                std::copy (in[ch], in[ch] + n, h + M);
                float* out = pointers[(size_t) ch];
                for (int i = 0; i < n; ++i)
                {
                    out[2 * i] = 2.0f * convolve (h + i);
                    out[2 * i + 1] = h[i + M - (M - 1) / 2];
                }
                std::copy (h + n, h + n + M, h);
            }
            return pointers.data();
        }

        void down (float* const* out, int used, int n) noexcept
        {
            for (int ch = 0; ch < used; ++ch)
            {
                const float* in = pointers[(size_t) ch];
                float* e = even[(size_t) ch].data();
                float* o = odd[(size_t) ch].data();
                for (int i = 0; i < n; ++i)
                {
                    e[M + i] = in[2 * i];
                    o[M + i] = in[2 * i + 1];
                }
                for (int i = 0; i < n; ++i)
                    out[ch][i] = convolve (e + i) + 0.5f * o[i + M - (M + 1) / 2];
                std::copy (e + n, e + n + M, e);
                std::copy (o + n, o + n + M, o);
            }
        }

    private:
        /** The taps are symmetrical, so their order does not matter. */
        float convolve (const float* x) const noexcept
        {
            const float* t = taps.data();
            float sum = 0;
            for (int j = 0; j <= M; ++j)
                sum += t[j] * x[j];
            return sum;
        }
        static double bessel (double x)
        {
            double sum = 1, term = 1;
            for (int k = 1; k < 40; ++k)
            {
                term *= x / (2.0 * k);
                sum += term * term;
            }
            return sum;
        }

        int M = 0;
        std::vector<float> taps;
        std::vector<std::vector<float>> low, even, odd, fast;
        std::vector<float*> pointers;
    };

    std::array<Stage, kMaxFactorIndex> stages;
    std::vector<std::vector<float>> aligned;
    int factorIndex = 0, latency = 0, alignLength = 0, alignPosition = 0;
};

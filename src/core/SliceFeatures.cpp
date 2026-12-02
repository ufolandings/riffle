#include "SliceFeatures.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>

namespace
{
void normalise (std::vector<SliceFeatures>& f, float SliceFeatures::*src, float SliceFeatures::*dst)
{
    float lo = 1e30f, hi = -1e30f;
    for (auto& x : f) { lo = juce::jmin (lo, x.*src); hi = juce::jmax (hi, x.*src); }
    for (auto& x : f) x.*dst = (hi - lo) > 1e-9f ? (x.*src - lo) / (hi - lo) : 0.5f;
}

// Rank-based 0..1 so one outlier can't squash everything else into a corner. Ties share a rank.
void normaliseByRank (std::vector<SliceFeatures>& f, float SliceFeatures::*src, float SliceFeatures::*dst)
{
    const size_t n = f.size();
    if (n == 0) return;
    std::vector<size_t> order (n);
    for (size_t i = 0; i < n; ++i) order[i] = i;
    std::sort (order.begin(), order.end(), [&] (size_t a, size_t b) { return f[a].*src < f[b].*src; });
    std::vector<float> rank (n);
    for (size_t i = 0; i < n;)
    {
        size_t j = i;
        while (j + 1 < n && std::abs (f[order[j + 1]].*src - f[order[i]].*src) <= 1e-9f * (1.0f + std::abs (f[order[i]].*src))) ++j;
        const float r = (float) (i + j) / 2.0f;
        for (size_t k = i; k <= j; ++k) rank[order[k]] = r;
        i = j + 1;
    }
    for (size_t i = 0; i < n; ++i) f[i].*dst = n > 1 ? rank[i] / (float) (n - 1) : 0.5f;
    bool allSame = true;
    for (size_t i = 1; i < n; ++i) if (rank[i] != rank[0]) allSame = false;
    if (allSame) for (auto& x : f) x.*dst = 0.5f;
}
}

std::vector<SliceFeatures> analyseSlices (const juce::AudioBuffer<float>& audio, double sr, const std::vector<Slice>& slices)
{
    constexpr int order = 12, n = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> buf ((size_t) n * 2);
    std::vector<SliceFeatures> out;
    const int chans = audio.getNumChannels();

    for (auto s : slices)
    {
        SliceFeatures f;
        const int64_t len = juce::jmax<int64_t> (1, s.length());
        double sumSq = 0;
        for (int c = 0; c < chans; ++c)
            for (int64_t i = s.start; i < s.end; ++i)
            {
                const float v = audio.getSample (c, (int) i);
                sumSq += (double) v * v;
                f.peak = juce::jmax (f.peak, std::abs (v));
            }
        f.rms = (float) std::sqrt (sumSq / (double) (len * chans));
        f.lengthSec = (float) ((double) len / sr);

        std::fill (buf.begin(), buf.end(), 0.0f);
        const int take = (int) juce::jmin<int64_t> (n, len);
        for (int i = 0; i < take; ++i)
        {
            float m = 0;
            for (int c = 0; c < chans; ++c) m += audio.getSample (c, (int) s.start + i);
            buf[(size_t) i] = m / (float) chans;
        }
        juce::dsp::WindowingFunction<float> w ((size_t) take, juce::dsp::WindowingFunction<float>::hann, false);
        w.multiplyWithWindowingTable (buf.data(), (size_t) take);
        fft.performFrequencyOnlyForwardTransform (buf.data());
        double energy = 0, weighted = 0, low = 0;
        for (int k = 1; k <= n / 2; ++k)
        {
            const double hz = k * sr / n;
            const double e = (double) buf[(size_t) k] * buf[(size_t) k];
            energy += e; weighted += e * hz;
            if (hz < 150) low += e;
        }
        f.centroidHz = energy > 1e-12 ? (float) (weighted / energy) : 0.0f;
        f.lowRatio = energy > 1e-12 ? (float) (low / energy) : 0.0f;
        out.push_back (f);
    }
    normaliseByRank (out, &SliceFeatures::centroidHz, &SliceFeatures::mapX);
    normaliseByRank (out, &SliceFeatures::lowRatio, &SliceFeatures::mapY);
    normalise (out, &SliceFeatures::rms, &SliceFeatures::mapSize);
    return out;
}

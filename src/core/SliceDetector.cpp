#include "SliceDetector.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>

namespace
{
std::vector<Slice> fromStarts (std::vector<int64_t> starts, int64_t len)
{
    std::sort (starts.begin(), starts.end());
    starts.erase (std::unique (starts.begin(), starts.end()), starts.end());
    std::vector<Slice> out;
    for (size_t i = 0; i < starts.size(); ++i)
        out.push_back ({ starts[i], i + 1 < starts.size() ? starts[i + 1] : len });
    return out;
}

std::vector<Slice> equalSlices (int64_t len, double sr, int count)
{
    const int maxByLength = (int) juce::jmax<int64_t> (1, len / (int64_t) (0.01 * sr));
    count = juce::jlimit (1, juce::jmin (kMaxSlices, maxByLength), count);
    std::vector<int64_t> starts;
    for (int i = 0; i < count; ++i) starts.push_back ((int64_t) std::llround ((double) i * len / count));
    return fromStarts (starts, len);
}

std::vector<float> monoMix (const juce::AudioBuffer<float>& b)
{
    std::vector<float> m ((size_t) b.getNumSamples(), 0.0f);
    const float g = 1.0f / (float) juce::jmax (1, b.getNumChannels());
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i) m[(size_t) i] += g * b.getSample (c, i);
    return m;
}

// Walk back from the loudest point near `around` to where the attack begins.
int64_t refineOnset (const std::vector<float>& x, int64_t from, int64_t to)
{
    from = juce::jmax<int64_t> (0, from);
    to = juce::jmin<int64_t> ((int64_t) x.size(), to);
    if (to <= from) return from;
    int64_t peakPos = from;
    float peak = 0;
    for (int64_t i = from; i < to; ++i)
        if (std::abs (x[(size_t) i]) > peak) { peak = std::abs (x[(size_t) i]); peakPos = i; }
    if (peak <= 0) return from;
    // Envelope in 32-sample blocks; earliest block before the peak that stays above 10 %.
    const float thr = 0.1f * peak;
    int64_t pos = peakPos;
    while (pos - 32 >= from)
    {
        float blockMax = 0;
        for (int64_t i = pos - 32; i < pos; ++i) blockMax = juce::jmax (blockMax, std::abs (x[(size_t) i]));
        if (blockMax < thr) break;
        pos -= 32;
    }
    for (int64_t i = juce::jmax (from, pos - 32); i <= peakPos; ++i)
        if (std::abs (x[(size_t) i]) >= thr) return i;
    return pos;
}

std::vector<Slice> transientSlices (const juce::AudioBuffer<float>& audio, double sr, float sensitivity)
{
    const int64_t len = audio.getNumSamples();
    constexpr int order = 10, fftSize = 1 << order, hop = 256;
    auto x = monoMix (audio);
    if (len < fftSize) return { { 0, len } };

    juce::dsp::FFT fft (order);
    juce::dsp::WindowingFunction<float> window ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false);
    std::vector<float> frame ((size_t) fftSize * 2), prev ((size_t) fftSize / 2 + 1, 0.0f);
    std::vector<float> flux;
    // Frames start before 0 so an attack at the very start registers.
    for (int64_t start = -fftSize + hop; start + hop <= len; start += hop)
    {
        std::fill (frame.begin(), frame.end(), 0.0f);
        for (int i = 0; i < fftSize; ++i)
        {
            const int64_t s = start + i;
            if (s >= 0 && s < len) frame[(size_t) i] = x[(size_t) s];
        }
        window.multiplyWithWindowingTable (frame.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (frame.data());
        float f = 0;
        for (size_t k = 0; k < prev.size(); ++k)
        {
            const float mag = std::log1p (10.0f * frame[k]);
            f += juce::jmax (0.0f, mag - prev[k]);
            prev[k] = mag;
        }
        flux.push_back (f);
    }
    const float maxFlux = *std::max_element (flux.begin(), flux.end());
    if (maxFlux <= 1e-6f) return { { 0, len } };
    for (auto& f : flux) f /= maxFlux;

    const float sens = juce::jlimit (0.0f, 1.0f, sensitivity);
    const float floorLevel = 0.03f + 0.45f * (1.0f - sens);
    const float medianScale = 1.0f + 2.0f * (1.0f - sens);
    struct Cand { int64_t frameStart; float strength; };
    std::vector<Cand> cands;
    const int n = (int) flux.size();
    for (int i = 0; i < n; ++i)
    {
        std::vector<float> win;
        for (int j = juce::jmax (0, i - 8); j <= juce::jmin (n - 1, i + 8); ++j) win.push_back (flux[(size_t) j]);
        std::nth_element (win.begin(), win.begin() + (long) win.size() / 2, win.end());
        const float thr = juce::jmax (floorLevel, win[win.size() / 2] * medianScale);
        bool isPeak = flux[(size_t) i] > thr;
        for (int j = juce::jmax (0, i - 3); isPeak && j <= juce::jmin (n - 1, i + 3); ++j)
            if (flux[(size_t) j] > flux[(size_t) i] || (flux[(size_t) j] == flux[(size_t) i] && j < i)) isPeak = false;
        if (isPeak) cands.push_back ({ (int64_t) (-fftSize + hop) + (int64_t) i * hop, flux[(size_t) i] });
    }

    // Strongest first so the 64-cap and the minimum gap keep the important onsets.
    std::sort (cands.begin(), cands.end(), [] (auto& a, auto& b) { return a.strength > b.strength; });
    const int64_t minGap = (int64_t) (0.03 * sr), minLen = (int64_t) (0.01 * sr);
    std::vector<int64_t> starts { 0 };
    for (auto& c : cands)
    {
        if ((int) starts.size() >= kMaxSlices) break;
        int64_t on = refineOnset (x, c.frameStart, c.frameStart + fftSize + hop);
        if (on < minGap) on = 0;
        if (len - on < minLen) continue;
        bool tooClose = false;
        for (auto s : starts) if (std::abs (s - on) < minGap && ! (on == 0 && s == 0)) tooClose = true;
        if (on == 0 || tooClose) continue;
        starts.push_back (on);
    }
    return fromStarts (starts, len);
}
} // namespace

std::vector<Slice> detectSlices (const juce::AudioBuffer<float>& audio, double sr, const SliceSettings& s)
{
    const int64_t len = audio.getNumSamples();
    if (len <= 0) return {};
    switch (s.mode)
    {
        case SliceMode::Fixed: return equalSlices (len, sr, s.fixedCount);
        case SliceMode::Grid:
        {
            int div = (int) s.grid;
            const int bars = juce::jmax (1, s.bars);
            while (bars * div > kMaxSlices && div > 4) div /= 2;
            return equalSlices (len, sr, bars * div);
        }
        case SliceMode::Transient:
        default: return transientSlices (audio, sr, s.sensitivity);
    }
}

std::vector<Slice> splitSlice (const std::vector<Slice>& in, int index, int64_t at)
{
    if (index < 0 || index >= (int) in.size() || (int) in.size() >= kMaxSlices) return in;
    const auto s = in[(size_t) index];
    if (at < 0) at = s.start + s.length() / 2;
    if (at <= s.start || at >= s.end) return in;
    auto out = in;
    out[(size_t) index].end = at;
    out.insert (out.begin() + index + 1, Slice { at, s.end });
    return out;
}

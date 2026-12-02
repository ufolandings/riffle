#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <vector>

namespace test
{
inline juce::AudioBuffer<float> silence (int channels, int64_t n)
{
    juce::AudioBuffer<float> b (channels, (int) n);
    b.clear();
    return b;
}

inline juce::AudioBuffer<float> sine (int channels, int64_t n, double sr, double hz, float amp = 0.5f)
{
    juce::AudioBuffer<float> b (channels, (int) n);
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < n; ++i)
            b.setSample (c, i, amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / sr));
    return b;
}

// Decaying noise bursts at the given sample positions.
inline juce::AudioBuffer<float> clickTrain (int64_t n, double sr, const std::vector<int64_t>& at, float amp = 0.9f)
{
    juce::AudioBuffer<float> b (2, (int) n);
    b.clear();
    juce::Random r (42);
    const int len = (int) (0.06 * sr);
    for (auto p : at)
        for (int i = 0; i < len && p + i < n; ++i)
        {
            float v = amp * std::exp (-6.0f * (float) i / (float) len) * (r.nextFloat() * 2 - 1);
            for (int c = 0; c < 2; ++c) b.setSample (c, (int) (p + i), v);
        }
    return b;
}

inline juce::MemoryBlock toWav (const juce::AudioBuffer<float>& b, double sr, int bits = 24)
{
    juce::MemoryBlock mb;
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::MemoryOutputStream (mb, false),
                                                                          sr, (unsigned) b.getNumChannels(), bits, {}, 0));
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    return mb;
}

inline juce::MemoryBlock toFlac (const juce::AudioBuffer<float>& b, double sr)
{
    juce::MemoryBlock mb;
    {
        juce::FlacAudioFormat f;
        std::unique_ptr<juce::AudioFormatWriter> w (f.createWriterFor (new juce::MemoryOutputStream (mb, false),
                                                                       sr, (unsigned) b.getNumChannels(), 24, {}, 0));
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    return mb;
}
} // namespace test

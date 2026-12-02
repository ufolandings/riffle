#include "LoopAnalysis.h"
#include <cmath>

namespace
{
juce::AudioFormatManager& formats()
{
    static juce::AudioFormatManager m;
    static bool init = (m.registerBasicFormats(), true);
    juce::ignoreUnused (init);
    return m;
}

std::optional<LoadedLoop> readFrom (std::unique_ptr<juce::AudioFormatReader> reader, double targetRate, juce::String& error)
{
    if (reader == nullptr) { error = "Couldn't read that file. Try a WAV, AIFF, FLAC or MP3."; return std::nullopt; }
    const double seconds = (double) reader->lengthInSamples / reader->sampleRate;
    if (seconds > kMaxLoopSeconds) { error = "That file is longer than 60 seconds. Trim it and try again."; return std::nullopt; }
    if (reader->lengthInSamples < 16) { error = "That file is too short."; return std::nullopt; }
    juce::AudioBuffer<float> raw ((int) juce::jmax (1u, reader->numChannels), (int) reader->lengthInSamples);
    reader->read (&raw, 0, raw.getNumSamples(), 0, true, true);
    return conformAudio (raw, reader->sampleRate, targetRate);
}
} // namespace

LoadedLoop conformAudio (const juce::AudioBuffer<float>& src, double srcRate, double targetRate)
{
    LoadedLoop out;
    out.sampleRate = targetRate;
    const int n = src.getNumSamples();
    juce::AudioBuffer<float> stereo (2, n);
    for (int c = 0; c < 2; ++c)
        stereo.copyFrom (c, 0, src, juce::jmin (c, src.getNumChannels() - 1), 0, n);

    if (std::abs (srcRate - targetRate) < 0.5)
    {
        out.audio = std::move (stereo);
        return out;
    }
    const double ratio = srcRate / targetRate;
    const int outLen = (int) std::llround (n / ratio);
    out.audio.setSize (2, outLen);
    for (int c = 0; c < 2; ++c)
    {
        // Pad the input so the interpolator never reads past the end.
        std::vector<float> padded ((size_t) n + 64, 0.0f);
        std::copy (stereo.getReadPointer (c), stereo.getReadPointer (c) + n, padded.begin());
        juce::WindowedSincInterpolator interp;
        interp.process (ratio, padded.data(), out.audio.getWritePointer (c), outLen);
    }
    return out;
}

std::optional<LoadedLoop> loadAudio (const juce::File& f, double targetRate, juce::String& error)
{
    return readFrom (std::unique_ptr<juce::AudioFormatReader> (formats().createReaderFor (f)), targetRate, error);
}

std::optional<LoadedLoop> loadAudio (juce::InputStream& in, double targetRate, juce::String& error)
{
    juce::MemoryBlock mb;
    in.readIntoMemoryBlock (mb);
    auto stream = std::make_unique<juce::MemoryInputStream> (std::move (mb));
    return readFrom (std::unique_ptr<juce::AudioFormatReader> (formats().createReaderFor (std::move (stream))), targetRate, error);
}

int detectBars (int64_t numSamples, double sampleRate, double hostBpm)
{
    const double seconds = (double) numSamples / sampleRate;
    int best = 1;
    double bestScore = 1e9;
    bool bestInRange = false;
    for (int bars : { 1, 2, 4, 8 })
    {
        const double bpm = bars * 4 * 60.0 / seconds;
        const bool inRange = bpm >= 70 && bpm <= 180;
        const double score = std::abs (std::log2 (bpm / hostBpm));
        if ((inRange && ! bestInRange) || (inRange == bestInRange && score < bestScore))
        {
            best = bars; bestScore = score; bestInRange = inRange;
        }
    }
    return best;
}

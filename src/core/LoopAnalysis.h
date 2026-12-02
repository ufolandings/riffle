#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <optional>

constexpr double kMaxLoopSeconds = 60.0;

struct LoadedLoop
{
    juce::AudioBuffer<float> audio; // always 2 channels
    double sampleRate = 44100;
};

std::optional<LoadedLoop> loadAudio (const juce::File&, double targetRate, juce::String& error);
std::optional<LoadedLoop> loadAudio (juce::InputStream&, double targetRate, juce::String& error);

// Converts any channel count to stereo and resamples; used by loadAudio and on sample-rate change.
LoadedLoop conformAudio (const juce::AudioBuffer<float>& src, double srcRate, double targetRate);

// Guess how many 4/4 bars a loop of this length is. Returns 1, 2, 4 or 8.
int detectBars (int64_t numSamples, double sampleRate, double hostBpm);

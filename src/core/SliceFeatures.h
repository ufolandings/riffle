#pragma once
#include "Types.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

struct SliceFeatures
{
    float rms = 0, peak = 0, centroidHz = 0, lowRatio = 0, lengthSec = 0;
    float mapX = 0.5f, mapY = 0.5f, mapSize = 0.5f; // normalised 0..1 across the slice set
};

std::vector<SliceFeatures> analyseSlices (const juce::AudioBuffer<float>&, double sampleRate, const std::vector<Slice>&);

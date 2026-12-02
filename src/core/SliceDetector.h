#pragma once
#include "Types.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

constexpr int kMaxSlices = 64;

struct SliceSettings
{
    SliceMode mode = SliceMode::Transient;
    float sensitivity = 0.5f; // 0..1, transient mode only
    GridDiv grid = GridDiv::Sixteenth;
    int fixedCount = 16;      // 4, 8, 16, 32
    int bars = 1;             // used by grid mode
    bool operator== (const SliceSettings&) const = default;
};

// Contiguous slices covering the whole buffer; first starts at 0, last ends at numSamples.
std::vector<Slice> detectSlices (const juce::AudioBuffer<float>&, double sampleRate, const SliceSettings&);

// Split slice `index` at `at` (sample position; -1 = midpoint). Returns the input unchanged if
// the split is impossible (bad index, point outside the slice, or already at kMaxSlices).
std::vector<Slice> splitSlice (const std::vector<Slice>&, int index, int64_t at);

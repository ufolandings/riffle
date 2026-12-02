#pragma once
#include "Pattern.h"
#include "SliceDetector.h"
#include <juce_data_structures/juce_data_structures.h>
#include <memory>
#include <optional>

constexpr int kStateVersion = 1;

// Everything needed to restore a Riffle session. Positions are in samples at `loopRate`.
struct RiffleState
{
    std::shared_ptr<const juce::AudioBuffer<float>> loop; // original audio, stereo
    double loopRate = 44100;
    juce::String loopName;
    SliceSettings slice;
    bool barsAuto = true;
    std::vector<Slice> slices;
    Pattern pattern;
    StepDiv div = StepDiv::Sixteenth;
    PitchMode pitchMode = PitchMode::KeepLength;
    bool seqOn = true;
    juce::ValueTree params; // APVTS state
};

juce::MemoryBlock writeState (const RiffleState&, int version = kStateVersion);
std::optional<RiffleState> readState (const void* data, size_t size, juce::String& error);
bool saveRiffleFile (const RiffleState&, const juce::File&);
std::optional<RiffleState> loadRiffleFile (const juce::File&, juce::String& error);

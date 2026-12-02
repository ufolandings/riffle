#pragma once
#include "Pattern.h"
#include "PitchCache.h"
#include <memory>
#include <vector>

struct Feel
{
    float chance = 1.0f;   // 0..1 probability each filled step plays
    float nudge = 0.0f;    // 0..1 → random offset up to ±half a step
    int randomPitch = 0;   // 0..12 semitones, ± range
    float tighten = 0.0f;  // 0..1 → gate from full slice down to a quarter step
    bool operator== (const Feel&) const = default;
};

struct HostPosition
{
    bool playing = false;
    double ppq = 0;
    double bpm = 120;
    bool looping = false;      // host loop brace active
    double loopStart = 0, loopEnd = 0;
};

// Immutable view of everything the audio thread needs. Swapped atomically by the Engine.
struct EngineSnapshot
{
    std::shared_ptr<const juce::AudioBuffer<float>> loop;
    double sr = 44100;
    std::vector<Slice> slices;
    Pattern pattern;
    StepDiv div = StepDiv::Sixteenth;
    Feel feel;
    PitchMode pitchMode = PitchMode::KeepLength;
    bool seqOn = true;
    PitchCache* pitch = nullptr;
};

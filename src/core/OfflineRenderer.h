#pragma once
#include "EngineSnapshot.h"
#include "FxBuses.h"

// Renders `passes` loops of the pattern (plus FX tail, at most 4 s) without a host.
juce::AudioBuffer<float> renderPattern (const EngineSnapshot&, const FxParams&, double bpm, int passes,
                                        uint32_t seed, float outGainDb);

// Renders and writes "Riffle <loopName> <bpm>bpm.wav" (24-bit) into dir, adding " 2", " 3"… rather than overwriting. Returns the file, or {} on failure.
juce::File renderToWav (const EngineSnapshot&, const FxParams&, double bpm, int passes, uint32_t seed,
                        float outGainDb, const juce::String& loopName, const juce::File& dir);

#pragma once
#include <juce_dsp/juce_dsp.h>

struct FxParams
{
    int filterType = 0;          // 0 LP, 1 BP, 2 HP
    float cutoffHz = 2000, resonance = 0.2f, drive = 0, returnA = 0.8f;
    float delayDiv = 0.5f;       // beats: 0.25, 0.5, 0.75, 1, 2
    float feedback = 0.35f, delayMix = 0.5f, reverbSize = 0.5f, reverbMix = 0.3f, returnB = 0.8f;
};

// Bus A = filter → drive. Bus B = tempo-synced delay → reverb. Both returns are added to `out`.
class FxBuses
{
public:
    void prepare (double sampleRate, int maxBlock);
    void process (juce::AudioBuffer<float>& sendA, juce::AudioBuffer<float>& sendB, juce::AudioBuffer<float>& out,
                  const FxParams&, double bpm);
    void reset();

private:
    double sr = 44100;
    bool first = true;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff;
    juce::SmoothedValue<float> drive, returnA, returnB, delaySamples, feedback, delayMix;
    juce::AudioBuffer<float> delayLine;
    int writePos = 0;
    juce::Reverb reverb;
};

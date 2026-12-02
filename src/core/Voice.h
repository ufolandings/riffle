#pragma once
#include "Types.h"
#include "PitchCache.h"

struct HitParams
{
    Slice slice;
    StepEdit edit;
    int extraPitch = 0;            // Random Pitch, added to edit.pitch
    PitchMode mode = PitchMode::KeepLength;
    int64_t stepSamples = 0;       // window the ratchets divide; <= 0 = slice length
    int64_t gateSamples = 0;       // max length of each hit; <= 0 = full slice
    float velocity = 1.0f;
};

// Plays one slice hit (with ratchets). Real-time safe: no allocation after construction.
class Voice
{
public:
    void start (const HitParams&, const juce::AudioBuffer<float>& loop, const PitchCache&, double sampleRate);
    void render (juce::AudioBuffer<float>& dry, juce::AudioBuffer<float>& sendA, juce::AudioBuffer<float>& sendB,
                 int startSample, int numSamples);
    void stop();       // 2 ms release
    bool active() const { return isActive; }
    bool isReleasing() const { return releasing; }
    void kill() { isActive = false; }

private:
    const juce::AudioBuffer<float>* src = nullptr;
    HitParams p;
    double rate = 1.0;            // source samples per output sample
    int64_t subLen = 0;           // output samples per ratchet sub-hit window
    int64_t playLen = 0;          // audible output samples per sub-hit
    int64_t t = 0;                // output samples since start
    int64_t totalLen = 0;
    int rampLen = 88;
    float gainL = 1, gainR = 1;
    bool isActive = false, releasing = false;
    int releaseLeft = 0;
};

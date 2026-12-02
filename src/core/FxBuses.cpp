#include "FxBuses.h"
#include <cmath>

void FxBuses::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate;
    filter.prepare ({ sampleRate, (juce::uint32) juce::jmax (1, maxBlock), 2 });
    const double ramp = 0.02;
    cutoff.reset (sampleRate, ramp); drive.reset (sampleRate, ramp); returnA.reset (sampleRate, ramp);
    returnB.reset (sampleRate, ramp); delaySamples.reset (sampleRate, 0.1); feedback.reset (sampleRate, ramp);
    delayMix.reset (sampleRate, ramp);
    delayLine.setSize (2, (int) std::ceil (2.0 * 60.0 / 40.0 * sampleRate) + 4);
    reverb.setSampleRate (sampleRate);
    reset();
}

void FxBuses::reset()
{
    filter.reset();
    delayLine.clear();
    writePos = 0;
    reverb.reset();
    first = true;
}

void FxBuses::process (juce::AudioBuffer<float>& a, juce::AudioBuffer<float>& b, juce::AudioBuffer<float>& out,
                       const FxParams& p, double bpm)
{
    const int n = out.getNumSamples();
    const int chans = juce::jmin (2, out.getNumChannels());
    const float maxDelay = (float) (delayLine.getNumSamples() - 2);
    const float targetDelay = juce::jlimit (1.0f, maxDelay, (float) (p.delayDiv * 60.0 / juce::jmax (1.0, bpm) * sr));
    const float targetCutoff = juce::jlimit (20.0f, (float) (sr * 0.45), p.cutoffHz);
    if (first)
    {
        cutoff.setCurrentAndTargetValue (targetCutoff); drive.setCurrentAndTargetValue (p.drive);
        returnA.setCurrentAndTargetValue (p.returnA); returnB.setCurrentAndTargetValue (p.returnB);
        delaySamples.setCurrentAndTargetValue (targetDelay); feedback.setCurrentAndTargetValue (p.feedback);
        delayMix.setCurrentAndTargetValue (p.delayMix);
        first = false;
    }
    cutoff.setTargetValue (targetCutoff); drive.setTargetValue (p.drive); returnA.setTargetValue (p.returnA);
    returnB.setTargetValue (p.returnB); delaySamples.setTargetValue (targetDelay);
    feedback.setTargetValue (juce::jlimit (0.0f, 0.95f, p.feedback)); delayMix.setTargetValue (p.delayMix);

    // ---- Bus A: filter → drive
    using FT = juce::dsp::StateVariableTPTFilterType;
    filter.setType (p.filterType == 1 ? FT::bandpass : p.filterType == 2 ? FT::highpass : FT::lowpass);
    filter.setResonance (0.5f + 9.5f * juce::jlimit (0.0f, 1.0f, p.resonance) * juce::jlimit (0.0f, 1.0f, p.resonance));
    for (int i = 0; i < n; ++i)
    {
        if ((i & 31) == 0) filter.setCutoffFrequency (cutoff.getNextValue()); else cutoff.getNextValue();
        const float g = 1.0f + 9.0f * drive.getNextValue();
        const float norm = 1.0f / std::tanh (g);
        const float ret = returnA.getNextValue();
        for (int c = 0; c < chans; ++c)
        {
            float x = filter.processSample (c, a.getSample (c, i));
            if (g > 1.0001f) x = std::tanh (x * g) * norm;
            if (ret > 0) out.addSample (c, i, x * ret);
        }
    }

    // ---- Bus B: delay → reverb (in place in `b`)
    const int len = delayLine.getNumSamples();
    for (int i = 0; i < n; ++i)
    {
        const float d = delaySamples.getNextValue(), fb = feedback.getNextValue(), mix = delayMix.getNextValue();
        float readPos = (float) writePos - d;
        if (readPos < 0) readPos += (float) len;
        const int r0 = (int) readPos;
        const int r1 = (r0 + 1) % len;
        const float frac = readPos - (float) r0;
        for (int c = 0; c < chans; ++c)
        {
            const float* line = delayLine.getReadPointer (c);
            const float delayed = line[r0] + frac * (line[r1] - line[r0]);
            const float x = b.getSample (c, i);
            delayLine.setSample (c, writePos, x + std::tanh (fb * delayed));
            b.setSample (c, i, x * (1.0f - mix) + delayed * mix);
        }
        writePos = (writePos + 1) % len;
    }
    juce::Reverb::Parameters rp;
    rp.roomSize = juce::jlimit (0.0f, 1.0f, p.reverbSize);
    rp.wetLevel = juce::jlimit (0.0f, 1.0f, p.reverbMix);
    rp.dryLevel = 1.0f - rp.wetLevel;
    rp.width = 1.0f;
    reverb.setParameters (rp);
    if (rp.wetLevel > 0.0f)
    {
        if (chans == 2) reverb.processStereo (b.getWritePointer (0), b.getWritePointer (1), n);
        else reverb.processMono (b.getWritePointer (0), n);
    }
    for (int i = 0; i < n; ++i)
    {
        const float ret = returnB.getNextValue();
        if (ret > 0) for (int c = 0; c < chans; ++c) out.addSample (c, i, b.getSample (c, i) * ret);
    }
}

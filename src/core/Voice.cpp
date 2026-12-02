#include "Voice.h"
#include <cmath>

void Voice::start (const HitParams& hp, const juce::AudioBuffer<float>& loop, const PitchCache& cache, double sr)
{
    p = hp;
    p.edit.ratchet = juce::jlimit (1, 4, p.edit.ratchet);
    const int semi = juce::jlimit (PitchCache::kMinSemi, PitchCache::kMaxSemi, p.edit.pitch + p.extraPitch);
    src = &loop;
    rate = 1.0;
    if (semi != 0)
    {
        const auto* shifted = p.mode == PitchMode::KeepLength ? cache.get (semi) : nullptr;
        if (shifted != nullptr && shifted->getNumSamples() == loop.getNumSamples()) src = shifted;
        else rate = std::pow (2.0, semi / 12.0);
    }
    rampLen = juce::jmax (1, (int) std::lround (0.002 * sr));
    const int64_t sliceOut = (int64_t) std::floor ((double) p.slice.length() / rate);
    const int64_t window = p.stepSamples > 0 ? p.stepSamples : sliceOut;
    const int r = p.edit.ratchet;
    subLen = r > 1 ? juce::jmax<int64_t> (1, window / r) : juce::jmax<int64_t> (sliceOut, 1);
    playLen = juce::jmin (sliceOut, subLen);
    if (p.gateSamples > 0) playLen = juce::jmin (playLen, r > 1 ? juce::jmax<int64_t> (1, p.gateSamples / r) : p.gateSamples);
    totalLen = (int64_t) (r - 1) * subLen + playLen;
    gainL = gainR = p.edit.gain * p.velocity;
    t = 0;
    releasing = false;
    isActive = playLen > 0 && p.slice.length() > 0;
}

void Voice::stop()
{
    if (! isActive || releasing) return;
    releasing = true;
    releaseLeft = rampLen;
}

void Voice::render (juce::AudioBuffer<float>& dry, juce::AudioBuffer<float>& sendA, juce::AudioBuffer<float>& sendB,
                    int startSample, int numSamples)
{
    if (! isActive) return;
    const int chans = juce::jmin (2, dry.getNumChannels());
    const int srcChans = src->getNumChannels();
    const int64_t srcLen = src->getNumSamples();
    const float fadeInLen = p.edit.fadeIn * (float) playLen, fadeOutLen = p.edit.fadeOut * (float) playLen;

    for (int i = 0; i < numSamples; ++i, ++t)
    {
        if (t >= totalLen || (releasing && releaseLeft <= 0)) { isActive = false; return; }
        const int64_t local = t % subLen;
        if (local >= playLen) continue;

        // Envelope: de-click ramps, user fades, release.
        float env = 1.0f;
        env = juce::jmin (env, (float) (local + 1) / (float) rampLen);
        env = juce::jmin (env, (float) (playLen - local) / (float) rampLen);
        if (fadeInLen > 1.0f) env *= juce::jmin (1.0f, (float) local / fadeInLen);
        if (fadeOutLen > 1.0f) env *= juce::jmin (1.0f, (float) (playLen - local) / fadeOutLen);
        if (releasing) env *= (float) releaseLeft-- / (float) rampLen;

        double pos = (double) local * rate;
        pos = p.edit.reverse ? (double) p.slice.end - 1.0 - pos : (double) p.slice.start + pos;
        const int64_t i0 = (int64_t) std::floor (pos);
        const float frac = (float) (pos - (double) i0);
        if (i0 < 0 || i0 >= srcLen) continue;
        const int64_t i1 = juce::jmin (i0 + 1, srcLen - 1);

        for (int c = 0; c < chans; ++c)
        {
            const auto* s = src->getReadPointer (juce::jmin (c, srcChans - 1));
            const float v = (s[i0] + frac * (s[i1] - s[i0])) * env * (c == 0 ? gainL : gainR);
            dry.addSample (c, startSample + i, v);
            if (p.edit.sendA > 0) sendA.addSample (c, startSample + i, v * p.edit.sendA);
            if (p.edit.sendB > 0) sendB.addSample (c, startSample + i, v * p.edit.sendB);
        }
    }
}

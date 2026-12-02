#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "core/FxBuses.h"
#include "TestSignals.h"
#include <juce_dsp/juce_dsp.h>

namespace
{
constexpr double sr = 48000;
FxParams quiet()
{
    FxParams p;
    p.returnA = 0; p.returnB = 0; p.drive = 0; p.cutoffHz = 20000; p.resonance = 0.1f;
    p.delayMix = 0; p.reverbMix = 0; p.feedback = 0;
    return p;
}
void runFx (FxBuses& fx, juce::AudioBuffer<float>& a, juce::AudioBuffer<float>& b, juce::AudioBuffer<float>& out, const FxParams& p, double bpm = 120)
{
    const int n = out.getNumSamples();
    for (int s = 0; s < n; s += 512)
    {
        const int m = juce::jmin (512, n - s);
        juce::AudioBuffer<float> ra (a.getArrayOfWritePointers(), 2, s, m), rb (b.getArrayOfWritePointers(), 2, s, m),
            ro (out.getArrayOfWritePointers(), 2, s, m);
        fx.process (ra, rb, ro, p, bpm);
    }
}
float harmonicLevel (const juce::AudioBuffer<float>& b, double hz)
{
    constexpr int order = 14, n = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> d ((size_t) n * 2, 0.0f);
    for (int i = 0; i < n; ++i) d[(size_t) i] = b.getSample (0, 8000 + i);
    juce::dsp::WindowingFunction<float> w ((size_t) n, juce::dsp::WindowingFunction<float>::hann);
    w.multiplyWithWindowingTable (d.data(), (size_t) n);
    fft.performFrequencyOnlyForwardTransform (d.data());
    const int bin = (int) std::lround (hz * n / sr);
    float m = 0;
    for (int k = bin - 2; k <= bin + 2; ++k) m = juce::jmax (m, d[(size_t) k]);
    return m;
}
}

TEST_CASE("returns at zero leave the dry signal untouched")
{
    FxBuses fx; fx.prepare (sr, 512);
    auto dry = test::sine (2, 9600, sr, 440);
    auto out = dry;
    auto a = dry, b = dry;
    runFx (fx, a, b, out, quiet());
    for (int i = 0; i < 9600; i += 97) REQUIRE (out.getSample (0, i) == dry.getSample (0, i));
}

TEST_CASE("low-pass on bus A removes highs")
{
    FxBuses fx; fx.prepare (sr, 512);
    auto p = quiet(); p.returnA = 1; p.filterType = 0; p.cutoffHz = 500;
    auto a = test::sine (2, 48000, sr, 5000);
    juce::AudioBuffer<float> b (2, 48000), out (2, 48000); b.clear(); out.clear();
    runFx (fx, a, b, out, p);
    const float inDb = juce::Decibels::gainToDecibels (0.5f);
    const float outDb = juce::Decibels::gainToDecibels (out.getMagnitude (0, 24000, 24000));
    REQUIRE (inDb - outDb > 20.0f);
}

TEST_CASE("high-pass on bus A removes lows")
{
    FxBuses fx; fx.prepare (sr, 512);
    auto p = quiet(); p.returnA = 1; p.filterType = 2; p.cutoffHz = 3000;
    auto a = test::sine (2, 48000, sr, 100);
    juce::AudioBuffer<float> b (2, 48000), out (2, 48000); b.clear(); out.clear();
    runFx (fx, a, b, out, p);
    REQUIRE (out.getMagnitude (0, 24000, 24000) < 0.05f);
}

TEST_CASE("drive adds harmonics")
{
    FxBuses fx; fx.prepare (sr, 512);
    auto p = quiet(); p.returnA = 1; p.drive = 1;
    auto a = test::sine (2, 48000, sr, 375); // bin-friendly
    juce::AudioBuffer<float> b (2, 48000), out (2, 48000); b.clear(); out.clear();
    runFx (fx, a, b, out, p);
    const float fund = harmonicLevel (out, 375), third = harmonicLevel (out, 1125);
    REQUIRE (juce::Decibels::gainToDecibels (third / fund) > -40.0f);
}

TEST_CASE("delay on bus B echoes one beat later")
{
    FxBuses fx; fx.prepare (sr, 512);
    auto p = quiet(); p.returnB = 1; p.delayDiv = 1.0f; p.delayMix = 1.0f; p.feedback = 0; p.reverbMix = 0;
    juce::AudioBuffer<float> a (2, 48000), b (2, 48000), out (2, 48000); a.clear(); b.clear(); out.clear();
    b.setSample (0, 0, 1.0f); b.setSample (1, 0, 1.0f);
    runFx (fx, a, b, out, p, 120);
    int peak = 0;
    for (int i = 1; i < 48000; ++i) if (std::abs (out.getSample (0, i)) > std::abs (out.getSample (0, peak))) peak = i;
    REQUIRE (std::abs (peak - 24000) <= 2);
}

TEST_CASE("max feedback with noise stays finite")
{
    FxBuses fx; fx.prepare (sr, 512);
    FxParams p; p.returnA = 1; p.returnB = 1; p.drive = 1; p.resonance = 1; p.feedback = 0.95f; p.delayMix = 1; p.reverbMix = 1; p.reverbSize = 1;
    juce::Random r (3);
    juce::AudioBuffer<float> a (2, 480000), b (2, 480000), out (2, 480000);
    for (int c = 0; c < 2; ++c) for (int i = 0; i < 480000; ++i) { a.setSample (c, i, r.nextFloat() * 2 - 1); b.setSample (c, i, r.nextFloat() * 2 - 1); }
    out.clear();
    runFx (fx, a, b, out, p, 40);
    for (int i = 0; i < 480000; i += 101) REQUIRE (std::isfinite (out.getSample (0, i)));
    REQUIRE (out.getMagnitude (0, 470000, 10000) < 100.0f);
}

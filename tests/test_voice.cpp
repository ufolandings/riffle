#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "core/Voice.h"
#include "TestSignals.h"

namespace
{
constexpr double sr = 44100;

struct Out
{
    juce::AudioBuffer<float> dry, a, b;
    explicit Out (int n) : dry (2, n), a (2, n), b (2, n) { dry.clear(); a.clear(); b.clear(); }
};

Out play (Voice& v, int n, int block = 256)
{
    Out o (n);
    for (int s = 0; s < n; s += block) v.render (o.dry, o.a, o.b, s, juce::jmin (block, n - s));
    return o;
}

int lastAudible (const juce::AudioBuffer<float>& b, float thr = 1e-4f)
{
    for (int i = b.getNumSamples() - 1; i >= 0; --i) if (std::abs (b.getSample (0, i)) > thr) return i;
    return -1;
}

double frequency (const juce::AudioBuffer<float>& b, int from, int to)
{
    int crossings = 0;
    for (int i = from + 1; i < to; ++i)
        if (b.getSample (0, i - 1) < 0 && b.getSample (0, i) >= 0) ++crossings;
    return crossings * sr / (to - from);
}

HitParams hit (Slice s, PitchMode mode, int pitch = 0)
{
    HitParams h;
    h.slice = s; h.mode = mode; h.edit.pitch = pitch;
    h.stepSamples = s.length(); h.gateSamples = 0; h.velocity = 1.0f;
    return h;
}
}

TEST_CASE("keep-length pitch keeps the slice length and raises the pitch")
{
    auto src = std::make_shared<juce::AudioBuffer<float>> (test::sine (2, 44100, sr, 440));
    PitchCache cache;
    cache.setSource (src, sr);
    cache.request (12);
    cache.waitIdle();
    REQUIRE (cache.get (12) != nullptr);
    Voice v;
    v.start (hit ({ 11025, 22050 }, PitchMode::KeepLength, 12), *src, cache, sr);
    auto o = play (v, 20000);
    REQUIRE (std::abs (lastAudible (o.dry) - 11025) <= (int) (0.002 * sr));
    REQUIRE (frequency (o.dry, 2000, 9000) == Catch::Approx (880).epsilon (0.02));
}

TEST_CASE("classic pitch shortens the slice")
{
    auto src = std::make_shared<juce::AudioBuffer<float>> (test::sine (2, 44100, sr, 440));
    PitchCache cache;
    Voice v;
    v.start (hit ({ 11025, 22050 }, PitchMode::Classic, 12), *src, cache, sr);
    auto o = play (v, 20000);
    REQUIRE (std::abs (lastAudible (o.dry) - 5512) <= (int) (0.002 * sr));
    REQUIRE (frequency (o.dry, 500, 5000) == Catch::Approx (880).epsilon (0.02));
}

TEST_CASE("keep-length falls back to classic while the cache isn't ready")
{
    auto src = std::make_shared<juce::AudioBuffer<float>> (test::sine (2, 44100, sr, 440));
    PitchCache cache;
    cache.setSource (src, sr);
    Voice v;
    v.start (hit ({ 11025, 22050 }, PitchMode::KeepLength, 12), *src, cache, sr);
    auto o = play (v, 20000);
    REQUIRE (std::abs (lastAudible (o.dry) - 5512) <= (int) (0.002 * sr));
}

TEST_CASE("reverse plays the slice backwards")
{
    juce::AudioBuffer<float> ramp (2, 1000);
    for (int i = 0; i < 1000; ++i) { ramp.setSample (0, i, i / 1000.0f); ramp.setSample (1, i, i / 1000.0f); }
    PitchCache cache;
    Voice v;
    auto h = hit ({ 0, 1000 }, PitchMode::Classic);
    h.edit.reverse = true;
    v.start (h, ramp, cache, sr);
    auto o = play (v, 1000);
    REQUIRE (o.dry.getSample (0, 500) == Catch::Approx (0.499f).margin (0.01));
    REQUIRE (o.dry.getSample (0, 200) > o.dry.getSample (0, 600));
}

TEST_CASE("ratchet repeats the hit evenly inside the step")
{
    auto clicks = test::clickTrain (6000, sr, { 0 });
    PitchCache cache;
    Voice v;
    auto h = hit ({ 0, 6000 }, PitchMode::Classic);
    h.edit.ratchet = 3;
    h.stepSamples = 3000;
    v.start (h, clicks, cache, sr);
    auto o = play (v, 4000);
    auto energy = [&] (int at) { return o.dry.getMagnitude (0, at, 40); };
    REQUIRE (energy (100) > 0.3f);
    REQUIRE (energy (1100) > 0.3f);
    REQUIRE (energy (2100) > 0.3f);
    REQUIRE (energy (900) < energy (1100));
    REQUIRE (lastAudible (o.dry) < 3000);
}

TEST_CASE("hits start and end with a short de-click ramp")
{
    juce::AudioBuffer<float> dc (2, 4410);
    for (int c = 0; c < 2; ++c) juce::FloatVectorOperations::fill (dc.getWritePointer (c), 1.0f, 4410);
    PitchCache cache;
    Voice v;
    v.start (hit ({ 0, 4410 }, PitchMode::Classic), dc, cache, sr);
    auto o = play (v, 5000);
    REQUIRE (std::abs (o.dry.getSample (0, 0)) < 0.05f);
    REQUIRE (o.dry.getSample (0, 2000) == Catch::Approx (1.0f));
    REQUIRE (std::abs (o.dry.getSample (0, 4409)) < 0.05f);
}

TEST_CASE("sends and gain")
{
    juce::AudioBuffer<float> dc (2, 4410);
    for (int c = 0; c < 2; ++c) juce::FloatVectorOperations::fill (dc.getWritePointer (c), 1.0f, 4410);
    PitchCache cache;
    Voice v;
    auto h = hit ({ 0, 4410 }, PitchMode::Classic);
    h.edit.sendA = 0.5f; h.edit.gain = 0.8f; h.velocity = 0.5f;
    v.start (h, dc, cache, sr);
    auto o = play (v, 4410);
    REQUIRE (o.dry.getSample (0, 2000) == Catch::Approx (0.4f));
    REQUIRE (o.a.getSample (0, 2000) == Catch::Approx (0.2f));
    REQUIRE (o.b.getSample (0, 2000) == Catch::Approx (0.0f));
}

TEST_CASE("gate and stop cut the hit short")
{
    juce::AudioBuffer<float> dc (2, 44100);
    for (int c = 0; c < 2; ++c) juce::FloatVectorOperations::fill (dc.getWritePointer (c), 1.0f, 44100);
    PitchCache cache;
    Voice v;
    auto h = hit ({ 0, 44100 }, PitchMode::Classic);
    h.gateSamples = 1500;
    v.start (h, dc, cache, sr);
    auto o = play (v, 3000);
    REQUIRE (lastAudible (o.dry) < 1500);
    REQUIRE_FALSE (v.active());

    Voice w;
    w.start (hit ({ 0, 44100 }, PitchMode::Classic), dc, cache, sr);
    Out o2 (2000);
    w.render (o2.dry, o2.a, o2.b, 0, 1000);
    w.stop();
    w.render (o2.dry, o2.a, o2.b, 1000, 1000);
    REQUIRE (lastAudible (o2.dry) < 1000 + (int) (0.002 * sr) + 1);
    REQUIRE_FALSE (w.active());
}

TEST_CASE("fade in and fade out shape the hit")
{
    juce::AudioBuffer<float> dc (2, 4410);
    for (int c = 0; c < 2; ++c) juce::FloatVectorOperations::fill (dc.getWritePointer (c), 1.0f, 4410);
    PitchCache cache;
    Voice v;
    auto h = hit ({ 0, 4410 }, PitchMode::Classic);
    h.edit.fadeIn = 0.5f; h.edit.fadeOut = 0.5f;
    v.start (h, dc, cache, sr);
    auto o = play (v, 4410);
    REQUIRE (o.dry.getSample (0, 1102) == Catch::Approx (0.5f).margin (0.03));
    REQUIRE (o.dry.getSample (0, 2205) == Catch::Approx (1.0f).margin (0.03));
    REQUIRE (o.dry.getSample (0, 3307) == Catch::Approx (0.5f).margin (0.03));
}

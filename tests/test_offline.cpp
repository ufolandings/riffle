#include <catch2/catch_test_macros.hpp>
#include "core/OfflineRenderer.h"
#include "TestSignals.h"

namespace
{
std::shared_ptr<EngineSnapshot> makeSnap (PitchCache& cache)
{
    auto s = std::make_shared<EngineSnapshot>();
    std::vector<int64_t> at;
    for (int i = 0; i < 16; ++i) at.push_back (i * 6000);
    s->loop = std::make_shared<juce::AudioBuffer<float>> (test::clickTrain (96000, 48000, at, 0.5f));
    s->sr = 48000;
    for (int i = 0; i < 16; ++i) s->slices.push_back ({ i * 6000, (i + 1) * 6000 });
    s->pattern.setLength (16);
    for (int i = 0; i < 16; ++i) s->pattern.at (i).pos = i * 6000;
    s->pitch = &cache;
    s->pitchMode = PitchMode::KeepLength;
    cache.setSource (s->loop, 48000);
    return s;
}
FxParams dryFx() { FxParams p; p.returnA = 0; p.returnB = 0; return p; }
}

TEST_CASE("render length is the passes plus a bounded tail")
{
    PitchCache cache;
    auto s = makeSnap (cache);
    FxParams fx; fx.returnB = 1; fx.reverbMix = 0.5f; fx.delayMix = 0.5f; fx.feedback = 0.5f;
    for (auto& st : s->pattern.steps) st.edit.sendB = 0.5f;
    auto out = renderPattern (*s, fx, 120, 2, 1, 0.0f);
    const int body = 2 * 16 * 6000;
    REQUIRE (out.getNumSamples() >= body);
    REQUIRE (out.getNumSamples() <= body + 4 * 48000);
    REQUIRE (out.getMagnitude (0, 0, body) > 0.1f);
}

TEST_CASE("a dry render ends soon after the pattern")
{
    PitchCache cache;
    auto s = makeSnap (cache);
    auto out = renderPattern (*s, dryFx(), 120, 1, 1, 0.0f);
    REQUIRE (out.getNumSamples() <= 16 * 6000 + 48000);
}

TEST_CASE("with no randomness every seed renders the same audio")
{
    PitchCache cache;
    auto s = makeSnap (cache);
    auto a = renderPattern (*s, dryFx(), 120, 1, 1, 0.0f);
    auto b = renderPattern (*s, dryFx(), 120, 1, 777, 0.0f);
    REQUIRE (a.getNumSamples() == b.getNumSamples());
    for (int i = 0; i < a.getNumSamples(); i += 13) REQUIRE (a.getSample (0, i) == b.getSample (0, i));
}

TEST_CASE("renderToWav writes a 24-bit WAV named after the loop and tempo")
{
    PitchCache cache;
    auto s = makeSnap (cache);
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("riffle-test");
    dir.deleteRecursively();
    auto f = renderToWav (*s, dryFx(), 120, 1, 1, 0.0f, "amen", dir);
    REQUIRE (f.existsAsFile());
    REQUIRE (f.getFileName() == "Riffle amen 120bpm.wav");
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (f.createInputStream().release(), true));
    REQUIRE (r != nullptr);
    REQUIRE (r->bitsPerSample == 24);
    REQUIRE (r->numChannels == 2);
    REQUIRE (r->sampleRate == 48000);
    dir.deleteRecursively();
}

TEST_CASE("an empty snapshot renders nothing")
{
    EngineSnapshot s;
    auto out = renderPattern (s, dryFx(), 120, 1, 1, 0.0f);
    REQUIRE (out.getNumSamples() == 0);
}

#include "Engine.h"
#include "OfflineRenderer.h"

Engine::Engine()
{
    publish();
    startTimerHz (10);
}

Engine::~Engine() { stopTimer(); }

void Engine::prepare (double newRate, int newMaxBlock)
{
    maxBlock = juce::jmax (16, newMaxBlock);
    if (std::abs (newRate - sr) > 0.5) rescaleTo (newRate);
    sr = newRate;
    seq.prepare (sr, maxBlock);
    fx.prepare (sr, maxBlock);
    sendA.setSize (2, maxBlock);
    sendB.setSize (2, maxBlock);
    audioSnap.reset();
    publish();
}

void Engine::rescaleTo (double newRate)
{
    const double ratio = newRate / sr;
    auto scale = [ratio] (int64_t v) { return v < 0 ? v : (int64_t) std::llround ((double) v * ratio); };
    if (source.getNumSamples() > 0)
    {
        auto conformed = conformAudio (source, sourceRate, newRate);
        loop = std::make_shared<juce::AudioBuffer<float>> (std::move (conformed.audio));
        pitch.setSource (loop, newRate);
    }
    const int64_t len = loop ? loop->getNumSamples() : 0;
    for (auto& s : slices) { s.start = juce::jmin (scale (s.start), len); s.end = juce::jmin (scale (s.end), len); }
    if (! slices.empty()) { slices.front().start = 0; slices.back().end = len; }
    for (auto& st : pattern.steps) st.pos = st.pos < 0 ? st.pos : juce::jmin (scale (st.pos), len - 1);
}

juce::String Engine::loadLoop (const juce::File& f)
{
    juce::String err;
    auto l = ::loadAudio (f, sr, err);
    if (! l) return err;
    // loadAudio already conformed to sr; keep that as the source too.
    return loadLoop (l->audio, l->sampleRate, f.getFileNameWithoutExtension());
}

juce::String Engine::loadLoop (const juce::AudioBuffer<float>& audio, double rate, const juce::String& loopName)
{
    if (audio.getNumSamples() < 16) return "That file is too short.";
    if ((double) audio.getNumSamples() / rate > kMaxLoopSeconds) return "That file is longer than 60 seconds. Trim it and try again.";
    auto conformed = conformAudio (audio, rate, rate);
    source = std::move (conformed.audio);
    sourceRate = rate;
    auto atHost = conformAudio (source, sourceRate, sr);
    loop = std::make_shared<juce::AudioBuffer<float>> (std::move (atHost.audio));
    pitch.setSource (loop, sr);
    name = loopName;
    if (autoBars) settings.bars = detectBars (loop->getNumSamples(), sr, lastBpm.load());
    shuffler.forgetUndo();
    reslice (true);
    return {};
}

void Engine::reslice (bool resetPattern)
{
    if (loop == nullptr) { slices.clear(); feats.clear(); publish(); return; }
    slices = detectSlices (*loop, sr, settings);
    feats = analyseSlices (*loop, sr, slices);
    if (resetPattern)
    {
        pattern.resetAll();
        shuffler.shuffle (pattern, slices, feats, (uint32_t) random.nextInt());
        shuffler.forgetUndo();
    }
    publish();
}

void Engine::setSliceSettings (const SliceSettings& s, bool barsAutoIn)
{
    settings = s;
    autoBars = barsAutoIn;
    if (autoBars && loop) settings.bars = detectBars (loop->getNumSamples(), sr, lastBpm.load());
    reslice (false);
}

void Engine::splitSlice (int index, int64_t at)
{
    if (loop == nullptr) return;
    slices = ::splitSlice (slices, index, at);
    feats = analyseSlices (*loop, sr, slices);
    publish();
}

void Engine::shuffle()
{
    shuffler.shuffle (pattern, slices, feats, (uint32_t) random.nextInt());
    publish();
}

bool Engine::undoShuffle()
{
    const bool ok = shuffler.undo (pattern);
    if (ok) publish();
    return ok;
}

void Engine::editPattern (const std::function<void (Pattern&, const std::vector<Slice>&)>& fn)
{
    fn (pattern, slices);
    publish();
}

void Engine::setPitchMode (PitchMode m) { pitchMode = m; publish(); }
void Engine::setStepDiv (StepDiv d) { div = d; publish(); }
void Engine::setSeqOn (bool on) { seqOn = on; publish(); }

void Engine::audition (int sliceIndex)
{
    int s1, n1, s2, n2;
    auditionFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0) auditionData[(size_t) s1] = sliceIndex;
    else if (n2 > 0) auditionData[(size_t) s2] = sliceIndex;
    auditionFifo.finishedWrite (n1 + n2);
}

void Engine::publish()
{
    auto s = std::make_shared<EngineSnapshot>();
    s->loop = loop;
    s->sr = sr;
    s->slices = slices;
    s->pattern = pattern;
    s->div = div;
    s->pitchMode = pitchMode;
    s->seqOn = seqOn;
    s->pitch = &pitch;
    s->feel.randomPitch = randomPitchSeen.load();
    requestNeededPitches (*s);
    randomPitchRequested = s->feel.randomPitch;
    std::shared_ptr<const EngineSnapshot> old;
    {
        const juce::SpinLock::ScopedLockType l (snapLock);
        old = std::move (current);
        current = std::move (s);
    }
    if (old) retired.push_back (std::move (old));
    collectGarbage();
    changes.sendChangeMessage();
}

std::shared_ptr<const EngineSnapshot> Engine::snapshot() const
{
    const juce::SpinLock::ScopedLockType l (snapLock);
    return current;
}

void Engine::collectGarbage()
{
    retired.erase (std::remove_if (retired.begin(), retired.end(), [] (auto& p) { return p.use_count() <= 1; }), retired.end());
}

void Engine::timerCallback()
{
    collectGarbage();
    if (randomPitchSeen.load() != randomPitchRequested) publish();
}

void Engine::process (const HostPosition& host, const juce::MidiBuffer& midiIn, juce::AudioBuffer<float>& out,
                      const FxParams& fxp, float outGainDb)
{
    lastBpm.store (host.bpm > 0 ? host.bpm : 120.0);
    {
        const juce::SpinLock::ScopedTryLockType l (snapLock);
        if (l.isLocked() && audioSnap != current) audioSnap = current; // never frees: release pool holds a ref
    }

    // Auditions become note-ons at the start of the block (fixed array: no allocation here).
    std::array<int, 32> auditions {};
    int numAuditions = 0;
    {
        int s1, n1, s2, n2;
        auditionFifo.prepareToRead (auditionFifo.getNumReady(), s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) auditions[(size_t) numAuditions++] = auditionData[(size_t) (s1 + i)];
        for (int i = 0; i < n2; ++i) auditions[(size_t) numAuditions++] = auditionData[(size_t) (s2 + i)];
        auditionFifo.finishedRead (n1 + n2);
    }

    const int total = out.getNumSamples();
    const float gain = juce::Decibels::decibelsToGain (outGainDb);
    const double samplesPerPpq = 60.0 / juce::jmax (1.0, host.bpm) * sr;
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - start);
        juce::AudioBuffer<float> o (out.getArrayOfWritePointers(), juce::jmin (2, out.getNumChannels()), start, n);
        juce::AudioBuffer<float> a (sendA.getArrayOfWritePointers(), 2, 0, n), b (sendB.getArrayOfWritePointers(), 2, 0, n);
        o.clear(); a.clear(); b.clear();
        NoteList notes;
        if (start == 0)
            for (int i = 0; i < numAuditions; ++i) notes.add (0, 60 + auditions[(size_t) i], 110.0f / 127.0f);
        for (const auto m : midiIn)
            if (m.samplePosition >= start && m.samplePosition < start + n)
            {
                const auto msg = m.getMessage();
                if (msg.isNoteOn()) notes.add (m.samplePosition - start, msg.getNoteNumber(), msg.getFloatVelocity());
            }
        HostPosition h = host;
        h.ppq = host.ppq + start / samplesPerPpq;
        seq.process (h, notes, audioSnap, o, a, b);
        fx.process (a, b, o, fxp, host.bpm);
        o.applyGain (gain);
    }
}

RiffleState Engine::getState() const
{
    RiffleState s;
    const double toSrc = sourceRate / sr;
    auto scale = [toSrc] (int64_t v) { return v < 0 ? v : (int64_t) std::llround ((double) v * toSrc); };
    if (source.getNumSamples() > 0) s.loop = std::make_shared<juce::AudioBuffer<float>> (source);
    s.loopRate = sourceRate;
    s.loopName = name;
    s.slice = settings;
    s.barsAuto = autoBars;
    s.slices = slices;
    for (auto& x : s.slices) { x.start = scale (x.start); x.end = scale (x.end); }
    if (! s.slices.empty() && s.loop) s.slices.back().end = s.loop->getNumSamples();
    s.pattern = pattern;
    for (auto& st : s.pattern.steps) st.pos = scale (st.pos);
    s.div = div;
    s.pitchMode = pitchMode;
    s.seqOn = seqOn;
    return s;
}

void Engine::setState (const RiffleState& s)
{
    name = s.loopName;
    settings = s.slice;
    autoBars = s.barsAuto;
    div = s.div;
    pitchMode = s.pitchMode;
    seqOn = s.seqOn;
    shuffler.forgetUndo();
    if (s.loop == nullptr || s.loop->getNumSamples() == 0)
    {
        source.setSize (0, 0);
        loop.reset();
        slices.clear(); feats.clear();
        pattern = s.pattern;
        pitch.setSource (nullptr, sr);
        publish();
        return;
    }
    auto conformed = conformAudio (*s.loop, s.loopRate, s.loopRate);
    source = std::move (conformed.audio);
    sourceRate = s.loopRate;
    const double toHost = sr / sourceRate;
    auto scale = [toHost] (int64_t v) { return v < 0 ? v : (int64_t) std::llround ((double) v * toHost); };
    loop = std::make_shared<juce::AudioBuffer<float>> (conformAudio (source, sourceRate, sr).audio);
    pitch.setSource (loop, sr);
    const int64_t len = loop->getNumSamples();
    slices = s.slices;
    for (auto& x : slices) { x.start = juce::jmin (scale (x.start), len); x.end = juce::jmin (scale (x.end), len); }
    slices.erase (std::remove_if (slices.begin(), slices.end(), [] (auto& x) { return x.end <= x.start; }), slices.end());
    if (slices.empty()) slices = detectSlices (*loop, sr, settings);
    slices.front().start = 0;
    slices.back().end = len;
    feats = analyseSlices (*loop, sr, slices);
    pattern = s.pattern;
    for (auto& st : pattern.steps) st.pos = st.pos < 0 ? st.pos : juce::jmin (scale (st.pos), len - 1);
    publish();
}

juce::File Engine::renderForExport (const FxParams& fxp, const Feel& feel, int passes, float outGainDb, const juce::File& dir) const
{
    auto snap = snapshot();
    if (snap == nullptr) return {};
    EngineSnapshot s = *snap;
    s.feel = feel;
    return renderToWav (s, fxp, lastBpm.load(), passes, (uint32_t) juce::Random::getSystemRandom().nextInt(), outGainDb, name, dir);
}

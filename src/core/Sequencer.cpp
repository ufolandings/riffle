#include "Sequencer.h"
#include <cmath>

void Sequencer::prepare (double sr, int)
{
    sampleRate = sr;
    allNotesOff();
    wasPlaying = false;
    numPending = 0;
    sampleCounter = 0;
}

void Sequencer::allNotesOff()
{
    for (auto& v : voices) v.kill();
    voiceIsSeq.fill (false);
    seqVoice = -1;
}

int Sequencer::activeSequencerVoices() const
{
    int n = 0;
    for (int i = 0; i < kNumVoices; ++i)
        if (voiceIsSeq[(size_t) i] && voices[(size_t) i].active() && ! voices[(size_t) i].isReleasing()) ++n;
    return n;
}

std::vector<HitLog> Sequencer::takeLog()
{
    const int n = juce::jmin ((int) log.size(), logCount.exchange (0));
    return { log.begin(), log.begin() + n };
}

int Sequencer::freeVoice()
{
    int oldest = 0;
    for (int i = 0; i < kNumVoices; ++i)
    {
        if (! voices[(size_t) i].active()) return i;
        if (i != seqVoice && (oldest == seqVoice || voiceStarted[(size_t) i] < voiceStarted[(size_t) oldest])) oldest = i;
    }
    return oldest;
}

void Sequencer::trigger (const EngineSnapshot& s, int sliceIndex, const StepEdit& edit, int extraPitch, int64_t stepLen,
                         int64_t gate, float velocity, bool isSeq, int64_t k, int stepIndex, int offset)
{
    if (sliceIndex < 0 || sliceIndex >= (int) s.slices.size() || s.loop == nullptr || s.pitch == nullptr) return;
    if (isSeq && seqVoice >= 0) voices[(size_t) seqVoice].stop(); // choke
    const int v = freeVoice();
    HitParams hp;
    hp.slice = s.slices[(size_t) sliceIndex];
    hp.edit = edit;
    hp.extraPitch = extraPitch;
    hp.mode = s.pitchMode;
    hp.stepSamples = stepLen;
    hp.gateSamples = gate;
    hp.velocity = velocity;
    voices[(size_t) v].start (hp, *s.loop, *s.pitch, sampleRate);
    voiceIsSeq[(size_t) v] = isSeq;
    voiceStarted[(size_t) v] = sampleCounter + offset;
    if (isSeq) seqVoice = v;

    const int i = logCount.load();
    if (i < (int) log.size())
    {
        log[(size_t) i] = { sampleCounter + offset, k, stepIndex, sliceIndex, extraPitch, gate, velocity };
        logCount.store (i + 1);
    }
}

NoteList NoteList::fromMidi (const juce::MidiBuffer& midi, int startSample, int numSamples)
{
    NoteList l;
    for (const auto m : midi)
    {
        if (m.samplePosition < startSample || m.samplePosition >= startSample + numSamples) continue;
        const auto msg = m.getMessage();
        if (msg.isNoteOn()) l.add (m.samplePosition - startSample, msg.getNoteNumber(), msg.getFloatVelocity());
    }
    return l;
}

void Sequencer::process (const HostPosition& host, const NoteList& notes, const std::shared_ptr<const EngineSnapshot>& snapPtr,
                         juce::AudioBuffer<float>& out, juce::AudioBuffer<float>& sendA, juce::AudioBuffer<float>& sendB)
{
    const int n = out.getNumSamples();
    if (snapPtr == nullptr || snapPtr->loop == nullptr || snapPtr->slices.empty())
    {
        allNotesOff();
        held = snapPtr;
        heldLoop = nullptr;
        wasPlaying = false;
        sampleCounter += n;
        return;
    }
    if (snapPtr->loop.get() != heldLoop) { allNotesOff(); numPending = 0; heldLoop = snapPtr->loop.get(); }
    held = snapPtr;

    // Host loop brace: if this block runs past the loop end, play up to it, then continue from the loop start.
    const double samplesPerPpq = 60.0 / juce::jmax (1.0, host.bpm) * sampleRate;
    const double ppq1 = host.ppq + n / samplesPerPpq;
    if (host.playing && host.looping && host.loopEnd > host.loopStart && host.ppq < host.loopEnd && ppq1 > host.loopEnd + 1e-9)
    {
        const int split = juce::jlimit (0, n, (int) std::llround ((host.loopEnd - host.ppq) * samplesPerPpq));
        if (split > 0 && split < n)
        {
            NoteList first, second;
            for (int i = 0; i < notes.n; ++i)
            {
                const auto& e = notes.e[(size_t) i];
                if (e.sample < split) first.add (e.sample, e.note, e.velocity);
                else second.add (e.sample - split, e.note, e.velocity);
            }
            const int ch = juce::jmin (2, out.getNumChannels());
            juce::AudioBuffer<float> o1 (out.getArrayOfWritePointers(), ch, 0, split), a1 (sendA.getArrayOfWritePointers(), 2, 0, split),
                b1 (sendB.getArrayOfWritePointers(), 2, 0, split);
            juce::AudioBuffer<float> o2 (out.getArrayOfWritePointers(), ch, split, n - split), a2 (sendA.getArrayOfWritePointers(), 2, split, n - split),
                b2 (sendB.getArrayOfWritePointers(), 2, split, n - split);
            processSegment (host, first, *snapPtr, o1, a1, b1);
            HostPosition h2 = host;
            h2.ppq = host.loopStart;
            processSegment (h2, second, *snapPtr, o2, a2, b2);
            return;
        }
    }
    processSegment (host, notes, *snapPtr, out, sendA, sendB);
}

void Sequencer::processSegment (const HostPosition& host, const NoteList& notes, const EngineSnapshot& s,
                                juce::AudioBuffer<float>& out, juce::AudioBuffer<float>& sendA, juce::AudioBuffer<float>& sendB)
{
    const int n = out.getNumSamples();
    const Feel& feel = hasFeelOverride ? feelOverride : s.feel;

    // Collect this block's events as (offset, kind) pairs in time order.
    struct Ev { int offset; int kind; /*0 seq pending idx, 1 midi*/ int idx; float vel; };
    std::array<Ev, 64> evs {};
    int numEvs = 0;
    std::array<Pending, 16> fired {};
    int numFired = 0;

    const int spb = (int) s.div;
    const double bpm = juce::jmax (1.0, host.bpm);
    const double samplesPerPpq = 60.0 / bpm * sampleRate;
    const int64_t stepLen = (int64_t) std::llround (samplesPerPpq / spb);
    const int len = s.pattern.length();

    if (host.playing && s.seqOn && len > 0)
    {
        const double ppq0 = host.ppq, ppq1 = host.ppq + n / samplesPerPpq;
        const bool jumped = ! wasPlaying || spb != lastSpb || std::abs (ppq0 - expectedPpq) > 1.5 / samplesPerPpq;
        lastSpb = spb;
        if (jumped)
        {
            numPending = 0;
            if (seqVoice >= 0) voices[(size_t) seqVoice].stop();
            lastScheduledK = (int64_t) std::ceil (ppq0 * spb - 1e-7) - 1;
        }
        // Schedule up to half a step ahead so early nudges can fire before their grid point.
        while ((double) (lastScheduledK + 1) / spb < ppq1 + 0.5 / spb && numPending < (int) pending.size())
        {
            const int64_t k = ++lastScheduledK;
            const int stepIndex = (int) (((k % len) + len) % len);
            const auto& st = s.pattern.at (stepIndex);
            Pending p { (double) k / spb, k, stepIndex, false, 0 };
            if (! st.isRest())
            {
                std::uniform_real_distribution<float> uni (0.0f, 1.0f);
                p.fire = uni (rng) < feel.chance || feel.chance >= 1.0f;
                if (feel.nudge > 0)
                {
                    const double frac = (uni (rng) * 2.0 - 1.0) * 0.5 * feel.nudge;
                    p.ppq += frac / spb;
                    if (p.ppq < ppq0) p.ppq = ppq0; // never earlier than this block (only after a jump)
                }
                if (feel.randomPitch > 0)
                    p.extraPitch = std::uniform_int_distribution<int> (-feel.randomPitch, feel.randomPitch) (rng);
            }
            pending[(size_t) numPending++] = p;
        }
        // Move pending events that fall in this block into `fired`; drop any we've passed.
        int keep = 0;
        for (int i = 0; i < numPending; ++i)
        {
            const auto p = pending[(size_t) i];
            if (p.ppq >= ppq1 - 1e-9) { pending[(size_t) keep++] = p; continue; }
            if (p.ppq >= ppq0 - 1e-9 && numFired < (int) fired.size() && numEvs < (int) evs.size())
            {
                const int off = juce::jlimit (0, n - 1, (int) std::llround ((p.ppq - ppq0) * samplesPerPpq));
                fired[(size_t) numFired] = p;
                evs[(size_t) numEvs++] = { off, 0, numFired++, 1.0f };
            }
        }
        numPending = keep;
        expectedPpq = ppq1;
        wasPlaying = true;

        for (int i = 0; i < notes.n && numEvs < (int) evs.size(); ++i)
        {
            const auto& e = notes.e[(size_t) i];
            evs[(size_t) numEvs++] = { juce::jlimit (0, n - 1, e.sample), 1, e.note, e.velocity };
        }
        // Stable insertion sort by offset (no allocation; at most a few dozen events).
        for (int i = 1; i < numEvs; ++i)
            for (int j = i; j > 0 && evs[(size_t) j - 1].offset > evs[(size_t) j].offset; --j) std::swap (evs[(size_t) j - 1], evs[(size_t) j]);

        int cursor = 0;
        auto renderTo = [&] (int to)
        {
            for (auto& v : voices) v.render (out, sendA, sendB, cursor, to - cursor);
            cursor = to;
        };
        for (int e = 0; e < numEvs; ++e)
        {
            const auto& ev = evs[(size_t) e];
            renderTo (ev.offset);
            if (ev.kind == 0)
            {
                const auto& p = fired[(size_t) ev.idx];
                if (! p.fire) continue;
                const auto& st = s.pattern.at (p.step);
                const int64_t gate = feel.tighten > 0 ? (int64_t) std::llround (stepLen * (1.0 - 0.75 * feel.tighten)) : 0;
                trigger (s, Pattern::sliceIndexFor (st.pos, s.slices), st.edit, p.extraPitch, stepLen, gate, 1.0f, true, p.k, p.step, ev.offset);
                lastStep.store (p.step);
            }
            else
            {
                const int idx = ev.idx - 60;
                if (idx >= 0) trigger (s, idx, StepEdit {}, 0, 0, 0, ev.vel, false, -1, -1, ev.offset);
            }
        }
        renderTo (n);
    }
    else
    {
        if (wasPlaying && seqVoice >= 0) voices[(size_t) seqVoice].stop();
        wasPlaying = false;
        numPending = 0;
        lastStep.store (-1);
        int cursor = 0;
        for (int i = 0; i < notes.n; ++i)
        {
            const auto& e = notes.e[(size_t) i];
            const int off = juce::jlimit (cursor, juce::jmax (cursor, n - 1), e.sample);
            for (auto& v : voices) v.render (out, sendA, sendB, cursor, off - cursor);
            cursor = off;
            const int idx = e.note - 60;
            if (idx >= 0) trigger (s, idx, StepEdit {}, 0, 0, 0, e.velocity, false, -1, -1, off);
        }
        for (auto& v : voices) v.render (out, sendA, sendB, cursor, n - cursor);
    }
    sampleCounter += n;
}

void requestNeededPitches (const EngineSnapshot& s)
{
    if (s.pitch == nullptr || s.pitchMode != PitchMode::KeepLength) return;
    std::array<bool, PitchCache::kMaxSemi - PitchCache::kMinSemi + 1> want {};
    const int rp = juce::jlimit (0, 12, s.feel.randomPitch);
    for (int i = 0; i < s.pattern.length(); ++i)
    {
        const auto& st = s.pattern.at (i);
        if (st.isRest()) continue;
        for (int r = -rp; r <= rp; ++r)
        {
            const int semi = juce::jlimit (PitchCache::kMinSemi, PitchCache::kMaxSemi, st.edit.pitch + r);
            want[(size_t) (semi - PitchCache::kMinSemi)] = true;
        }
    }
    for (int i = 0; i < (int) want.size(); ++i)
        if (want[(size_t) i]) s.pitch->request (i + PitchCache::kMinSemi);
}

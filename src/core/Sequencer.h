#pragma once
#include "EngineSnapshot.h"
#include "Voice.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <random>

struct HitLog
{
    int64_t sampleTime = 0; // samples processed since prepare()
    int64_t k = 0;          // absolute step number (ppq * stepsPerBeat); -1 for MIDI
    int step = -1;          // pattern step, -1 for MIDI
    int slice = 0;
    int extraPitch = 0;
    int64_t gate = 0;
    float velocity = 1.0f;
};

// Ask the pitch cache for every semitone this snapshot can play (step pitch ± Random Pitch).
// Message thread only: PitchCache::request locks.
void requestNeededPitches (const EngineSnapshot&);

// Allocation-free list of note-ons for one block (sample offset, note, velocity 0..1).
struct NoteList
{
    struct NoteOn { int sample; int note; float velocity; };
    std::array<NoteOn, 128> e {};
    int n = 0;
    void add (int sample, int note, float vel) { if (n < (int) e.size()) e[(size_t) n++] = { sample, note, vel }; }
    static NoteList fromMidi (const juce::MidiBuffer&, int startSample = 0, int numSamples = 1 << 30);
};

class Sequencer
{
public:
    static constexpr int kNumVoices = 24;

    void prepare (double sampleRate, int maxBlock);
    void process (const HostPosition&, const NoteList&, const std::shared_ptr<const EngineSnapshot>&,
                  juce::AudioBuffer<float>& out, juce::AudioBuffer<float>& sendA, juce::AudioBuffer<float>& sendB);
    void process (const HostPosition& h, const juce::MidiBuffer& m, const std::shared_ptr<const EngineSnapshot>& s,
                  juce::AudioBuffer<float>& out, juce::AudioBuffer<float>& a, juce::AudioBuffer<float>& b)
    {
        process (h, NoteList::fromMidi (m), s, out, a, b);
    }
    void setSeed (uint32_t s) { rng.seed (s); }
    void setFeel (const Feel& f) { feelOverride = f; hasFeelOverride = true; }
    void allNotesOff();

    int currentStep() const { return lastStep.load(); }
    int activeSequencerVoices() const;
    std::vector<HitLog> takeLog(); // message/test thread only

private:
    struct Pending { double ppq; int64_t k; int step; bool fire; int extraPitch; };

    void processSegment (const HostPosition&, const NoteList&, const EngineSnapshot&,
                         juce::AudioBuffer<float>& out, juce::AudioBuffer<float>& sendA, juce::AudioBuffer<float>& sendB);
    void trigger (const EngineSnapshot&, int sliceIndex, const StepEdit&, int extraPitch, int64_t step, int64_t gate,
                  float velocity, bool isSeq, int64_t k, int stepIndex, int offset);
    int freeVoice();

    double sampleRate = 44100;
    std::array<Voice, kNumVoices> voices;
    std::array<bool, kNumVoices> voiceIsSeq {};
    std::array<int64_t, kNumVoices> voiceStarted {};
    int seqVoice = -1;
    std::shared_ptr<const EngineSnapshot> held; // keeps the loop alive while voices play
    const void* heldLoop = nullptr;

    bool wasPlaying = false;
    double expectedPpq = 0;
    int64_t lastScheduledK = 0;
    int lastSpb = 0;
    std::array<Pending, 16> pending {};
    int numPending = 0;

    int64_t sampleCounter = 0;
    Feel feelOverride;
    bool hasFeelOverride = false;
    std::mt19937 rng { 1 };
    std::atomic<int> lastStep { -1 };

    std::array<HitLog, 4096> log {};
    std::atomic<int> logCount { 0 };
};

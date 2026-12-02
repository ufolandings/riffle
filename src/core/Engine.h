#pragma once
#include "FxBuses.h"
#include "LoopAnalysis.h"
#include "Sequencer.h"
#include "SliceFeatures.h"
#include "Shuffler.h"
#include "State.h"
#include <functional>

// Owns all Riffle audio state. Every method except process() is message-thread only.
class Engine : private juce::Timer
{
public:
    Engine();
    ~Engine() override;

    void prepare (double sampleRate, int maxBlock);

    juce::String loadLoop (const juce::File&);  // returns an error message, empty on success
    juce::String loadLoop (const juce::AudioBuffer<float>& audio, double rate, const juce::String& name);

    void setSliceSettings (const SliceSettings&, bool barsAuto);
    SliceSettings sliceSettings() const { return settings; }
    bool barsAuto() const { return autoBars; }
    void splitSlice (int index, int64_t at);

    void shuffle();
    bool undoShuffle();
    void editPattern (const std::function<void (Pattern&, const std::vector<Slice>&)>&);
    void setPitchMode (PitchMode);
    void setStepDiv (StepDiv);
    void setSeqOn (bool);
    void audition (int sliceIndex);

    std::shared_ptr<const EngineSnapshot> snapshot() const;
    const std::vector<SliceFeatures>& features() const { return feats; }
    const juce::String& loopName() const { return name; }
    int currentStep() const { return seq.currentStep(); }
    double hostBpm() const { return lastBpm.load(); }
    std::vector<HitLog> takeHitLog() { return seq.takeLog(); }

    // Audio thread.
    void process (const HostPosition&, const juce::MidiBuffer&, juce::AudioBuffer<float>& out, const FxParams&, float outGainDb);
    void setFeel (const Feel& f) { seq.setFeel (f); randomPitchSeen.store (f.randomPitch); }

    RiffleState getState() const;
    void setState (const RiffleState&);
    juce::File renderForExport (const FxParams&, const Feel&, int passes, float outGainDb, const juce::File& dir) const;

    void collectGarbage();
    juce::ChangeBroadcaster changes; // fires after any edit, on the message thread

private:
    void timerCallback() override;
    void reslice (bool resetPattern);
    void publish();
    void rescaleTo (double newRate);

    double sr = 44100;
    int maxBlock = 512;
    juce::AudioBuffer<float> source; // original audio, stereo
    double sourceRate = 44100;
    std::shared_ptr<const juce::AudioBuffer<float>> loop; // at sr
    juce::String name;
    SliceSettings settings;
    bool autoBars = true;
    std::vector<Slice> slices;
    std::vector<SliceFeatures> feats;
    Pattern pattern;
    StepDiv div = StepDiv::Sixteenth;
    PitchMode pitchMode = PitchMode::KeepLength;
    bool seqOn = true;
    Shuffler shuffler;
    PitchCache pitch;
    juce::Random random;

    juce::SpinLock snapLock;
    std::shared_ptr<const EngineSnapshot> current;
    std::vector<std::shared_ptr<const EngineSnapshot>> retired;

    // audio side
    Sequencer seq;
    FxBuses fx;
    std::shared_ptr<const EngineSnapshot> audioSnap;
    juce::AudioBuffer<float> sendA, sendB;
    juce::AbstractFifo auditionFifo { 32 };
    std::array<int, 32> auditionData {};
    std::atomic<double> lastBpm { 120.0 };
    std::atomic<int> randomPitchSeen { 0 };
    int randomPitchRequested = 0;
};

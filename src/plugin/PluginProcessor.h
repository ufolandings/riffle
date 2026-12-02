#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "core/Engine.h"

class RiffleProcessor : public juce::AudioProcessor
{
public:
    RiffleProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Riffle"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    FxParams currentFx() const;
    Feel currentFeel() const;
    float outGainDb() const { return outGain->load(); }
    RiffleState fullState() const;           // engine state + params
    void applyState (const RiffleState&);

    Engine engine;
    juce::AudioProcessorValueTreeState params;
    juce::String lastStateError;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float> *chance, *nudge, *randPitch, *tighten, *filterType, *cutoff, *reso, *drive, *returnA,
        *delayDiv, *feedback, *delayMix, *revSize, *revMix, *returnB, *outGain;
};

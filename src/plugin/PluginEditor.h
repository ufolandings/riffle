#pragma once
#include "PluginProcessor.h"

class RiffleEditor : public juce::AudioProcessorEditor
{
public:
    explicit RiffleEditor (RiffleProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override {}
};

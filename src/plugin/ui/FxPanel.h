#pragma once
#include "UiHost.h"

// One titled panel of parameter knobs (and optional combo boxes) bound to the APVTS.
class ParamPanel : public juce::Component
{
public:
    ParamPanel (juce::AudioProcessorValueTreeState&, const juce::String& title, juce::Colour titleColour, juce::Colour arc,
                std::vector<std::pair<juce::String, juce::String>> knobs,         // param id, label
                std::vector<std::pair<juce::String, juce::String>> combos = {});  // param id, label
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::String title;
    juce::Colour titleColour;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<juce::SliderParameterAttachment>> knobAtt;
    std::vector<std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<juce::ComboBoxParameterAttachment>> comboAtt;
};

// Grab handle that renders the pattern (with FX tails) and drags the WAV into the DAW.
class DragOutHandle : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragOutHandle (UiHost&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseUp (const juce::MouseEvent&) override { started = false; }

private:
    UiHost& host;
    juce::ComboBox passes;
    bool started = false;
    juce::String status { "Drag audio to Live" };
};

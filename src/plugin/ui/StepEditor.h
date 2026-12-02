#pragma once
#include "UiHost.h"

// Edits the selected step: pitch, ratchet, fades, gain, sends, reverse; and splits its slice.
class StepEditor : public juce::Component
{
public:
    explicit StepEditor (UiHost&);
    void refresh();  // pull values for the selected step
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void push();     // write values to the selected step
    UiHost& host;
    Knob pitch { "Pitch", col (rcol::accent) }, ratchet { "Ratchet", col (rcol::accent) },
        fadeIn { "Fade in", col (rcol::accent) }, fadeOut { "Fade out", col (rcol::accent) },
        gain { "Gain", col (rcol::accent) }, sendA { "Send A", col (rcol::fxA) }, sendB { "Send B", col (rcol::fxB) };
    juce::TextButton reverse { "Reverse" }, split { "Split slice" };
    bool updating = false;
};

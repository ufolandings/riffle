#pragma once
#include "UiHost.h"

// Loop waveform coloured by slice. Click: select+audition a slice. Shift-click: split there.
// Drag: drop the slice onto a step.
class WaveformView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WaveformView (UiHost&);
    void paint (juce::Graphics&) override;
    void resized() override { peaksFor = nullptr; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    int sliceAt (int x) const;
    int64_t sampleAt (int x) const;
    void rebuildPeaks();
    UiHost& host;
    std::vector<std::pair<float, float>> peaks;
    const void* peaksFor = nullptr;
    int64_t loopLen = 0;
    bool dragStarted = false;
    int pressedSlice = -1;
};

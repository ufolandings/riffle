#pragma once
#include "UiHost.h"

// Every slice as a dot: x = brightness, y = low end (higher = more bass), size = loudness.
// Click to hear it; drag it onto a step.
class ConstellationView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ConstellationView (UiHost&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (24, 24).withTrimmedTop (18); }
    juce::Point<float> centreOf (const SliceFeatures&) const;
    static float radius (const SliceFeatures& f) { return 4.0f + f.mapSize * 10.0f; }
    int dotAt (juce::Point<float>) const;
    UiHost& host;
    int pressed = -1, hover = -1;
    bool dragging = false;
};

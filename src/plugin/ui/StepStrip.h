#pragma once
#include "UiHost.h"

// The sequence: one cell per step. Click selects; clicking the selected step toggles its lock;
// right-click clears; drag a step onto another to swap; drop a slice to place it.
class StepStrip : public juce::Component, public juce::DragAndDropTarget, public juce::SettableTooltipClient
{
public:
    explicit StepStrip (UiHost&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override { hover = -1; repaint(); }
    void itemDropped (const SourceDetails&) override;
    void setPlayingStep (int s) { if (s != playing) { playing = s; repaint(); } }

private:
    int stepAt (juce::Point<int>) const;
    juce::Rectangle<float> cell (int i, int n) const;
    UiHost& host;
    int pressed = -1, hover = -1, playing = -1;
    bool dragging = false, wasSelected = false;
};

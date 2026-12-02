#include "PluginEditor.h"

RiffleEditor::RiffleEditor (RiffleProcessor& p) : AudioProcessorEditor (p)
{
    setResizable (true, true);
    setResizeLimits (900, 560, 1600, 1000);
    setSize (1100, 700);
}

void RiffleEditor::paint (juce::Graphics& g) { g.fillAll (juce::Colour (0xff111216)); }

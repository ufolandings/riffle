#pragma once
#include "UiHost.h"

class Toolbar : public juce::Component
{
public:
    explicit Toolbar (UiHost&);
    void refresh();  // pull state from the engine
    void paint (juce::Graphics&) override;
    void resized() override;
    void setMessage (const juce::String& m, bool isError) { message = m; messageIsError = isError; repaint(); }
    void layoutSequenceRow (juce::Rectangle<int>); // places the sequence controls (owned here, parented by the editor)

    juce::TextButton seq { "Seq on" }, undo { "Undo" }, shuffle { "Shuffle" };
    juce::ComboBox steps, stepSize;

private:
    void pushSliceSettings();
    void chooseLoop();
    void savePreset();
    void loadPreset();
    UiHost& host;
    juce::TextButton load { "Load loop" }, pitchMode { "Pitch: keep length" }, save { "Save" }, open { "Open" };
    juce::ComboBox mode, division, bars;
    juce::Slider sensitivity;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String message;
    bool messageIsError = false, updating = false;
    juce::Rectangle<int> messageArea, logoArea;
};

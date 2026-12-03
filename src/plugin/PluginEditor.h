#pragma once
#include "PluginProcessor.h"
#include "ui/ConstellationView.h"
#include "ui/FxPanel.h"
#include "ui/StepEditor.h"
#include "ui/StepStrip.h"
#include "ui/Toolbar.h"
#include "ui/WaveformView.h"

class RiffleEditor : public juce::AudioProcessorEditor,
                     public juce::DragAndDropContainer,
                     public juce::FileDragAndDropTarget,
                     private juce::ChangeListener,
                     private juce::Timer,
                     private UiHost
{
public:
    explicit RiffleEditor (RiffleProcessor&);
    ~RiffleEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    bool keyPressed (const juce::KeyPress&) override;

    // UiHost
    RiffleProcessor& processor() override { return proc; }
    int selectedStep() const override { return selected; }
    void selectStep (int) override;
    void showMessage (const juce::String&, bool isError) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    RiffleProcessor& proc;
    RiffleLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    int selected = 0;
    bool fileHover = false;
    Toolbar toolbar { *this };
    WaveformView waveform { *this };
    StepStrip stepStrip { *this };
    StepEditor stepEditor { *this };
    ConstellationView constellation { *this };
    ParamPanel feel, fxA, fxB;
    DragOutHandle dragOut { *this };
    juce::Rectangle<int> seqRowLabel, headerBar, footerBar;
};

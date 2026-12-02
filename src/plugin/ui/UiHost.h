#pragma once
#include "../PluginProcessor.h"
#include "RiffleLookAndFeel.h"

// What child views need from the editor.
class UiHost
{
public:
    virtual ~UiHost() = default;
    virtual RiffleProcessor& processor() = 0;
    virtual int selectedStep() const = 0;
    virtual void selectStep (int) = 0;
    virtual void showMessage (const juce::String&, bool isError) = 0;

    Engine& engine() { return processor().engine; }
    // Slice index the selected step plays, or -1.
    int selectedSlice()
    {
        auto s = engine().snapshot();
        const int st = selectedStep();
        return (s && s->pattern.valid (st)) ? Pattern::sliceIndexFor (s->pattern.at (st).pos, s->slices) : -1;
    }
};

inline juce::String sliceDragId (int i) { return "slice:" + juce::String (i); }
inline juce::String stepDragId (int i) { return "step:" + juce::String (i); }

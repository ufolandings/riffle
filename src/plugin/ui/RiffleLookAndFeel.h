#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "core/Colours.h"

inline juce::Colour col (uint32_t argb) { return juce::Colour (argb); }
inline juce::Colour sliceColour (int index, int count) { return juce::Colour (sliceColourARGB (index, count)); }

class RiffleLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RiffleLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (12.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::FontOptions (12.0f); }
    juce::Font getPopupMenuFont() override { return juce::FontOptions (13.0f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
};

// A rotary knob with its name underneath; the value pops up while dragging.
class Knob : public juce::Component
{
public:
    Knob (const juce::String& name, juce::Colour arc);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;

private:
    juce::String name;
};

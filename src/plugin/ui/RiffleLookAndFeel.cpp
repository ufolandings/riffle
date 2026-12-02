#include "RiffleLookAndFeel.h"

RiffleLookAndFeel::RiffleLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, col (rcol::window));
    setColour (juce::ComboBox::backgroundColourId, col (rcol::control));
    setColour (juce::ComboBox::outlineColourId, col (rcol::controlBorder));
    setColour (juce::ComboBox::textColourId, col (rcol::text));
    setColour (juce::ComboBox::arrowColourId, col (rcol::label));
    setColour (juce::PopupMenu::backgroundColourId, col (rcol::panel));
    setColour (juce::PopupMenu::textColourId, col (rcol::text));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col (rcol::control));
    setColour (juce::PopupMenu::highlightedTextColourId, col (rcol::accent));
    setColour (juce::TextButton::buttonColourId, col (rcol::control));
    setColour (juce::TextButton::buttonOnColourId, col (rcol::control));
    setColour (juce::TextButton::textColourOffId, col (rcol::text));
    setColour (juce::TextButton::textColourOnId, col (rcol::accent));
    setColour (juce::Label::textColourId, col (rcol::text));
    setColour (juce::Slider::textBoxTextColourId, col (rcol::text));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, col (rcol::panel));
    setColour (juce::BubbleComponent::backgroundColourId, col (rcol::panel));
    setColour (juce::BubbleComponent::outlineColourId, col (rcol::controlBorder));
    setColour (juce::TooltipWindow::backgroundColourId, col (rcol::panel));
    setColour (juce::TooltipWindow::textColourId, col (rcol::text));
}

void RiffleLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 2.0f;
    const auto c = bounds.getCentre();
    g.setColour (col (rcol::control));
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (col (rcol::controlBorder));
    g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 0.8f);
    const float angle = start + pos * (end - start);
    const float arcR = r - 1.5f;
    // Bipolar knobs (range crossing zero) draw from the centre.
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? (start + end) / 2.0f : start;
    juce::Path arc;
    arc.addCentredArc (c.x, c.y, arcR, arcR, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
    g.strokePath (arc, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float pr = r * 0.62f;
    g.setColour (col (rcol::text));
    g.drawLine (c.x, c.y, c.x + pr * std::sin (angle), c.y - pr * std::cos (angle), 1.6f);
}

void RiffleLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                          juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cy = (float) y + (float) h / 2.0f;
    g.setColour (col (rcol::control));
    g.fillRoundedRectangle ((float) x, cy - 2, (float) w, 4, 2);
    g.setColour (s.findColour (juce::Slider::trackColourId));
    g.fillRoundedRectangle ((float) x, cy - 2, pos - (float) x, 4, 2);
    g.setColour (col (rcol::text));
    g.fillEllipse (pos - 6, cy - 6, 12, 12);
}

void RiffleLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto fill = base;
    if (down) fill = fill.brighter (0.15f); else if (over) fill = fill.brighter (0.07f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 6);
    if (base == col (rcol::control))
    {
        g.setColour (b.getToggleState() ? col (rcol::accent).withAlpha (0.7f) : col (rcol::controlBorder));
        g.drawRoundedRectangle (r, 6, 0.8f);
    }
}

void RiffleLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 0), juce::Justification::centred, 1);
}

void RiffleLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 6);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 6, 0.8f);
    juce::Path arrow;
    const float ax = (float) w - 13, ay = (float) h / 2 - 2;
    arrow.addTriangle (ax, ay, ax + 7, ay, ax + 3.5f, ay + 4);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

void RiffleLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 0, box.getWidth() - 20, box.getHeight());
    label.setFont (getComboBoxFont (box));
}

Knob::Knob (const juce::String& n, juce::Colour arc) : name (n)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setPopupDisplayEnabled (true, true, nullptr);
    slider.setColour (juce::Slider::rotarySliderFillColourId, arc);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (180);
    addAndMakeVisible (slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (16);
    const int d = juce::jmin (r.getWidth(), r.getHeight(), 40);
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}

void Knob::paint (juce::Graphics& g)
{
    g.setColour (col (rcol::label));
    g.setFont (juce::FontOptions (11.0f));
    g.drawFittedText (name, getLocalBounds().removeFromBottom (15), juce::Justification::centred, 1);
}

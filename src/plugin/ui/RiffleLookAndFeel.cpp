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
    setColour (juce::TextButton::textColourOffId, col (rcol::textDim));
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
    // BassGen-style ring: a thick track with the value arc, and a dark centre disc.
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (1);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 2.0f;
    const auto c = bounds.getCentre();
    const float thick = juce::jmax (4.0f, r * 0.27f);
    const float ringR = r - thick / 2.0f;
    juce::Path track;
    track.addCentredArc (c.x, c.y, ringR, ringR, 0, start, end, true);
    g.setColour (col (rcol::track));
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    const float angle = start + pos * (end - start);
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? (start + end) / 2.0f : start;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, ringR, ringR, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (arc, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }
    const float inner = r - thick - 1.0f;
    g.setColour (col (rcol::bar));
    g.fillEllipse (c.x - inner, c.y - inner, inner * 2, inner * 2);
    // Small tick showing the position.
    g.setColour (col (rcol::text).withAlpha (0.85f));
    const float t0 = inner * 0.35f, t1 = inner * 0.85f;
    g.drawLine (c.x + t0 * std::sin (angle), c.y - t0 * std::cos (angle), c.x + t1 * std::sin (angle), c.y - t1 * std::cos (angle), 1.6f);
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
    if (base == col (rcol::accent))   // the one filled, primary button
    {
        g.setColour (down ? base.darker (0.15f) : over ? base.brighter (0.12f) : base);
        g.fillRoundedRectangle (r, 6);
        return;
    }
    // Everything else: transparent with a hairline border, like BassGen's secondary buttons.
    if (down || over) { g.setColour (col (rcol::control).brighter (down ? 0.12f : 0.04f)); g.fillRoundedRectangle (r, 6); }
    g.setColour (b.getToggleState() ? col (rcol::accent) : col (rcol::controlBorder));
    g.drawRoundedRectangle (r, 6, 1.0f);
}

void RiffleLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool primary = b.findColour (juce::TextButton::buttonColourId) == col (rcol::accent);
    g.setFont (primary ? juce::FontOptions (14.0f).withStyle ("Bold").withKerningFactor (0.04f) : getTextButtonFont (b, b.getHeight()));
    g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 0), juce::Justification::centred, 1);
}

void RiffleLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 6);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 6, 1.0f);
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
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (28);
    const int d = juce::jmin (r.getWidth(), r.getHeight(), 46);
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().removeFromBottom (27);
    g.setColour (col (rcol::text));
    g.setFont (juce::FontOptions (12.0f).withStyle ("Bold"));
    g.drawFittedText (name, r.removeFromTop (14), juce::Justification::centred, 1);
    g.setColour (col (rcol::label));
    g.setFont (juce::FontOptions (11.0f));
    g.drawFittedText (slider.getTextFromValue (slider.getValue()), r, juce::Justification::centred, 1);
}

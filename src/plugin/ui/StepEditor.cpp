#include "StepEditor.h"

StepEditor::StepEditor (UiHost& h) : host (h)
{
    pitch.slider.setRange (-24, 24, 1);
    pitch.slider.setDoubleClickReturnValue (true, 0);
    ratchet.slider.setRange (1, 4, 1);
    for (auto* k : { &fadeIn, &fadeOut, &sendA, &sendB }) k->slider.setRange (0, 1, 0.01);
    gain.slider.setRange (0, 2, 0.01);
    for (auto* k : { &fadeIn, &fadeOut, &sendA, &sendB, &gain })
        k->slider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    pitch.slider.textFromValueFunction = [] (double v) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st"; };
    ratchet.slider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + "x"; };
    gain.slider.setDoubleClickReturnValue (true, 1);
    for (auto* k : { &pitch, &ratchet, &fadeIn, &fadeOut, &gain, &sendA, &sendB })
    {
        addAndMakeVisible (*k);
        k->slider.onValueChange = [this, k] { k->repaint(); if (! updating) push(); };
    }
    reverse.setClickingTogglesState (true);
    reverse.onClick = [this] { if (! updating) push(); };
    split.setTooltip ("Split this step's slice in two");
    split.onClick = [this] {
        const int si = host.selectedSlice();
        if (si >= 0) host.engine().splitSlice (si, -1);
    };
    addAndMakeVisible (reverse);
    addAndMakeVisible (split);
    refresh();
}

void StepEditor::refresh()
{
    auto s = host.engine().snapshot();
    const int st = host.selectedStep();
    if (! s || ! s->pattern.valid (st)) return;
    const auto& e = s->pattern.at (st).edit;
    const juce::ScopedValueSetter<bool> u (updating, true);
    pitch.slider.setValue (e.pitch, juce::dontSendNotification);
    ratchet.slider.setValue (e.ratchet, juce::dontSendNotification);
    fadeIn.slider.setValue (e.fadeIn, juce::dontSendNotification);
    fadeOut.slider.setValue (e.fadeOut, juce::dontSendNotification);
    gain.slider.setValue (e.gain, juce::dontSendNotification);
    sendA.slider.setValue (e.sendA, juce::dontSendNotification);
    sendB.slider.setValue (e.sendB, juce::dontSendNotification);
    reverse.setToggleState (e.reverse, juce::dontSendNotification);
    repaint();
}

void StepEditor::push()
{
    StepEdit e;
    e.pitch = (int) pitch.slider.getValue();
    e.ratchet = (int) ratchet.slider.getValue();
    e.fadeIn = (float) fadeIn.slider.getValue();
    e.fadeOut = (float) fadeOut.slider.getValue();
    e.gain = (float) gain.slider.getValue();
    e.sendA = (float) sendA.slider.getValue();
    e.sendB = (float) sendB.slider.getValue();
    e.reverse = reverse.getToggleState();
    const int st = host.selectedStep();
    host.engine().editPattern ([=] (Pattern& p, const std::vector<Slice>&) { if (p.valid (st)) p.at (st).edit = e; });
}

void StepEditor::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    auto head = getLocalBounds().reduced (12, 8).removeFromTop (18);
    drawSectionLabel (g, "Step " + juce::String (host.selectedStep() + 1) + "  edit", head);
    const int si = host.selectedSlice();
    if (si >= 0)
    {
        // Slice chip in the slice's colour.
        const juce::String t = "Slice " + juce::String (si + 1);
        auto chip = head.removeFromRight (70).toFloat().reduced (0, 1);
        g.setColour (sliceColour (si, 0).withAlpha (0.18f));
        g.fillRoundedRectangle (chip, 4);
        g.setColour (sliceColour (si, 0));
        g.setFont (juce::FontOptions (11.0f).withStyle ("Bold"));
        g.drawText (t, chip, juce::Justification::centred);
    }
    else drawSectionLabel (g, "rest", head, col (rcol::label), juce::Justification::centredRight);
}

void StepEditor::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    r.removeFromTop (24);
    auto buttons = r.removeFromBottom (28);
    r.removeFromBottom (6);
    auto row1 = r.removeFromTop (r.getHeight() / 2), row2 = r;
    auto place = [] (juce::Rectangle<int> row, std::initializer_list<Knob*> ks) {
        const int w = row.getWidth() / 4;
        for (auto* k : ks) k->setBounds (row.removeFromLeft (w));
    };
    place (row1, { &pitch, &ratchet, &fadeIn, &fadeOut });
    place (row2, { &gain, &sendA, &sendB });
    reverse.setBounds (buttons.removeFromLeft (90));
    buttons.removeFromLeft (8);
    split.setBounds (buttons.removeFromLeft (100));
}

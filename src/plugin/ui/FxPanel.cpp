#include "FxPanel.h"

ParamPanel::ParamPanel (juce::AudioProcessorValueTreeState& apvts, const juce::String& t, juce::Colour tc, juce::Colour arc,
                        std::vector<std::pair<juce::String, juce::String>> ks, std::vector<std::pair<juce::String, juce::String>> cs)
    : title (t), titleColour (tc)
{
    for (auto& [id, label] : ks)
    {
        auto k = std::make_unique<Knob> (label, arc);
        if (auto* p = apvts.getParameter (id))
        {
            knobAtt.push_back (std::make_unique<juce::SliderParameterAttachment> (*p, k->slider));
            k->slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
            const auto unit = p->getLabel();
            const auto paramId = id;
            k->slider.textFromValueFunction = [unit, paramId] (double v) -> juce::String {
                if (paramId == "cutoff") return v >= 1000 ? juce::String (v / 1000.0, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
                if (unit == "dB") return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB";
                if (unit == "%") return juce::String (juce::roundToInt (v)) + "%";
                if (unit == "st") return juce::String (juce::roundToInt (v)) + " st";
                return juce::String (juce::roundToInt (v * 100.0)) + "%";
            };
            k->slider.updateText();
        }
        addAndMakeVisible (*k);
        knobs.push_back (std::move (k));
    }
    for (auto& [id, label] : cs)
    {
        auto c = std::make_unique<juce::ComboBox> (label);
        c->setTooltip (label);
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id)))
        {
            c->addItemList (p->choices, 1);
            comboAtt.push_back (std::make_unique<juce::ComboBoxParameterAttachment> (*p, *c));
        }
        addAndMakeVisible (*c);
        combos.push_back (std::move (c));
    }
}

void ParamPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    auto head = getLocalBounds().reduced (12, 8).removeFromTop (16);
    g.setColour (titleColour);
    g.fillEllipse (head.removeFromLeft (7).toFloat().withSizeKeepingCentre (6, 6));
    head.removeFromLeft (6);
    drawSectionLabel (g, title, head);
}

void ParamPanel::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    auto top = r.removeFromTop (22);
    top.removeFromLeft (juce::jmin (150, top.getWidth() / 2));
    for (auto it = combos.rbegin(); it != combos.rend(); ++it)
    {
        (*it)->setBounds (top.removeFromRight (juce::jmin (96, top.getWidth())));
        top.removeFromRight (4);
    }
    r.removeFromTop (4);
    if (knobs.empty()) return;
    const int w = r.getWidth() / (int) knobs.size();
    for (auto& k : knobs) k->setBounds (r.removeFromLeft (w));
}

DragOutHandle::DragOutHandle (UiHost& h) : host (h)
{
    passes.addItemList ({ "1 pass", "2 passes", "4 passes" }, 1);
    passes.setSelectedId (2, juce::dontSendNotification);
    addAndMakeVisible (passes);
    setTooltip ("Drag this onto an Ableton track to drop in the rendered loop, effects included");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void DragOutHandle::paint (juce::Graphics& g)
{
    // BassGen's "Drag MIDI to Live" button, for audio.
    auto area = getLocalBounds().withTrimmedBottom (34).toFloat().reduced (0, 2);
    g.setColour (col (rcol::control));
    g.fillRoundedRectangle (area, 8);
    g.setColour (col (rcol::accent));
    g.drawRoundedRectangle (area.reduced (0.5f), 8, 1.2f);
    const auto c = area.getCentre();
    g.setColour (col (rcol::text));
    for (int row = -1; row <= 1; ++row)
        for (int k = -1; k <= 1; k += 2)
            g.fillEllipse (c.x + (float) k * 4 - 2.0f, c.y + (float) row * 6 - 14, 4, 4);
    g.setFont (juce::FontOptions (12.0f).withStyle ("Bold"));
    g.drawFittedText (status, area.withTrimmedTop (area.getHeight() / 2 + 2).toNearestInt().reduced (4, 0), juce::Justification::centredTop, 2);
}

void DragOutHandle::resized()
{
    passes.setBounds (getLocalBounds().reduced (8).removeFromBottom (24));
}

void DragOutHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 6) return;
    started = true;
    auto snap = host.engine().snapshot();
    if (! snap || ! snap->loop) { host.showMessage ("Load a loop first.", true); return; }
    status = "Rendering...";
    repaint();
    const int p = passes.getSelectedId() == 1 ? 1 : passes.getSelectedId() == 2 ? 2 : 4;
    // A lasting folder: the DAW references this file after the drop.
    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Riffle").getChildFile ("Exports");
    auto file = host.engine().renderForExport (host.processor().currentFx(), host.processor().currentFeel(), p,
                                               host.processor().outGainDb(), dir);
    status = "Drag audio to Live";
    repaint();
    if (! file.existsAsFile()) { host.showMessage ("Couldn't render the loop.", true); return; }
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

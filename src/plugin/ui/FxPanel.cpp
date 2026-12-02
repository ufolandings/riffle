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
    auto b = getLocalBounds().toFloat();
    g.setColour (col (rcol::panel));
    g.fillRoundedRectangle (b, 8);
    g.setColour (col (rcol::panelBorder));
    g.drawRoundedRectangle (b.reduced (0.5f), 8, 0.8f);
    g.setColour (titleColour);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (title, getLocalBounds().reduced (10, 6).removeFromTop (14), juce::Justification::topLeft);
}

void ParamPanel::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    auto top = r.removeFromTop (20);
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
    auto b = getLocalBounds().toFloat();
    g.setColour (col (rcol::panel));
    g.fillRoundedRectangle (b, 8);
    g.setColour (col (rcol::panelBorder));
    g.drawRoundedRectangle (b.reduced (0.5f), 8, 0.8f);
    auto area = getLocalBounds().withTrimmedBottom (34).toFloat();
    const auto c = area.getCentre();
    g.setColour (col (rcol::accent));
    for (int row = -1; row <= 1; ++row)
        for (int k = -1; k <= 1; k += 2)
            g.fillEllipse (c.x + (float) k * 5 - 2.5f, c.y + (float) row * 7 - 14, 5, 5);
    g.setColour (col (rcol::label));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (status, area.withTrimmedTop (area.getHeight() / 2 + 2), juce::Justification::centredTop);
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
    status = "Drag out";
    repaint();
    if (! file.existsAsFile()) { host.showMessage ("Couldn't render the loop.", true); return; }
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

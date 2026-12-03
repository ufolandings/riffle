#include "PluginEditor.h"

RiffleEditor::RiffleEditor (RiffleProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      feel (p.params, "Feel", col (rcol::label), col (rcol::accent),
            { { "chance", "Chance" }, { "nudge", "Nudge" }, { "randPitch", "Rnd pitch" }, { "tighten", "Tighten" }, { "outGain", "Output" } }),
      fxA (p.params, "FX A  filter + drive", col (rcol::fxA), col (rcol::fxA),
           { { "cutoff", "Cutoff" }, { "reso", "Reso" }, { "drive", "Drive" }, { "returnA", "Return" } }, { { "filterType", "Filter type" } }),
      fxB (p.params, "FX B  delay + reverb", col (rcol::fxB), col (rcol::fxB),
           { { "feedback", "Feedback" }, { "delayMix", "Delay" }, { "revSize", "Size" }, { "revMix", "Reverb" }, { "returnB", "Return" } },
           { { "delayDiv", "Delay time" } })
{
    setLookAndFeel (&lnf);
    for (juce::Component* c : { (juce::Component*) &toolbar, (juce::Component*) &waveform, (juce::Component*) &stepStrip,
                                (juce::Component*) &stepEditor, (juce::Component*) &constellation, (juce::Component*) &feel,
                                (juce::Component*) &fxA, (juce::Component*) &fxB, (juce::Component*) &dragOut,
                                (juce::Component*) &toolbar.steps, (juce::Component*) &toolbar.stepSize, (juce::Component*) &toolbar.seq,
                                (juce::Component*) &toolbar.undo, (juce::Component*) &toolbar.shuffle })
        addAndMakeVisible (c);
    p.engine.changes.addChangeListener (this);
    setWantsKeyboardFocus (true);
    setResizable (true, true);
    setResizeLimits (980, 620, 1700, 1050);
    setSize (1100, 700);
    if (p.lastStateError.isNotEmpty()) showMessage (p.lastStateError, true);
    startTimerHz (30);
}

RiffleEditor::~RiffleEditor()
{
    proc.engine.changes.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void RiffleEditor::paint (juce::Graphics& g)
{
    g.fillAll (col (rcol::window));
    // Header and footer bars, as in BassGen.
    for (auto bar : { headerBar, footerBar })
    {
        g.setColour (col (rcol::bar));
        g.fillRect (bar);
    }
    g.setColour (col (rcol::panelBorder));
    g.drawHorizontalLine (headerBar.getBottom(), 0, (float) getWidth());
    g.drawHorizontalLine (footerBar.getY(), 0, (float) getWidth());
    drawSectionLabel (g, "Sequence", seqRowLabel);
    if (fileHover)
    {
        g.setColour (col (rcol::accent));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2), 10, 2);
    }
}

void RiffleEditor::resized()
{
    auto full = getLocalBounds();
    headerBar = full.removeFromTop (60);
    toolbar.setBounds (headerBar.reduced (16, 4));
    auto r = full.reduced (16, 12);
    const int h = r.getHeight();
    waveform.setBounds (r.removeFromTop (juce::jmax (90, h * 17 / 100)));
    r.removeFromTop (8);
    auto seqRow = r.removeFromTop (28);
    seqRowLabel = seqRow.removeFromLeft (64);
    toolbar.layoutSequenceRow (seqRow);
    r.removeFromTop (6);
    stepStrip.setBounds (r.removeFromTop (48));
    r.removeFromTop (8);
    const int footerH = juce::jmax (128, h * 21 / 100);
    footerBar = getLocalBounds().removeFromBottom (footerH + 12);
    auto bottom = r.removeFromBottom (footerH);
    r.removeFromBottom (24);
    stepEditor.setBounds (r.removeFromLeft (r.getWidth() * 42 / 100));
    r.removeFromLeft (8);
    constellation.setBounds (r);
    dragOut.setBounds (bottom.removeFromRight (100));
    bottom.removeFromRight (8);
    const int w = bottom.getWidth();
    feel.setBounds (bottom.removeFromLeft (w * 36 / 100)); bottom.removeFromLeft (8);
    fxA.setBounds (bottom.removeFromLeft ((bottom.getWidth() - 8) * 44 / 100)); bottom.removeFromLeft (8);
    fxB.setBounds (bottom);
}

void RiffleEditor::selectStep (int s)
{
    selected = juce::jmax (0, s);
    stepEditor.refresh();
    stepStrip.repaint(); waveform.repaint(); constellation.repaint();
}

void RiffleEditor::showMessage (const juce::String& m, bool isError) { toolbar.setMessage (m, isError); }

void RiffleEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (auto s = proc.engine.snapshot(); s && selected >= s->pattern.length()) selected = 0;
    toolbar.refresh();
    stepEditor.refresh();
    stepStrip.repaint(); waveform.repaint(); constellation.repaint();
}

void RiffleEditor::timerCallback()
{
    stepStrip.setPlayingStep (proc.engine.currentStep());
}

void RiffleEditor::fileDragExit (const juce::StringArray&)
{
    fileHover = false;
    repaint();
}

bool RiffleEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;riffle")) { fileHover = true; repaint(); return true; }
    return false;
}

void RiffleEditor::filesDropped (const juce::StringArray& files, int, int)
{
    fileHover = false;
    repaint();
    const juce::File f (files[0]);
    if (f.hasFileExtension ("riffle"))
    {
        juce::String err;
        if (auto s = loadRiffleFile (f, err)) { proc.applyState (*s); selectStep (0); showMessage ({}, false); }
        else showMessage (err, true);
        return;
    }
    const auto err = proc.engine.loadLoop (f);
    if (err.isNotEmpty()) showMessage (err, true);
    else { selectStep (0); showMessage ({}, false); }
}

bool RiffleEditor::keyPressed (const juce::KeyPress& k)
{
    if (k.getTextCharacter() == 's') { proc.engine.shuffle(); return true; }
    if (k == juce::KeyPress::leftKey) { selectStep (juce::jmax (0, selected - 1)); return true; }
    if (k == juce::KeyPress::rightKey)
    {
        auto s = proc.engine.snapshot();
        selectStep (juce::jmin (s ? s->pattern.length() - 1 : 15, selected + 1));
        return true;
    }
    if (k.getTextCharacter() == 'l')
    {
        const int st = selected;
        proc.engine.editPattern ([st] (Pattern& p, const std::vector<Slice>&) { p.toggleLock (st); });
        return true;
    }
    return false;
}

#include "Toolbar.h"

namespace
{
juce::File presetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Riffle").getChildFile ("Presets");
    d.createDirectory();
    return d;
}
}

Toolbar::Toolbar (UiHost& h) : host (h)
{
    for (auto* b : { &load, &pitchMode, &save, &open }) addAndMakeVisible (*b);
    for (auto* c : { &mode, &division, &bars }) addAndMakeVisible (*c);
    addAndMakeVisible (sensitivity);

    mode.addItemList ({ "Transient", "Grid", "Fixed" }, 1);
    mode.setTooltip ("How the loop is sliced");
    bars.addItemList ({ "Auto bars", "1 bar", "2 bars", "4 bars", "8 bars" }, 1);
    bars.setTooltip ("Loop length in bars (Auto guesses from Ableton's tempo)");
    steps.addItemList ({ "8 steps", "16 steps", "32 steps" }, 1);
    stepSize.addItemList ({ "1/8", "1/16", "1/32" }, 1);
    stepSize.setTooltip ("Step size");
    sensitivity.setSliderStyle (juce::Slider::LinearHorizontal);
    sensitivity.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    sensitivity.setRange (0, 1, 0.01);
    sensitivity.setColour (juce::Slider::trackColourId, col (rcol::accent));
    sensitivity.setTooltip ("Transient sensitivity: higher finds more slices");
    sensitivity.setPopupDisplayEnabled (true, false, nullptr);

    shuffle.setColour (juce::TextButton::buttonColourId, col (rcol::shuffle));
    shuffle.setColour (juce::TextButton::textColourOffId, col (rcol::shuffleText));
    shuffle.setTooltip ("New groove for every unlocked step");
    shuffle.setButtonText ("SHUFFLE");
    pitchMode.setTooltip ("Keep length: pitch changes without changing speed. Classic: like an old sampler.");
    seq.setTooltip ("Play the sequence when Ableton is playing");
    seq.setClickingTogglesState (true);
    undo.setTooltip ("Undo the last shuffle");

    mode.onChange = division.onChange = bars.onChange = [this] { if (! updating) pushSliceSettings(); };
    sensitivity.onDragEnd = [this] { pushSliceSettings(); };
    steps.onChange = [this] {
        if (updating) return;
        const int n = steps.getSelectedId() == 1 ? 8 : steps.getSelectedId() == 3 ? 32 : 16;
        host.engine().editPattern ([n] (Pattern& p, const std::vector<Slice>&) { p.setLength (n); });
        if (host.selectedStep() >= n) host.selectStep (0);
    };
    stepSize.onChange = [this] {
        if (updating) return;
        const int id = stepSize.getSelectedId();
        host.engine().setStepDiv (id == 1 ? StepDiv::Eighth : id == 3 ? StepDiv::ThirtySecond : StepDiv::Sixteenth);
    };
    shuffle.onClick = [this] { host.engine().shuffle(); };
    undo.onClick = [this] { if (! host.engine().undoShuffle()) setMessage ("Nothing to undo.", false); };
    seq.onClick = [this] { host.engine().setSeqOn (seq.getToggleState()); };
    pitchMode.onClick = [this] {
        auto s = host.engine().snapshot();
        host.engine().setPitchMode (s && s->pitchMode == PitchMode::KeepLength ? PitchMode::Classic : PitchMode::KeepLength);
    };
    load.onClick = [this] { chooseLoop(); };
    save.onClick = [this] { savePreset(); };
    open.onClick = [this] { loadPreset(); };
    save.setTooltip ("Save a .riffle preset (the loop is saved inside it)");
    open.setTooltip ("Open a .riffle preset");
    refresh();
}

void Toolbar::refresh()
{
    const juce::ScopedValueSetter<bool> u (updating, true);
    auto& e = host.engine();
    const auto s = e.sliceSettings();
    mode.setSelectedId ((int) s.mode + 1, juce::dontSendNotification);
    division.clear (juce::dontSendNotification);
    if (s.mode == SliceMode::Fixed)
    {
        division.addItemList ({ "4 slices", "8 slices", "16 slices", "32 slices" }, 1);
        division.setSelectedId (s.fixedCount <= 4 ? 1 : s.fixedCount <= 8 ? 2 : s.fixedCount <= 16 ? 3 : 4, juce::dontSendNotification);
    }
    else
    {
        division.addItemList ({ "1/4", "1/8", "1/16", "1/32" }, 1);
        const int g = (int) s.grid;
        division.setSelectedId (g == 4 ? 1 : g == 8 ? 2 : g == 16 ? 3 : 4, juce::dontSendNotification);
    }
    division.setTooltip (s.mode == SliceMode::Fixed ? "Number of slices" : "Grid size");
    division.setVisible (s.mode != SliceMode::Transient);
    sensitivity.setVisible (s.mode == SliceMode::Transient);
    sensitivity.setValue (s.sensitivity, juce::dontSendNotification);
    bars.setSelectedId (e.barsAuto() ? 1 : (s.bars == 1 ? 2 : s.bars == 2 ? 3 : s.bars == 4 ? 4 : 5), juce::dontSendNotification);
    bars.setVisible (s.mode == SliceMode::Grid);
    if (auto snap = e.snapshot())
    {
        const int n = snap->pattern.length();
        steps.setSelectedId (n == 8 ? 1 : n == 32 ? 3 : 2, juce::dontSendNotification);
        stepSize.setSelectedId (snap->div == StepDiv::Eighth ? 1 : snap->div == StepDiv::ThirtySecond ? 3 : 2, juce::dontSendNotification);
        pitchMode.setButtonText (snap->pitchMode == PitchMode::KeepLength ? "Pitch: keep length" : "Pitch: classic");
        seq.setToggleState (snap->seqOn, juce::dontSendNotification);
        seq.setButtonText (snap->seqOn ? "Seq on" : "Seq off");
    }
    load.setButtonText (e.loopName().isEmpty() ? "Load loop" : e.loopName());
    resized();
}

void Toolbar::pushSliceSettings()
{
    SliceSettings s = host.engine().sliceSettings();
    s.mode = (SliceMode) juce::jlimit (0, 2, mode.getSelectedId() - 1);
    s.sensitivity = (float) sensitivity.getValue();
    const int d = division.getSelectedId();
    if (s.mode == SliceMode::Fixed && d > 0) s.fixedCount = d == 1 ? 4 : d == 2 ? 8 : d == 3 ? 16 : 32;
    if (s.mode != SliceMode::Fixed && d > 0) s.grid = d == 1 ? GridDiv::Quarter : d == 2 ? GridDiv::Eighth : d == 3 ? GridDiv::Sixteenth : GridDiv::ThirtySecond;
    const int b = bars.getSelectedId();
    if (b > 1) s.bars = b == 2 ? 1 : b == 3 ? 2 : b == 4 ? 4 : 8;
    host.engine().setSliceSettings (s, b <= 1);
}

void Toolbar::chooseLoop()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a loop", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f == juce::File()) return;
        const auto err = host.engine().loadLoop (f);
        if (err.isNotEmpty()) host.showMessage (err, true);
        else { host.selectStep (0); host.showMessage ({}, false); }
    });
}

void Toolbar::savePreset()
{
    if (host.engine().loopName().isEmpty()) { host.showMessage ("Load a loop before saving a preset.", true); return; }
    chooser = std::make_unique<juce::FileChooser> ("Save preset", presetDir().getChildFile (host.engine().loopName() + ".riffle"), "*.riffle");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc) {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension ("riffle");
        if (saveRiffleFile (host.processor().fullState(), f)) host.showMessage ("Saved " + f.getFileName(), false);
        else host.showMessage ("Couldn't save to that location.", true);
    });
}

void Toolbar::loadPreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Open preset", presetDir(), "*.riffle");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f == juce::File()) return;
        juce::String err;
        if (auto s = loadRiffleFile (f, err)) { host.processor().applyState (*s); host.selectStep (0); host.showMessage ({}, false); }
        else host.showMessage (err, true);
    });
}

void Toolbar::paint (juce::Graphics& g)
{
    // Wordmark: "Riff" in white, "le" in the accent, like BassGen.
    const juce::Font f (juce::FontOptions (21.0f).withStyle ("Bold").withKerningFactor (-0.02f));
    g.setFont (f);
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, "Riff", 0, 0);
    const float riffW = ga.getBoundingBox (0, -1, true).getWidth();
    g.setColour (col (rcol::text));
    g.drawText ("Riff", logoArea, juce::Justification::centredLeft);
    g.setColour (col (rcol::accent));
    g.drawText ("le", logoArea.withTrimmedLeft ((int) std::ceil (riffW) + 1), juce::Justification::centredLeft);
    if (message.isNotEmpty())
    {
        g.setColour (col (messageIsError ? rcol::error : rcol::label));
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (message, messageArea, juce::Justification::centredRight, 1);
    }
}

void Toolbar::resized()
{
    auto r = getLocalBounds().reduced (0, 6);
    logoArea = r.removeFromLeft (70);
    auto put = [&r] (juce::Component& c, int w) { if (c.isVisible()) { c.setBounds (r.removeFromLeft (w)); r.removeFromLeft (6); } };
    put (load, 150);
    put (mode, 100);
    put (sensitivity, 110);
    put (division, 92);
    put (bars, 84);
    open.setBounds (r.removeFromRight (56)); r.removeFromRight (4);
    save.setBounds (r.removeFromRight (56)); r.removeFromRight (10);
    pitchMode.setBounds (r.removeFromRight (132)); r.removeFromRight (10);
    messageArea = r;
}

void Toolbar::layoutSequenceRow (juce::Rectangle<int> r)
{
    steps.setBounds (r.removeFromLeft (92)); r.removeFromLeft (6);
    stepSize.setBounds (r.removeFromLeft (66)); r.removeFromLeft (6);
    seq.setBounds (r.removeFromLeft (70));
    shuffle.setBounds (r.removeFromRight (110)); r.removeFromRight (6);
    undo.setBounds (r.removeFromRight (56));
}

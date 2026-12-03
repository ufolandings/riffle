#include "StepStrip.h"

StepStrip::StepStrip (UiHost& h) : host (h)
{
    setTooltip ("Click to select. Click again to lock. Right-click to clear. Drag to swap.");
}

juce::Rectangle<float> StepStrip::cell (int i, int n) const
{
    const float gap = n > 16 ? 3.0f : 4.0f;
    const float w = ((float) getWidth() - gap * (float) (n - 1)) / (float) n;
    return { (float) i * (w + gap), 0.0f, w, (float) getHeight() };
}

int StepStrip::stepAt (juce::Point<int> p) const
{
    auto s = const_cast<UiHost&> (host).engine().snapshot();
    const int n = s ? s->pattern.length() : 16;
    for (int i = 0; i < n; ++i)
        if (cell (i, n).expanded (2, 0).contains (p.toFloat())) return i;
    return -1;
}

void StepStrip::paint (juce::Graphics& g)
{
    auto s = host.engine().snapshot();
    if (! s) return;
    const int n = s->pattern.length(), ns = (int) s->slices.size();
    const int sel = host.selectedStep();
    for (int i = 0; i < n; ++i)
    {
        auto r = cell (i, n);
        const auto& st = s->pattern.at (i);
        g.setColour (col (i == hover ? rcol::controlBorder : (i % 4 == 0 ? rcol::chip : rcol::control)));
        g.fillRoundedRectangle (r, 6);
        g.setColour (col (rcol::controlBorder));
        g.drawRoundedRectangle (r.reduced (0.5f), 6, 1.0f);
        const int si = Pattern::sliceIndexFor (st.pos, s->slices);
        if (si >= 0)
        {
            g.setColour (sliceColour (si, ns));
            auto bar = r.reduced (4).withHeight (r.getHeight() * 0.48f).withY (r.getY() + 4);
            g.fillRoundedRectangle (bar, 3);
            g.setColour (col (rcol::accentText));
            g.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
            if (bar.getWidth() > 14) g.drawText (juce::String (si + 1), bar, juce::Justification::centred);
        }
        if (si >= 0 && st.edit.ratchet > 1)
        {
            g.setColour (col (rcol::window).withAlpha (0.7f));
            for (int k = 1; k < st.edit.ratchet; ++k)
                g.fillRect (r.getX() + 3 + (r.getWidth() - 6) * (float) k / (float) st.edit.ratchet, r.getY() + 4, 1.5f, r.getHeight() * 0.5f);
        }
        auto label = r.removeFromBottom (r.getHeight() * 0.38f);
        if (st.locked)
        {
            g.setColour (col (rcol::lock));
            auto lk = label.withSizeKeepingCentre (9, 8).translated (0, 1);
            g.fillRoundedRectangle (lk, 1.5f);
            juce::Path shackle;
            shackle.addCentredArc (lk.getCentreX(), lk.getY(), 3, 3.5f, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
            g.strokePath (shackle, juce::PathStrokeType (1.3f));
        }
        else
        {
            g.setColour (col (rcol::label));
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String (i + 1), label, juce::Justification::centred);
        }
        auto full = cell (i, n);
        if (i == playing) { g.setColour (juce::Colours::white.withAlpha (0.16f)); g.fillRoundedRectangle (full, 6); }
        if (i == sel) { g.setColour (col (rcol::accent)); g.drawRoundedRectangle (full.reduced (0.75f), 6, 1.8f); }
    }
}

void StepStrip::mouseDown (const juce::MouseEvent& e)
{
    pressed = stepAt (e.getPosition());
    dragging = false;
    if (pressed < 0) return;
    if (e.mods.isPopupMenu())
    {
        const int st = pressed;
        host.engine().editPattern ([st] (Pattern& p, const std::vector<Slice>&) { p.clear (st); });
        pressed = -1;
        return;
    }
    wasSelected = pressed == host.selectedStep();
    host.selectStep (pressed);
    auto s = host.engine().snapshot();
    if (s && s->pattern.valid (pressed))
        if (int si = Pattern::sliceIndexFor (s->pattern.at (pressed).pos, s->slices); si >= 0) host.engine().audition (si);
}

void StepStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || pressed < 0 || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this)) c->startDragging (stepDragId (pressed), this);
}

void StepStrip::mouseUp (const juce::MouseEvent&)
{
    if (! dragging && pressed >= 0 && wasSelected)
    {
        const int st = pressed;
        host.engine().editPattern ([st] (Pattern& p, const std::vector<Slice>&) { p.toggleLock (st); });
    }
    pressed = -1;
}

bool StepStrip::isInterestedInDragSource (const SourceDetails& d)
{
    const auto id = d.description.toString();
    return id.startsWith ("slice:") || id.startsWith ("step:");
}

void StepStrip::itemDragMove (const SourceDetails& d)
{
    const int h = stepAt (d.localPosition);
    if (h != hover) { hover = h; repaint(); }
}

void StepStrip::itemDropped (const SourceDetails& d)
{
    const int target = stepAt (d.localPosition);
    hover = -1;
    if (target < 0) { repaint(); return; }
    const auto id = d.description.toString();
    const int v = id.fromFirstOccurrenceOf (":", false, false).getIntValue();
    if (id.startsWith ("step:"))
        host.engine().editPattern ([=] (Pattern& p, const std::vector<Slice>&) { p.swap (v, target); });
    else
        host.engine().editPattern ([=] (Pattern& p, const std::vector<Slice>& sl) {
            if (v >= 0 && v < (int) sl.size()) p.place (target, sl[(size_t) v].start);
        });
    host.selectStep (target);
}

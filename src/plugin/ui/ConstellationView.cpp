#include "ConstellationView.h"

ConstellationView::ConstellationView (UiHost& h) : host (h)
{
    setTooltip ("Each dot is a slice: left = darker, right = brighter, higher = more bass, bigger = louder. Click to hear, drag onto a step.");
}

juce::Point<float> ConstellationView::centreOf (const SliceFeatures& f) const
{
    auto a = plotArea();
    return { a.getX() + f.mapX * a.getWidth(), a.getBottom() - f.mapY * a.getHeight() };
}

int ConstellationView::dotAt (juce::Point<float> p) const
{
    const auto& feats = const_cast<UiHost&> (host).engine().features();
    int best = -1;
    float bestD = 1e9f;
    for (int i = 0; i < (int) feats.size(); ++i)
    {
        const float d = centreOf (feats[(size_t) i]).getDistanceFrom (p);
        if (d <= radius (feats[(size_t) i]) + 4 && d < bestD) { best = i; bestD = d; }
    }
    return best;
}

void ConstellationView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col (rcol::panel));
    g.fillRoundedRectangle (b, 8);
    g.setColour (col (rcol::panelBorder));
    g.drawRoundedRectangle (b.reduced (0.5f), 8, 0.8f);
    g.setColour (col (rcol::label));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Constellation", b.reduced (10, 6).removeFromTop (14), juce::Justification::topLeft);
    g.drawText ("darker", b.reduced (10, 6).removeFromBottom (14), juce::Justification::bottomLeft);
    g.drawText ("brighter", b.reduced (10, 6).removeFromBottom (14), juce::Justification::bottomRight);

    auto a = plotArea();
    g.setColour (col (rcol::panelBorder));
    for (int i = 1; i < 4; ++i) g.drawVerticalLine ((int) (a.getX() + a.getWidth() * (float) i / 4.0f), a.getY(), a.getBottom());

    const auto& feats = host.engine().features();
    const int n = (int) feats.size(), sel = host.selectedSlice();
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < n; ++i)
        {
            const bool hi = (i == sel || i == hover);
            if ((pass == 1) != hi) continue; // highlighted dots on top
            const auto& f = feats[(size_t) i];
            const auto c = centreOf (f);
            const float r = radius (f);
            g.setColour (sliceColour (i, n).withAlpha (hi ? 1.0f : 0.72f));
            g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
            if (i == sel) { g.setColour (juce::Colours::white); g.drawEllipse (c.x - r - 4, c.y - r - 4, r * 2 + 8, r * 2 + 8, 1.5f); }
        }
}

void ConstellationView::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    pressed = dotAt (e.position);
    if (pressed >= 0) host.engine().audition (pressed);
}

void ConstellationView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || pressed < 0 || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this)) c->startDragging (sliceDragId (pressed), this);
}

void ConstellationView::mouseMove (const juce::MouseEvent& e)
{
    const int h = dotAt (e.position);
    if (h != hover) { hover = h; repaint(); }
}

void ConstellationView::mouseExit (const juce::MouseEvent&)
{
    if (hover >= 0) { hover = -1; repaint(); }
}

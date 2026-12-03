#include "WaveformView.h"

WaveformView::WaveformView (UiHost& h) : host (h)
{
    setTooltip ("Click a slice to hear it. Shift-click to split. Drag a slice onto a step.");
}

void WaveformView::rebuildPeaks()
{
    auto s = host.engine().snapshot();
    peaks.clear();
    peaksFor = s ? s->loop.get() : nullptr;
    loopLen = s && s->loop ? s->loop->getNumSamples() : 0;
    if (! s || ! s->loop || getWidth() <= 0) return;
    const auto& a = *s->loop;
    const int w = getWidth();
    peaks.resize ((size_t) w);
    for (int x = 0; x < w; ++x)
    {
        const int i0 = (int) ((int64_t) x * loopLen / w), i1 = juce::jmax (i0 + 1, (int) ((int64_t) (x + 1) * loopLen / w));
        float lo = 0, hi = 0;
        for (int c = 0; c < a.getNumChannels(); ++c)
        {
            auto r = juce::FloatVectorOperations::findMinAndMax (a.getReadPointer (c, i0), i1 - i0);
            lo = juce::jmin (lo, r.getStart()); hi = juce::jmax (hi, r.getEnd());
        }
        peaks[(size_t) x] = { lo, hi };
    }
}

int64_t WaveformView::sampleAt (int x) const
{
    return getWidth() > 0 ? juce::jlimit<int64_t> (0, juce::jmax<int64_t> (0, loopLen - 1), (int64_t) x * loopLen / getWidth()) : 0;
}

int WaveformView::sliceAt (int x) const
{
    auto s = const_cast<UiHost&> (host).engine().snapshot();
    return s ? Pattern::sliceIndexFor (sampleAt (x), s->slices) : -1;
}

void WaveformView::paint (juce::Graphics& g)
{
    auto s = host.engine().snapshot();
    if (! s || s->loop.get() != peaksFor || (int) peaks.size() != getWidth()) rebuildPeaks();
    drawPanel (g, getLocalBounds().toFloat(), juce::Colour (0xff0f0f15));
    // Piano-roll style grid: faint horizontal lines like BassGen's note lanes.
    g.setColour (juce::Colour (0xff16161f));
    for (int y = 10; y < getHeight(); y += 10) g.drawHorizontalLine (y, 1.0f, (float) getWidth() - 1);
    if (! s || ! s->loop)
    {
        g.setColour (col (rcol::label));
        g.setFont (juce::FontOptions (14.0f));
        g.drawText ("Drop a loop here (WAV, AIFF, FLAC or MP3)", getLocalBounds(), juce::Justification::centred);
        return;
    }
    const float mid = (float) getHeight() / 2.0f, amp = (float) getHeight() * 0.44f;
    const int n = (int) s->slices.size();
    const int sel = host.selectedSlice();
    for (int x = 0; x < (int) peaks.size(); ++x)
    {
        const int si = Pattern::sliceIndexFor (sampleAt (x), s->slices);
        g.setColour (sliceColour (si, n).withAlpha (sel < 0 || si == sel ? 1.0f : 0.5f));
        const auto [lo, hi] = peaks[(size_t) x];
        g.fillRect ((float) x, mid - hi * amp, 1.0f, juce::jmax (1.0f, (hi - lo) * amp));
    }
    for (int i = 0; i < n; ++i)
    {
        const float x = (float) ((double) s->slices[(size_t) i].start / (double) loopLen * getWidth());
        g.setColour (col (rcol::text).withAlpha (0.35f));
        g.fillRect (x, 0.0f, 1.0f, (float) getHeight());
        // Numbered slice tab at the top, in the slice's colour.
        const float next = i + 1 < n ? (float) ((double) s->slices[(size_t) i + 1].start / (double) loopLen * getWidth()) : (float) getWidth();
        if (next - x >= 16)
        {
            auto tab = juce::Rectangle<float> (x + 2, 3, juce::jmin (22.0f, next - x - 4), 13);
            g.setColour (sliceColour (i, n).withAlpha (i == sel ? 1.0f : 0.85f));
            g.fillRoundedRectangle (tab, 3);
            g.setColour (col (rcol::accentText));
            g.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
            g.drawText (juce::String (i + 1), tab, juce::Justification::centred);
        }
    }
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    dragStarted = false;
    pressedSlice = sliceAt (e.x);
    if (pressedSlice < 0) return;
    if (e.mods.isShiftDown())
    {
        host.engine().splitSlice (pressedSlice, sampleAt (e.x));
        return;
    }
    host.engine().audition (pressedSlice);
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || pressedSlice < 0 || e.getDistanceFromDragStart() < 6) return;
    dragStarted = true;
    if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this))
        c->startDragging (sliceDragId (pressedSlice), this);
}

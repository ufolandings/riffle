#include "State.h"
#include "LoopAnalysis.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace
{
juce::String slicesToString (const std::vector<Slice>& s)
{
    juce::StringArray a;
    for (auto& x : s) a.add (juce::String (x.start) + ":" + juce::String (x.end));
    return a.joinIntoString (",");
}

std::vector<Slice> slicesFromString (const juce::String& str)
{
    std::vector<Slice> out;
    for (auto& t : juce::StringArray::fromTokens (str, ",", ""))
        if (t.contains (":")) out.push_back ({ t.upToFirstOccurrenceOf (":", false, false).getLargeIntValue(),
                                               t.fromFirstOccurrenceOf (":", false, false).getLargeIntValue() });
    return out;
}

void addEntry (juce::ZipFile::Builder& zip, const juce::String& name, juce::MemoryBlock data)
{
    zip.addEntry (new juce::MemoryInputStream (std::move (data)), 9, name, juce::Time::getCurrentTime());
}
} // namespace

juce::MemoryBlock writeState (const RiffleState& s, int version)
{
    juce::ValueTree t ("RIFFLE");
    t.setProperty ("version", version, nullptr);
    t.setProperty ("loopRate", s.loopRate, nullptr);
    t.setProperty ("loopName", s.loopName, nullptr);
    t.setProperty ("sliceMode", (int) s.slice.mode, nullptr);
    t.setProperty ("sensitivity", s.slice.sensitivity, nullptr);
    t.setProperty ("grid", (int) s.slice.grid, nullptr);
    t.setProperty ("fixedCount", s.slice.fixedCount, nullptr);
    t.setProperty ("bars", s.slice.bars, nullptr);
    t.setProperty ("barsAuto", s.barsAuto, nullptr);
    t.setProperty ("slices", slicesToString (s.slices), nullptr);
    t.setProperty ("div", (int) s.div, nullptr);
    t.setProperty ("pitchMode", (int) s.pitchMode, nullptr);
    t.setProperty ("seqOn", s.seqOn, nullptr);
    juce::ValueTree steps ("STEPS");
    for (auto& st : s.pattern.steps)
    {
        juce::ValueTree v ("S");
        v.setProperty ("pos", (juce::int64) st.pos, nullptr); v.setProperty ("lock", st.locked, nullptr);
        v.setProperty ("pitch", st.edit.pitch, nullptr); v.setProperty ("rat", st.edit.ratchet, nullptr);
        v.setProperty ("fi", st.edit.fadeIn, nullptr); v.setProperty ("fo", st.edit.fadeOut, nullptr);
        v.setProperty ("rev", st.edit.reverse, nullptr); v.setProperty ("gain", st.edit.gain, nullptr);
        v.setProperty ("sa", st.edit.sendA, nullptr); v.setProperty ("sb", st.edit.sendB, nullptr);
        steps.appendChild (v, nullptr);
    }
    t.appendChild (steps, nullptr);
    if (s.params.isValid()) t.appendChild (s.params.createCopy(), nullptr);

    juce::ZipFile::Builder zip;
    juce::MemoryBlock xml;
    { juce::MemoryOutputStream o (xml, false); o << t.toXmlString(); }
    addEntry (zip, "state.xml", std::move (xml));
    if (s.loop != nullptr && s.loop->getNumSamples() > 0)
    {
        juce::MemoryBlock audio;
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (new juce::MemoryOutputStream (audio, false),
                s.loopRate, (unsigned) s.loop->getNumChannels(), 24, {}, 0));
            if (w != nullptr) w->writeFromAudioSampleBuffer (*s.loop, 0, s.loop->getNumSamples());
        }
        addEntry (zip, "loop.flac", std::move (audio));
    }
    juce::MemoryBlock out;
    { juce::MemoryOutputStream o (out, false); zip.writeToStream (o, nullptr); }
    return out;
}

std::optional<RiffleState> readState (const void* data, size_t size, juce::String& error)
{
    error = "This Riffle data is damaged and couldn't be loaded.";
    if (data == nullptr || size < 22) return std::nullopt;
    juce::MemoryInputStream in (data, size, false);
    juce::ZipFile zip (in);
    const auto* xmlEntry = zip.getEntry ("state.xml");
    if (xmlEntry == nullptr) return std::nullopt;
    std::unique_ptr<juce::InputStream> xs (zip.createStreamForEntry (*xmlEntry));
    if (xs == nullptr) return std::nullopt;
    auto t = juce::ValueTree::fromXml (xs->readEntireStreamAsString());
    if (! t.hasType ("RIFFLE")) return std::nullopt;
    if ((int) t.getProperty ("version", 0) > kStateVersion)
    {
        error = "This was made with a newer Riffle. Update Riffle to open it.";
        return std::nullopt;
    }

    RiffleState s;
    s.loopRate = juce::jlimit (8000.0, 768000.0, (double) t.getProperty ("loopRate", 44100.0));
    s.loopName = t.getProperty ("loopName").toString();
    s.slice.mode = (SliceMode) juce::jlimit (0, 2, (int) t.getProperty ("sliceMode", 0));
    s.slice.sensitivity = juce::jlimit (0.0f, 1.0f, (float) t.getProperty ("sensitivity", 0.5f));
    const int g = (int) t.getProperty ("grid", 16);
    s.slice.grid = (g == 4 || g == 8 || g == 16 || g == 32) ? (GridDiv) g : GridDiv::Sixteenth;
    s.slice.fixedCount = juce::jlimit (1, kMaxSlices, (int) t.getProperty ("fixedCount", 16));
    s.slice.bars = juce::jlimit (1, 8, (int) t.getProperty ("bars", 1));
    s.barsAuto = (bool) t.getProperty ("barsAuto", true);
    const int d = (int) t.getProperty ("div", 4);
    s.div = (d == 2 || d == 4 || d == 8) ? (StepDiv) d : StepDiv::Sixteenth;
    s.pitchMode = (PitchMode) juce::jlimit (0, 1, (int) t.getProperty ("pitchMode", 0));
    s.seqOn = (bool) t.getProperty ("seqOn", true);
    s.params = t.getChildWithName ("PARAMS").createCopy();

    if (const auto* a = zip.getEntry ("loop.flac"))
    {
        std::unique_ptr<juce::InputStream> as (zip.createStreamForEntry (*a));
        juce::FlacAudioFormat flac;
        std::unique_ptr<juce::AudioFormatReader> r (as != nullptr ? flac.createReaderFor (as.release(), true) : nullptr);
        if (r == nullptr || r->lengthInSamples <= 0 || r->numChannels < 1 || r->numChannels > 2
            || (double) r->lengthInSamples > (kMaxLoopSeconds + 0.01) * s.loopRate) return std::nullopt;
        auto buf = std::make_shared<juce::AudioBuffer<float>> ((int) r->numChannels, (int) r->lengthInSamples);
        r->read (buf.get(), 0, buf->getNumSamples(), 0, true, true);
        s.loop = buf;
    }

    const int64_t len = s.loop ? s.loop->getNumSamples() : 0;
    for (auto sl : slicesFromString (t.getProperty ("slices").toString()))
    {
        sl.start = juce::jlimit<int64_t> (0, len, sl.start);
        sl.end = juce::jlimit<int64_t> (0, len, sl.end);
        if (sl.end > sl.start && (int) s.slices.size() < kMaxSlices) s.slices.push_back (sl);
    }

    std::vector<Step> steps;
    for (auto v : t.getChildWithName ("STEPS"))
    {
        Step st;
        st.pos = (juce::int64) v.getProperty ("pos", -1);
        if (st.pos >= len) st.pos = -1;
        st.locked = v.getProperty ("lock", false);
        st.edit.pitch = juce::jlimit (-24, 24, (int) v.getProperty ("pitch", 0));
        st.edit.ratchet = juce::jlimit (1, 4, (int) v.getProperty ("rat", 1));
        st.edit.fadeIn = juce::jlimit (0.0f, 1.0f, (float) v.getProperty ("fi", 0.0f));
        st.edit.fadeOut = juce::jlimit (0.0f, 1.0f, (float) v.getProperty ("fo", 0.0f));
        st.edit.reverse = v.getProperty ("rev", false);
        st.edit.gain = juce::jlimit (0.0f, 2.0f, (float) v.getProperty ("gain", 1.0f));
        st.edit.sendA = juce::jlimit (0.0f, 1.0f, (float) v.getProperty ("sa", 0.0f));
        st.edit.sendB = juce::jlimit (0.0f, 1.0f, (float) v.getProperty ("sb", 0.0f));
        steps.push_back (st);
    }
    const int n = (int) steps.size();
    if (n == 8 || n == 16 || n == 32) s.pattern.steps = steps;

    error.clear();
    return s;
}

bool saveRiffleFile (const RiffleState& s, const juce::File& f)
{
    auto mb = writeState (s);
    return f.replaceWithData (mb.getData(), mb.getSize());
}

std::optional<RiffleState> loadRiffleFile (const juce::File& f, juce::String& error)
{
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb)) { error = "Couldn't open that preset file."; return std::nullopt; }
    return readState (mb.getData(), mb.getSize(), error);
}

#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const juce::StringArray delayChoices { "1/16", "1/8", "1/8 dotted", "1/4", "1/2" };
const float delayBeats[] { 0.25f, 0.5f, 0.75f, 1.0f, 2.0f };
}

juce::AudioProcessorValueTreeState::ParameterLayout RiffleProcessor::createLayout()
{
    using namespace juce;
    using P = AudioParameterFloat;
    auto pct = [] (const char* id, const char* name, float def) {
        return std::make_unique<P> (ParameterID { id, 1 }, name, NormalisableRange<float> (0, 100, 1), def,
                                    AudioParameterFloatAttributes().withLabel ("%"));
    };
    auto unit = [] (const char* id, const char* name, float lo, float hi, float def) {
        return std::make_unique<P> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi), def);
    };
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (pct ("chance", "Chance", 100), pct ("nudge", "Nudge", 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "randPitch", 1 }, "Random Pitch", 0, 12, 0, AudioParameterIntAttributes().withLabel ("st")));
    l.add (pct ("tighten", "Tighten", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "filterType", 1 }, "Filter Type", StringArray { "Low-pass", "Band-pass", "High-pass" }, 0));
    l.add (std::make_unique<P> (ParameterID { "cutoff", 1 }, "Cutoff", NormalisableRange<float> (20, 20000, 0, 0.25f), 2000,
                                AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (unit ("reso", "Resonance", 0, 1, 0.2f), unit ("drive", "Drive", 0, 1, 0), unit ("returnA", "FX A Return", 0, 1, 0.8f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "delayDiv", 1 }, "Delay Time", delayChoices, 1));
    l.add (unit ("feedback", "Feedback", 0, 0.95f, 0.35f), unit ("delayMix", "Delay Mix", 0, 1, 0.5f),
           unit ("revSize", "Reverb Size", 0, 1, 0.5f), unit ("revMix", "Reverb Mix", 0, 1, 0.3f),
           unit ("returnB", "FX B Return", 0, 1, 0.8f));
    l.add (std::make_unique<P> (ParameterID { "outGain", 1 }, "Output", NormalisableRange<float> (-24, 6, 0.1f), 0,
                                AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

RiffleProcessor::RiffleProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "PARAMS", createLayout())
{
    auto p = [this] (const char* id) { return params.getRawParameterValue (id); };
    chance = p ("chance"); nudge = p ("nudge"); randPitch = p ("randPitch"); tighten = p ("tighten");
    filterType = p ("filterType"); cutoff = p ("cutoff"); reso = p ("reso"); drive = p ("drive"); returnA = p ("returnA");
    delayDiv = p ("delayDiv"); feedback = p ("feedback"); delayMix = p ("delayMix"); revSize = p ("revSize");
    revMix = p ("revMix"); returnB = p ("returnB"); outGain = p ("outGain");
}

bool RiffleProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void RiffleProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

FxParams RiffleProcessor::currentFx() const
{
    FxParams f;
    f.filterType = (int) filterType->load();
    f.cutoffHz = cutoff->load(); f.resonance = reso->load(); f.drive = drive->load(); f.returnA = returnA->load();
    f.delayDiv = delayBeats[juce::jlimit (0, 4, (int) delayDiv->load())];
    f.feedback = feedback->load(); f.delayMix = delayMix->load(); f.reverbSize = revSize->load();
    f.reverbMix = revMix->load(); f.returnB = returnB->load();
    return f;
}

Feel RiffleProcessor::currentFeel() const
{
    Feel feel;
    feel.chance = chance->load() / 100.0f;
    feel.nudge = nudge->load() / 100.0f;
    feel.randomPitch = (int) randPitch->load();
    feel.tighten = tighten->load() / 100.0f;
    return feel;
}

void RiffleProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    HostPosition host;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            host.playing = pos->getIsPlaying();
            host.ppq = pos->getPpqPosition().orFallback (0.0);
            host.bpm = pos->getBpm().orFallback (120.0);
            host.looping = pos->getIsLooping();
            if (auto lp = pos->getLoopPoints()) { host.loopStart = lp->ppqStart; host.loopEnd = lp->ppqEnd; }
        }
    engine.setFeel (currentFeel());
    engine.process (host, midi, buffer, currentFx(), outGain->load());
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
}

RiffleState RiffleProcessor::fullState() const
{
    auto s = engine.getState();
    s.params = const_cast<juce::AudioProcessorValueTreeState&> (params).copyState();
    return s;
}

void RiffleProcessor::applyState (const RiffleState& s)
{
    if (s.params.isValid() && s.params.hasType (params.state.getType())) params.replaceState (s.params);
    engine.setState (s);
}

void RiffleProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    dest = writeState (fullState());
}

void RiffleProcessor::setStateInformation (const void* data, int size)
{
    juce::String err;
    if (auto s = readState (data, (size_t) juce::jmax (0, size), err)) applyState (*s);
    else lastStateError = err;
}

juce::AudioProcessorEditor* RiffleProcessor::createEditor() { return new RiffleEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RiffleProcessor(); }

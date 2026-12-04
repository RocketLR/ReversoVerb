#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
struct Preset { const char* name; std::vector<std::pair<juce::String, float>> values; };

// Values not listed fall back to parameter defaults.
const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        { "Init", {} },
        { "Classic Reverse Swell", { { ids::swBlend, 100 }, { ids::swLen, 500 }, { ids::swCurve, 2.5f }, { ids::revMix, 0 }, { ids::mix, 40 } } },
        { "Backwards Echo Room",   { { ids::route, 1 }, { ids::revMix, 70 }, { ids::revSync, 6 }, { ids::revFb, 35 }, { ids::revSwell, 70 },
                                     { ids::size, 60 }, { ids::decay, 4 }, { ids::mix, 40 } } },
        { "Reversed Tail",         { { ids::route, 2 }, { ids::revMix, 80 }, { ids::revLen, 600 }, { ids::revXf, 25 }, { ids::revSwell, 80 },
                                     { ids::decay, 3 }, { ids::mix, 45 } } },
        { "Forward + Back Stereo", { { ids::route, 0 }, { ids::revMix, 45 }, { ids::revLen, 350 }, { ids::revFb, 40 }, { ids::revOff, 50 },
                                     { ids::duck, 40 } } },
        { "Ambient Pad",           { { ids::route, 2 }, { ids::revMix, 80 }, { ids::revSync, 8 }, { ids::revXf, 25 }, { ids::revSwell, 80 },
                                     { ids::decay, 8 }, { ids::modDepth, 60 }, { ids::mix, 50 } } },
        { "Swelling Hall",         { { ids::swBlend, 50 }, { ids::swLen, 400 }, { ids::decay, 6 }, { ids::size, 80 }, { ids::revMix, 0 } } },
    };
    return p;
}
} // namespace

ReversoVerbProcessor::ReversoVerbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ReversoVerb", createLayout()),
      cache (apvts)
{
}

bool ReversoVerbProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo()) return false;
    const auto in = l.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void ReversoVerbProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    engine.setParams (cache.read(), 120.0);
}

template <typename T>
void ReversoVerbProcessor::process (juce::AudioBuffer<T>& buffer)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (getTotalNumInputChannels() == 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) bpm = *b;

    engine.setParams (cache.read(), bpm);
    engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
}

void ReversoVerbProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)  { process (b); }
void ReversoVerbProcessor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer&) { process (b); }

juce::AudioProcessorEditor* ReversoVerbProcessor::createEditor() { return new ReversoVerbEditor (*this); }

int ReversoVerbProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String ReversoVerbProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}

void ReversoVerbProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            r->setValueNotifyingHost (r->getDefaultValue());
    for (auto& [id, val] : presets()[(size_t) index].values)
        if (auto* r = apvts.getParameter (id))
            r->setValueNotifyingHost (r->convertTo0to1 (val));
}

void ReversoVerbProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void ReversoVerbProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            currentProgram = vt.getProperty ("program", 0);
            apvts.replaceState (vt);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ReversoVerbProcessor(); }

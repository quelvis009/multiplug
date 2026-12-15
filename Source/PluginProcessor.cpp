#include "PluginProcessor.h"
#include "PluginEditor.h"

Rack44Processor::Rack44Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Rack44", createLayout())
{
    outputDb = apvts.getRawParameterValue ("salida");
    for (int s = 0; s < kNumSlots; ++s)
    {
        refs[(size_t) s].type = apvts.getRawParameterValue (typeId (s));
        refs[(size_t) s].on = apvts.getRawParameterValue (onId (s));
        for (int k = 0; k < r44::kNumKnobs; ++k)
            refs[(size_t) s].knobs[(size_t) k] = apvts.getRawParameterValue (knobId (s, k));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout Rack44Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    juce::StringArray types;
    for (int t = 0; t < r44::NumTypes; ++t)
        types.add (r44::info (t).name);

    for (int s = 0; s < kNumSlots; ++s)
    {
        const auto slot = "Ranura " + juce::String (s + 1) + " ";
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { typeId (s), 1 }, slot + "modulo", types, 0));
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { onId (s), 1 }, slot + "activa", true));
        for (int k = 0; k < r44::kNumKnobs; ++k)
            layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { knobId (s, k), 1 },
                            slot + "perilla " + juce::String (k + 1), juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    }
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "salida", 1 }, "Salida general",
                    juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    return layout;
}

void Rack44Processor::prepareToPlay (double sampleRate, int)
{
    for (auto& m : modules)
        m.prepare (sampleRate);
    lastType.fill (r44::Empty);
    lastGain = r44::dbToGain (outputDb->load());
}

bool Rack44Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == layouts.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void Rack44Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numChannels == 0) return;

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (size_t s = 0; s < (size_t) kNumSlots; ++s)
    {
        const int type = juce::roundToInt (refs[s].type->load());
        if (type != lastType[s])
        {
            modules[s].reset();
            lastType[s] = type;
        }

        float gr = 0.0f;
        if (type != r44::Empty && refs[s].on->load() > 0.5f)
        {
            float knobs[r44::kNumKnobs];
            for (size_t k = 0; k < (size_t) r44::kNumKnobs; ++k)
                knobs[k] = refs[s].knobs[k]->load();
            gr = modules[s].process (type, left, right, numSamples, knobs);
        }
        gainReduction[s].store (gr);
        slotLevel[s].store (buffer.getMagnitude (0, numSamples));
    }
    const float gain = r44::dbToGain (outputDb->load());
    buffer.applyGainRamp (0, numSamples, lastGain, gain);
    lastGain = gain;
    peakLeft.store (buffer.getMagnitude (0, 0, numSamples));
    peakRight.store (buffer.getMagnitude (numChannels > 1 ? 1 : 0, 0, numSamples));
}

void Rack44Processor::setParam (const juce::String& id, float normalised)
{
    if (auto* p = apvts.getParameter (id))
    {
        if (std::abs (p->getValue() - normalised) < 1.0e-6f) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (normalised);
        p->endChangeGesture();
    }
}

std::vector<SlotState> Rack44Processor::readRack() const
{
    std::vector<SlotState> rack;
    for (size_t s = 0; s < (size_t) kNumSlots; ++s)
    {
        SlotState st;
        st.type = juce::roundToInt (refs[s].type->load());
        if (st.type == r44::Empty) continue;
        st.on = refs[s].on->load() > 0.5f;
        for (size_t k = 0; k < (size_t) r44::kNumKnobs; ++k)
            st.knobs[k] = refs[s].knobs[k]->load();
        rack.push_back (st);
    }
    return rack;
}

void Rack44Processor::writeRack (const std::vector<SlotState>& rack)
{
    for (int s = 0; s < kNumSlots; ++s)
    {
        const auto st = s < (int) rack.size() ? rack[(size_t) s] : SlotState();
        setParam (typeId (s), (float) st.type / (float) (r44::NumTypes - 1));
        setParam (onId (s), st.on ? 1.0f : 0.0f);
        for (int k = 0; k < r44::kNumKnobs; ++k)
            setParam (knobId (s, k), st.knobs[(size_t) k]);
    }
}

void Rack44Processor::insertModule (int type, int index)
{
    auto rack = readRack();
    if ((int) rack.size() >= kNumSlots) return;

    SlotState st;
    st.type = type;
    for (int k = 0; k < r44::kNumKnobs; ++k)
    {
        const auto& knob = r44::info (type).knobs[k];
        st.knobs[(size_t) k] = r44::toNorm (knob, knob.def);
    }
    rack.insert (rack.begin() + juce::jlimit (0, (int) rack.size(), index), st);
    writeRack (rack);
}

// "to" es la posicion de insercion antes de quitar el modulo.
void Rack44Processor::moveModule (int from, int to)
{
    auto rack = readRack();
    if (from < 0 || from >= (int) rack.size()) return;
    const auto st = rack[(size_t) from];
    rack.erase (rack.begin() + from);
    if (to > from) --to;
    rack.insert (rack.begin() + juce::jlimit (0, (int) rack.size(), to), st);
    writeRack (rack);
}

void Rack44Processor::removeModule (int index)
{
    auto rack = readRack();
    if (index < 0 || index >= (int) rack.size()) return;
    rack.erase (rack.begin() + index);
    writeRack (rack);
}

void Rack44Processor::loadChain (const std::vector<int>& types)
{
    writeRack ({});
    for (int t : types)
        insertModule (t, kNumSlots);
}

void Rack44Processor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void Rack44Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* Rack44Processor::createEditor() { return new Rack44Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Rack44Processor(); }

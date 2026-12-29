#include "PluginProcessor.h"
#include "ui/Editor.h"

ColliderProcessor::ColliderProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "Collider", createParameterLayout()),
      reader (state)
{
}

void ColliderProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    monoScratch.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
    engine.setParams (reader.read());
    engine.prepare (sampleRate);
}

bool ColliderProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto out = layout.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void ColliderProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())          engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())       engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
    else if (m.isSustainPedalOn())   engine.setSustain (true);
    else if (m.isSustainPedalOff())  engine.setSustain (false);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
}

void ColliderProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    engine.setParams (reader.read());

    switch (audition.exchange (0))
    {
        case 1: engine.noteOn (60, 0.85f); break;
        case 2: engine.noteOff (60); break;
        default: break;
    }

    const int total = buffer.getNumSamples();
    const bool stereo = buffer.getNumChannels() > 1;

    auto render = [&] (int start, int end)
    {
        while (start < end)
        {
            const int n = stereo ? end - start : juce::jmin (end - start, (int) monoScratch.size());
            auto* l = buffer.getWritePointer (0, start);
            auto* r = stereo ? buffer.getWritePointer (1, start) : monoScratch.data();
            engine.render (l, r, n);
            if (! stereo)
                for (int i = 0; i < n; ++i) l[i] = 0.5f * (l[i] + r[i]);
            start += n;
        }
    };

    int done = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (done, total, meta.samplePosition);
        render (done, at);
        done = at;
        handleMidi (meta.getMessage());
    }
    render (done, total);
    engine.publish();
}

void ColliderProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void ColliderProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ColliderProcessor::createEditor() { return new ColliderEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ColliderProcessor(); }

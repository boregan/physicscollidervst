#pragma once
#include "Parameters.h"
#include "engine/Engine.h"

class ColliderProcessor : public juce::AudioProcessor
{
public:
    ColliderProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "The Collider"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    // Presets live in the editor. Exposing them as host programs lets some hosts overwrite a restored session.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    /** Plays a note from the UI (clicking the chamber). Safe to call from the message thread. */
    void auditionNote (bool down) { audition.store (down ? 1 : 2); }

    juce::AudioProcessorValueTreeState state;
    collider::Telemetry& telemetry() { return engine.telemetry; }

private:
    void handleMidi (const juce::MidiMessage&);

    ParamReader reader;
    collider::Engine engine;
    std::vector<float> monoScratch;
    std::atomic<int> audition { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ColliderProcessor)
};

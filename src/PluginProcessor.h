#pragma once
#include "engine/Groove.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace pid
{
inline constexpr const char *chaos = "chaos", *zap = "zap", *fold = "fold", *length = "length", *smash = "smash", *space = "space",
                            *swing = "swing", *tempo = "tempo", *volume = "volume";
}

class ColliderProcessor : public juce::AudioProcessor
{
public:
    ColliderProcessor();

    void prepareToPlay (double, int) override;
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
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==============================================================================
    // The world. Any thread but the audio thread may call these.
    collider::Scene getScene() const;
    void setScene (const collider::Scene&);
    uint32_t sceneVersion() const { return version.load(); }
    void loadWorld (int index);

    collider::Controls controls() const;
    void audition (int object) { auditions.fetch_or (1u << object); }

    std::atomic<bool> run { false };              // our own play button, for when the host is stopped
    std::atomic<bool> hostPlaying { false }, hasHostTempo { false };
    std::atomic<double> bpm { 126 };
    collider::Telemetry& telemetry() { return engine.telemetry; }

    juce::AudioProcessorValueTreeState state;

private:
    mutable juce::SpinLock sceneLock;
    collider::Scene scene;
    std::atomic<uint32_t> version { 1 };
    uint32_t audioVersion = 0;
    std::atomic<uint32_t> auditions { 0 };

    collider::Engine engine;
    double freeBeat = 0;
    std::vector<float> scratch;
    std::atomic<float> *pChaos, *pZap, *pFold, *pLength, *pSmash, *pSpace, *pSwing, *pTempo, *pVolume;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ColliderProcessor)
};

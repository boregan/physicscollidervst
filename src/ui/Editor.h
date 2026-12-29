#pragma once
#include "../PluginProcessor.h"
#include "../Presets.h"
#include "Chamber.h"
#include "Displays.h"

/** Fixed-size design surface; the editor window scales it. */
class Console : public juce::Component
{
public:
    static constexpr int designWidth = 1180, designHeight = 752;

    explicit Console (ColliderProcessor&);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void advance (float dt);
    double paintMs() const { return averagePaint; }

private:
    struct Row { std::vector<juce::Component*> items; };
    Knob& knob (const char* id, const juce::String& label, int section);
    void loadPreset (int index);
    void showPresetMenu();
    void setPresetName (const juce::String&);

    ColliderProcessor& processor;
    State& state;
    Frame frame;
    std::vector<Animated*> animated;
    juce::OwnedArray<Knob> knobs;

    Chamber chamber;
    Segments launchMode, fieldMode, chaosType;
    Switch gate, collide;
    MaterialChip core;
    GravityPad gravity;
    ModeDisplay modes;
    ZapDisplay zap;
    AttractorDisplay attractor;
    Scope scope;
    FlatButton previous { "<" }, next { ">" }, presetName { "First Contact" }, mutateButton { "Mutate" };
    juce::Random random;
    double paintStart = 0, averagePaint = 0;
    int presetIndex = 0, voiceCount = -1, particleCount = -1;

    static juce::Rectangle<int> sectionArea (int section);
    static juce::Rectangle<int> logoArea() { return { 14, 8, 40, 40 }; }
    static juce::Rectangle<int> statusArea() { return { 960, 8, 208, 40 }; }
};

class ColliderEditor : public juce::AudioProcessorEditor
{
public:
    explicit ColliderEditor (ColliderProcessor&);
    ~ColliderEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (theme::ink); }
    void resized() override;
    void advance (float dt) { console.advance (dt); }

private:
    theme::LookAndFeel look;
    ColliderProcessor& owner;
    Console console;
    juce::TooltipWindow tooltips { this, 600 };
    double lastTime = 0;
    juce::VBlankAttachment vblank;
};

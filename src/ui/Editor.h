#pragma once
#include "Panels.h"
#include "Stage.h"

/** Drag this into a DAW track to get the pattern as MIDI. */
class MidiHandle : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MidiHandle (Model& m) : model (m) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); setTooltip ("Drag onto a track to get this pattern as MIDI"); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    static juce::File write (const Model&);
private:
    Model& model;
    bool dragging = false;
};

/** Fixed-size design surface; the editor window scales it. */
class Console : public juce::Component, public juce::DragAndDropContainer
{
public:
    static constexpr int designWidth = 1200, designHeight = 764;
    explicit Console (ColliderProcessor&);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void advance (float dt);
    double paintMs() const { return averagePaint; }
    Model model;

private:
    void loadWorld (int);
    void setName (const juce::String&, int style);
    void worldMenu();
    void styleMenu();

    ColliderProcessor& processor;
    Stage stage { model };
    Timeline timeline { model };
    Inspector inspector { model };
    FlatButton play { "Play" }, previous { "<" }, next { ">" }, world { "World" }, style { "Garage" }, fresh { "New world" }, varied { "Vary" }, sounds { "New sounds" }, undo { "Undo" }, redo { "Redo" };
    Choice bars { { "1", "2", "4" } };
    NumberBox swing, tempo, volume;
    MidiHandle midi { model };
    juce::OwnedArray<ParamDial> macros;
    juce::Random random;
    int worldIndex = 0, styleIndex = 0;
    double paintStart = 0, averagePaint = 0;
};

class ColliderEditor : public juce::AudioProcessorEditor
{
public:
    explicit ColliderEditor (ColliderProcessor&);
    ~ColliderEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics& g) override { g.fillAll (theme::ink); }
    void resized() override;
    Console& getConsole() { return console; }
private:
    theme::LookAndFeel look;
    ColliderProcessor& owner;
    Console console;
    juce::TooltipWindow tooltips { this, 500 };
    double lastTime = 0;
    juce::VBlankAttachment vblank;
};

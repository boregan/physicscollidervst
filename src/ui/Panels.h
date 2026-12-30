#pragma once
#include "Controls.h"

/** The pattern the physics makes, as a step grid you can overrule. */
class Timeline : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Timeline (Model& m) : model (m) { setOpaque (true); setTitle ("Pattern"); setTooltip ("Click an empty step to pin a hit, or a hit to mute it"); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { painting = -1; }
private:
    std::vector<int> rows() const;
    void applyAt (juce::Point<int>, bool first);
    static constexpr int labelWidth = 84;
    Model& model;
    int painting = -1, paintRow = -1, lastCell = -1;
};

class SoundTile : public juce::Component
{
public:
    SoundTile (Model& m, int s) : model (m), sound (s) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); setTitle (collider::soundName (s)); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
private:
    Model& model;
    int sound;
};

/** Shows the sounds to drag in, or the controls of whatever is selected. */
class Inspector : public juce::Component
{
public:
    explicit Inspector (Model&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick();
private:
    struct Field { std::unique_ptr<Dial> dial; Selection::Kind kind; std::function<float (const collider::Scene&, int)> get; std::function<void (collider::Scene&, int, float)> set; };
    void field (Selection::Kind, const char* label, double lo, double hi, double reset, std::function<juce::String (double)> format,
                std::function<float (const collider::Scene&, int)>, std::function<void (collider::Scene&, int, float)>);
    void rebuild();
    void sampleMenu();
    void chooseFile();
    void chooseFolder();
    void stepSample (int by);
    void setSample (int drum, const juce::String& reference);
    std::unique_ptr<juce::FileChooser> chooser;
    int dressWhenRead = 0;
    Model& model;
    Selection shown { Selection::cable, -2 };
    juce::OwnedArray<SoundTile> tiles;
    std::vector<Field> fields;
    FlatButton addBall { "Add a ball" }, soundButton { "Sound" }, kindButton { "Kind" }, sampleButton { "Sample" }, before { "<" }, after { ">" }, folder { "Use my samples" }, muteButton { "Mute" }, removeButton { "Delete" }, copyButton { "Duplicate" };
    Choice shape { { "Bar", "Disc" } }, kind { { "Triggers it", "Bends its pitch" } }, grid { { "1/8", "1/8T", "1/16", "1/16T", "1/32" } };
};

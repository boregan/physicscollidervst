#pragma once
#include "Controls.h"

/** The world itself. Everything here can be grabbed. */
class Stage : public juce::Component, public juce::DragAndDropTarget, public juce::FileDragAndDropTarget
{
public:
    explicit Stage (Model&);
    void tick();
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.isInt(); }
    void itemDragMove (const SourceDetails& d) override { ghost = d.localPosition.toFloat(); ghostSound = d.description; }
    void itemDragExit (const SourceDetails&) override { ghostSound = -1; }
    void itemDropped (const SourceDetails&) override;

    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() > 0 && juce::File (f[0]).hasFileExtension ("wav;aif;aiff;flac;mp3"); }
    void fileDragMove (const juce::StringArray&, int x, int y) override { ghost = { (float) x, (float) y }; ghostSound = collider::Knock; }
    void fileDragExit (const juce::StringArray&) override { ghostSound = -1; }
    void filesDropped (const juce::StringArray&, int, int) override;

    int lastSound = collider::Zap;

private:
    using P = juce::Point<float>;
    enum class Part { none, body, endA, endB, rim, jack, aim, wire };
    struct Grab { Selection what; Part part = Part::none; };
    struct Spark { P a, b; float age = 9; juce::Colour colour; };
    struct Ring { P at; float age = 9, power = 0; juce::Colour colour; };

    float scale() const { return (float) getWidth() / collider::kWorldW; }
    P toScreen (float x, float y) const { return { x * scale(), y * scale() }; }
    P centre (const collider::Object& o) const { return toScreen (o.x, o.y); }
    P jack (const collider::Object& o) const;
    P aimTip (const collider::Ball& b) const { return toScreen (b.x, b.y) + P (std::cos (b.angle), std::sin (b.angle)) * (26.0f + b.pace * 40.0f); }
    juce::Path wire (P a, P b, float sway) const;
    Grab find (P) const;
    P ballPosition (int ball, float beat, int* flight = nullptr) const;
    void lightning (juce::Graphics&, P a, P b, juce::Colour, float strength, int seed);
    void drawLattice (juce::Graphics&);
    void drawPaths (juce::Graphics&);
    void drawCables (juce::Graphics&);
    void drawDrums (juce::Graphics&);
    void drawBalls (juce::Graphics&);

    Model& model;
    Grab hover, held;
    P offset, pointer;
    bool changed = false;
    std::array<Spark, 40> sparks;
    std::array<Ring, 16> rings;
    size_t nextSpark = 0, nextRing = 0;
    std::array<float, collider::kCables> pulse {};
    std::array<std::array<P, 22>, collider::kBalls> trails;
    P ghost;
    int ghostSound = -1;
};

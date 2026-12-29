#pragma once
#include "Controls.h"

/** The box itself: live particles, vibrating walls, a field of iron filings, and a launcher you can drag. */
class Chamber : public juce::Component, public Animated, public juce::TooltipClient
{
public:
    Chamber (State&, std::function<void (bool)> audition);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick (const Frame&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    juce::String getTooltip() override;

private:
    using Point = juce::Point<float>;
    static constexpr int trailLength = 26;
    struct Trail { uint32_t id = 0; int count = 0, head = 0, material = 0; float radius = 0, fade = 0; std::array<Point, trailLength> points; };
    struct Ripple { Point at; float age = 9, force = 0; int material = 0; };
    struct Wall { float amp = 0, where = 0.5f, age = 9; };
    enum class Drag { none, emitter, aim };

    float value (const char* id) const { return state.getRawParameterValue (id)->load(); }
    Point toScreen (float x, float y) const { return centre + Point (x, y) * half; }
    Point emitter() const;
    Point aimTip() const;
    int wallAt (juce::Point<int>) const;
    void setParam (const char* id, float v);
    void drawField (juce::Graphics&);
    void drawWalls (juce::Graphics&);
    void drawParticles (juce::Graphics&);
    void drawLauncher (juce::Graphics&);
    const juce::Image& glow (int material);

    State& state;
    std::function<void (bool)> audition;
    Point centre;
    float half = 100, t = 0, shownSize = 1, gx = 0, gy = 0;
    std::array<Trail, collider::kMaxParticles> trails;
    std::array<Ripple, 14> ripples;
    std::array<Wall, 4> walls;
    std::array<juce::Rectangle<int>, 4> chips;
    std::array<juce::Image, collider::kMaterials> glows;
    size_t nextRipple = 0;
    Drag drag = Drag::none;
    int hoverWall = -1;
    bool sounding = false;
};

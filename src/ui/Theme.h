#pragma once
#include "../engine/Engine.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace theme
{
using juce::Colour;
const Colour ink      { 0xff0d0e10 };   // window
const Colour panel    { 0xff17191c };
const Colour well     { 0xff0a0b0c };   // recessed displays
const Colour line     { 0xff2b2e33 };
const Colour track    { 0xff34383e };
const Colour text     { 0xffece8dc };
const Colour dim      { 0xff9a988f };

enum Section { Launch, Forces, Body, Zap, Smear, Out, kSections };
inline Colour accent (int s)
{
    static const Colour c[] = { Colour (0xffffb21a), Colour (0xffff5a3c), Colour (0xff4fd8c4), Colour (0xffc6e83a), Colour (0xffb48cff), text };
    return c[s];
}
inline Colour material (int m)
{
    static const Colour c[] = { Colour (0xffa9bccd), Colour (0xff63e6e2), Colour (0xffe89a55), Colour (0xffff5f57),
                                Colour (0xffc9a2ff), Colour (0xff6a7180), Colour (0xffb7dc48) };
    return c[juce::jlimit (0, 6, m)];
}

enum Weight { medium, semibold, bold };
juce::Font font (float size, Weight w = medium, float tracking = 0.0f);

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    juce::Font getPopupMenuFont() override { return font (17.0f); }
    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
        { g.fillAll (panel); g.setColour (line); g.drawRect (0, 0, w, h); }
};
}

/** What every animated component receives, sixty times a second. */
struct Frame
{
    float t = 0, dt = 0;
    std::array<float, theme::kSections> energy {};   // how lively each section of the sound is, 0..1
    collider::Telemetry* data = nullptr;
    std::vector<collider::HitEvent> hits;            // collisions since the last frame
};

struct Animated
{
    virtual ~Animated() = default;
    virtual void tick (const Frame&) = 0;
};

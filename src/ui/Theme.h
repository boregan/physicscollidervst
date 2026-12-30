#pragma once
#include "../engine/Groove.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
using juce::Colour;
const Colour ink { 0xff0b0c0f }, panel { 0xff15171b }, well { 0xff08090b }, line { 0xff2a2d34 }, track { 0xff363a43 },
             text { 0xfff0ede4 }, dim { 0xff9b9da3 }, volt { 0xffe8ff3c };       // volt: the ball, the playhead, anything live

inline Colour sound (int s)
{
    static const Colour c[] = { Colour (0xffff4b33), Colour (0xffffd02e), Colour (0xffff6fb1), Colour (0xffb9c4d0), Colour (0xff7fa2ff),
                                Colour (0xff2fe0b5), Colour (0xff9be23a), Colour (0xff5fd4ff), Colour (0xffc58bff), Colour (0xffff8a3c),
                                Colour (0xffe8b27a), Colour (0xffb07cff) };
    return c[juce::jlimit (0, 11, s)];
}

enum Weight { medium, semibold, bold };
juce::Font font (float size, Weight w = medium);

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    juce::Font getPopupMenuFont() override { return font (17.0f); }
    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override { g.fillAll (panel); g.setColour (line); g.drawRect (0, 0, w, h); }
};
}

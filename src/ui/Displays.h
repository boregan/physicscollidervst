#pragma once
#include "Controls.h"
#include <deque>

/** Live height of every resonating mode, spaced by its true pitch. */
class ModeDisplay : public juce::Component, public Animated
{
public:
    ModeDisplay (State& s) : state (s) { setOpaque (true); }
    void paint (juce::Graphics&) override;
    void tick (const Frame&) override;
private:
    State& state;
    std::array<float, collider::kMaxModes> levels {};
    float t = 0;
};

/** The zap's pitch fall, with a dot riding it as it sounds. */
class ZapDisplay : public juce::Component, public Animated
{
public:
    ZapDisplay (State& s) : state (s) { setOpaque (true); }
    void paint (juce::Graphics&) override;
    void tick (const Frame&) override;
private:
    State& state;
    float level = 0, octave = 0, t = 0;
};

/** The chaos source drawing itself. */
class AttractorDisplay : public juce::Component, public Animated
{
public:
    AttractorDisplay() { setOpaque (true); }
    void paint (juce::Graphics&) override;
    void tick (const Frame&) override;
private:
    std::deque<std::array<float, 3>> path;
    float t = 0, energy = 0;
};

class Scope : public juce::Component, public Animated
{
public:
    Scope() { setOpaque (true); }
    void paint (juce::Graphics&) override;
    void tick (const Frame&) override;
private:
    std::array<float, 512> wave {};
    float peakL = 0, peakR = 0;
};

/** Tilt the table. */
class GravityPad : public juce::Component, public Animated, public juce::SettableTooltipClient
{
public:
    GravityPad (State&);
    void paint (juce::Graphics&) override;
    void tick (const Frame&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    void set (float x, float y);
    juce::RangedAudioParameter &px, &py;
    juce::Point<float> ball, velocity, tilt;
};

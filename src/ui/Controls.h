#pragma once
#include "Model.h"

/** Rotary control that can light up. */
class Dial : public juce::Slider
{
public:
    Dial (const juce::String& label, juce::Colour, bool large = false);
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent& e) override { Slider::mouseEnter (e); repaint(); }
    void mouseExit (const juce::MouseEvent& e) override { Slider::mouseExit (e); repaint(); }
    void setHeat (float h, float t) { if (std::abs (h - heat) > 0.01f || h > 0.02f) { heat = h; time = t; repaint(); } }
    void setColour (juce::Colour c) { if (c != colour) { colour = c; repaint(); } }
    std::function<juce::String (double)> format;
private:
    juce::String label;
    juce::Colour colour;
    bool large;
    float heat = 0, time = 0;
};

class ParamDial : public Dial
{
public:
    ParamDial (juce::AudioProcessorValueTreeState&, const char* id, const juce::String& label, juce::Colour, bool large = false);
private:
    juce::SliderParameterAttachment attachment;
};

/** Compact "Label value" box: drag up and down. */
class NumberBox : public juce::Slider
{
public:
    NumberBox (juce::AudioProcessorValueTreeState&, const char* id, const juce::String& label);
    void paint (juce::Graphics&) override;
    juce::String overrideText;
private:
    juce::String label;
    juce::RangedAudioParameter& param;
    juce::SliderParameterAttachment attachment;
};

class FlatButton : public juce::Button
{
public:
    explicit FlatButton (const juce::String& text) : juce::Button (text) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    juce::Colour highlight = theme::volt;
};

class Choice : public juce::Component
{
public:
    Choice (juce::StringArray names) : items (std::move (names)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void set (int i) { if (i != index) { index = i; repaint(); } }
    std::function<void (int)> onPick;
    juce::Colour colour = theme::volt;
private:
    juce::StringArray items;
    int index = 0;
};

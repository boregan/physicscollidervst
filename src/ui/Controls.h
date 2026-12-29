#pragma once
#include "../Parameters.h"
#include "Theme.h"

using State = juce::AudioProcessorValueTreeState;

class Knob : public juce::Slider, public Animated
{
public:
    Knob (State&, const char* id, const juce::String& label, int section);
    void paint (juce::Graphics&) override;
    void tick (const Frame&) override;
    void mouseEnter (const juce::MouseEvent& e) override { Slider::mouseEnter (e); repaint(); }
    void mouseExit (const juce::MouseEvent& e) override { Slider::mouseExit (e); repaint(); }

private:
    juce::RangedAudioParameter& param;
    juce::String label;
    int section;
    float energy = 0, phase = 0;
    bool bipolar;
    juce::SliderParameterAttachment attachment;
};

/** A row of options with a highlight that slides to the active one. */
class Segments : public juce::Component, public Animated, public juce::SettableTooltipClient
{
public:
    Segments (State&, const char* id, int section);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    void tick (const Frame&) override;

private:
    juce::AudioParameterChoice& param;
    int section, index = 0;
    float shown = 0;
    juce::ParameterAttachment attachment;
};

class Switch : public juce::Component, public Animated, public juce::SettableTooltipClient
{
public:
    Switch (State&, const char* id, const juce::String& label, int section);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    void tick (const Frame&) override;

private:
    juce::String label;
    int section;
    bool on = false;
    float shown = 0;
    juce::ParameterAttachment attachment;
};

void showMaterialMenu (juce::RangedAudioParameter&, juce::Component& parent, juce::Rectangle<int> areaInParent);

class MaterialChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    MaterialChip (State&, const char* id, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { showMaterialMenu (param, *this, getLocalBounds()); }

private:
    juce::RangedAudioParameter& param;
    juce::String prefix;
    int value = 0;
    juce::ParameterAttachment attachment;
};

class FlatButton : public juce::Button
{
public:
    explicit FlatButton (const juce::String& text) : juce::Button (text) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

#pragma once
#include "Parameters.h"

struct Preset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;   // real-world values; anything missing uses its default
};

const std::vector<Preset>& factoryPresets();
void applyPreset (juce::AudioProcessorValueTreeState&, const Preset&);
/** Nudges the current sound somewhere new, leaving volume alone. */
void mutate (juce::AudioProcessorValueTreeState&, juce::Random&);

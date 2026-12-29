#pragma once
#include "engine/Types.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace pid
{
#define COLLIDER_ID(name) inline constexpr const char* name = #name;
COLLIDER_ID (launchMode) COLLIDER_ID (burstCount) COLLIDER_ID (streamRate) COLLIDER_ID (speed) COLLIDER_ID (angle)
COLLIDER_ID (spread) COLLIDER_ID (mass) COLLIDER_ID (elasticity) COLLIDER_ID (lifetime) COLLIDER_ID (gate)
COLLIDER_ID (collide) COLLIDER_ID (emitX) COLLIDER_ID (emitY) COLLIDER_ID (size)
COLLIDER_ID (gravityX) COLLIDER_ID (gravityY) COLLIDER_ID (fieldMode) COLLIDER_ID (fieldStrength)
COLLIDER_ID (charge) COLLIDER_ID (chaosTilt)
COLLIDER_ID (wallTop) COLLIDER_ID (wallBottom) COLLIDER_ID (wallLeft) COLLIDER_ID (wallRight) COLLIDER_ID (coreMaterial)
COLLIDER_ID (modeCount) COLLIDER_ID (warp) COLLIDER_ID (strikePos) COLLIDER_ID (decay) COLLIDER_ID (brightness)
COLLIDER_ID (fmDepth) COLLIDER_ID (fmRatio) COLLIDER_ID (zapTime) COLLIDER_ID (zapDrop) COLLIDER_ID (bodyZap)
COLLIDER_ID (smearMix) COLLIDER_ID (space) COLLIDER_ID (atmosphere) COLLIDER_ID (entropy) COLLIDER_ID (chaosType) COLLIDER_ID (chaosRate)
COLLIDER_ID (drive) COLLIDER_ID (width) COLLIDER_ID (volume)
#undef COLLIDER_ID
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Caches the atomic pointers so the audio thread never does a string lookup. */
class ParamReader
{
public:
    explicit ParamReader (juce::AudioProcessorValueTreeState&);
    collider::Params read() const;

private:
    using Ptr = std::atomic<float>*;
    Ptr launchMode, burstCount, streamRate, speed, angle, spread, mass, elasticity, lifetime, gate, collide, emitX, emitY, size,
        gravityX, gravityY, fieldMode, fieldStrength, charge, chaosTilt, wallTop, wallBottom, wallLeft, wallRight, coreMaterial,
        modeCount, warp, strikePos, decay, brightness, fmDepth, fmRatio, zapTime, zapDrop, bodyZap,
        smearMix, space, atmosphere, entropy, chaosType, chaosRate, drive, width, volume;
};

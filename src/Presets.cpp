#include "Presets.h"

using namespace collider;
using namespace pid;

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> presets {
        { "First Contact", "Keys", { { volume, -3.9f } } },
        { "Glass Marbles", "Keys", { { launchMode, Burst }, { burstCount, 3 }, { spread, 70 }, { wallTop, Glass }, { wallBottom, Glass }, { coreMaterial, Glass },
            { speed, 3 }, { decay, 1.8f }, { brightness, 0.7f }, { bodyZap, 0.05f }, { elasticity, 0.75f }, { gravityY, 0.5f }, { space, 0.5f }, { smearMix, 0.3f }, { volume, -7 } } },
        { "Marimba Physics", "Keys", { { speed, 14 }, { angle, 90 }, { spread, 0 }, { emitY, 0.6f }, { elasticity, 0.32f }, { gravityY, 0.8f }, { lifetime, 2 },
            { wallTop, Wood }, { wallBottom, Wood }, { wallLeft, Wood }, { wallRight, Wood }, { decay, 3.5f }, { brightness, 0.45f }, { bodyZap, 0 }, { smearMix, 0.15f }, { space, 0.35f }, { volume, -4.5f } } },
        { "Crystal Cave", "Keys", { { launchMode, Burst }, { burstCount, 4 }, { spread, 360 }, { speed, 1.6f }, { gravityY, 0 }, { elasticity, 1 }, { lifetime, 9 },
            { wallTop, Crystal }, { wallBottom, Crystal }, { wallLeft, Glass }, { wallRight, Glass }, { decay, 4 }, { brightness, 0.4f }, { bodyZap, 0 },
            { smearMix, 0.5f }, { space, 0.8f }, { atmosphere, 0.5f }, { entropy, 0.25f }, { volume, -10 } } },

        { "Bouncing Ball", "Percussion", { { speed, 1 }, { angle, 0 }, { spread, 0 }, { emitY, -0.8f }, { gravityY, 1 }, { elasticity, 0.8f }, { lifetime, 8 },
            { wallBottom, Membrane }, { wallTop, Membrane }, { decay, 1.4f }, { bodyZap, 0.3f }, { zapDrop, 1.5f }, { zapTime, 60 }, { fmDepth, 0.1f }, { smearMix, 0.12f }, { volume, -1.4f } } },
        { "Tom Collider", "Percussion", { { speed, 20 }, { angle, 90 }, { spread, 0 }, { emitY, 0.75f }, { elasticity, 0.15f }, { mass, 6 }, { lifetime, 1 },
            { wallTop, Membrane }, { wallBottom, Membrane }, { wallLeft, Membrane }, { wallRight, Membrane }, { decay, 1.6f }, { brightness, 0.45f }, { modeCount, 24 },
            { bodyZap, 0.45f }, { zapDrop, 2 }, { zapTime, 160 }, { fmDepth, 0.05f }, { drive, 0.25f }, { smearMix, 0.12f }, { space, 0.3f }, { volume, 0.7f } } },
        { "Geiger Counter", "Percussion", { { launchMode, Stream }, { streamRate, 22 }, { spread, 360 }, { speed, 9 }, { lifetime, 0.4f }, { gravityY, 0 },
            { wallTop, Sticky }, { wallBottom, Sticky }, { wallLeft, Wood }, { wallRight, Wood }, { decay, 0.4f }, { brightness, 1 }, { bodyZap, 0.4f }, { zapTime, 8 }, { zapDrop, 5 },
            { smearMix, 0.15f }, { space, 0.2f }, { gate, 1 }, { volume, -6.1f } } },
        { "Tin Roof", "Percussion", { { launchMode, Stream }, { streamRate, 30 }, { spread, 120 }, { angle, 90 }, { emitY, -0.8f }, { gravityY, 1 }, { elasticity, 0.35f }, { lifetime, 1.2f },
            { speed, 3 }, { mass, 0.3f }, { decay, 0.7f }, { brightness, 0.8f }, { warp, 0.3f }, { modeCount, 28 }, { bodyZap, 0.08f }, { smearMix, 0.25f }, { volume, -11.7f } } },

        { "Laser Blip", "Zaps", { { speed, 16 }, { spread, 0 }, { elasticity, 0.1f }, { lifetime, 0.6f }, { bodyZap, 0.9f }, { zapDrop, 4.5f }, { zapTime, 140 }, { fmDepth, 0.35f }, { fmRatio, 2 },
            { decay, 0.4f }, { smearMix, 0.18f }, { space, 0.3f }, { volume, -1.8f } } },
        { "Droid Argument", "Zaps", { { launchMode, Burst }, { burstCount, 5 }, { spread, 200 }, { speed, 7 }, { gravityY, 0 }, { elasticity, 0.95f }, { lifetime, 1.6f }, { size, 0.5f },
            { bodyZap, 0.75f }, { zapDrop, 2.2f }, { zapTime, 70 }, { fmDepth, 0.7f }, { fmRatio, 3.4f }, { chaosType, 1 }, { chaosTilt, 0.6f }, { chaosRate, 3 }, { decay, 0.3f },
            { smearMix, 0.3f }, { space, 0.15f }, { entropy, 0.7f }, { volume, -4.3f } } },
        { "Subspace Ping", "Zaps", { { speed, 12 }, { angle, 90 }, { spread, 0 }, { elasticity, 0.05f }, { lifetime, 1 }, { bodyZap, 0.6f }, { zapDrop, 0.6f }, { zapTime, 700 }, { fmDepth, 0.08f }, { fmRatio, 0.5f },
            { wallTop, Crystal }, { wallBottom, Crystal }, { decay, 5 }, { brightness, 0.2f }, { smearMix, 0.55f }, { space, 0.85f }, { atmosphere, 0.35f }, { entropy, 0.3f }, { volume, -7.1f } } },

        { "Iron Rain", "Texture", { { launchMode, Stream }, { streamRate, 12 }, { spread, 160 }, { angle, 90 }, { emitY, -0.7f }, { speed, 4 }, { gravityY, 0.6f }, { elasticity, 0.6f }, { lifetime, 3 },
            { decay, 2.5f }, { brightness, 0.55f }, { warp, 0.2f }, { bodyZap, 0.05f }, { smearMix, 0.4f }, { space, 0.6f }, { entropy, 0.35f }, { volume, -15.9f } } },
        { "Gravity Well", "Texture", { { launchMode, Scatter }, { burstCount, 7 }, { speed, 5 }, { fieldMode, Attract }, { fieldStrength, 0.6f }, { gravityY, 0 }, { elasticity, 1 }, { lifetime, 12 },
            { wallTop, Metal }, { coreMaterial, Metal }, { decay, 3 }, { brightness, 0.4f }, { bodyZap, 0.12f }, { smearMix, 0.4f }, { space, 0.65f }, { entropy, 0.4f }, { volume, -13.9f } } },
        { "Orbital Decay", "Texture", { { launchMode, Burst }, { burstCount, 9 }, { spread, 360 }, { speed, 3 }, { fieldMode, Orbit }, { fieldStrength, 0.8f }, { gravityY, 0 }, { charge, 0.7f }, { elasticity, 0.98f },
            { lifetime, 14 }, { emitX, 0.35f }, { coreMaterial, Glass }, { decay, 2.2f }, { brightness, 0.5f }, { bodyZap, 0.1f }, { smearMix, 0.45f }, { space, 0.7f }, { volume, -17.5f } } },
        { "Quantum Flux", "Texture", { { launchMode, Stream }, { streamRate, 5 }, { spread, 360 }, { speed, 3 }, { lifetime, 6 }, { gravityY, 0 }, { charge, -0.4f }, { chaosTilt, 0.8f }, { chaosRate, 1.2f }, { elasticity, 0.95f },
            { wallTop, Crystal }, { wallBottom, Metal }, { wallLeft, Glass }, { wallRight, Membrane }, { decay, 2 }, { bodyZap, 0.2f }, { smearMix, 0.6f }, { space, 0.7f }, { entropy, 0.85f }, { volume, -20.6f } } },
        { "Hull Breach", "Impact", { { speed, 20 }, { mass, 10 }, { spread, 40 }, { launchMode, Burst }, { burstCount, 3 }, { elasticity, 0.4f }, { gravityY, 1 }, { lifetime, 5 }, { emitY, 0.5f }, { angle, 90 },
            { modeCount, 32 }, { warp, -0.35f }, { decay, 6 }, { brightness, 0.7f }, { bodyZap, 0.35f }, { zapDrop, 4 }, { zapTime, 300 }, { drive, 0.3f }, { smearMix, 0.45f }, { space, 0.75f }, { atmosphere, 0.45f }, { volume, -12.3f } } },

        { "Particle Buzz", "Synth", { { size, 0.06f }, { speed, 12 }, { gravityY, 0 }, { elasticity, 1 }, { lifetime, 30 }, { gate, 1 }, { spread, 0 }, { angle, 0 }, { decay, 0.5f }, { brightness, 0.5f }, { bodyZap, 0.1f },
            { drive, 0.15f }, { smearMix, 0.25f }, { volume, -11.5f } } },
        { "Swarm Lead", "Synth", { { launchMode, Burst }, { burstCount, 8 }, { spread, 360 }, { size, 0.1f }, { speed, 9 }, { gravityY, 0 }, { elasticity, 1 }, { lifetime, 30 }, { gate, 1 },
            { wallTop, Crystal }, { wallBottom, Crystal }, { wallLeft, Crystal }, { wallRight, Crystal }, { decay, 0.8f }, { brightness, 0.45f }, { bodyZap, 0.08f }, { drive, 0.12f }, { smearMix, 0.3f }, { space, 0.45f }, { volume, -17.4f } } },
        { "Bowed Horizon", "Synth", { { launchMode, Stream }, { streamRate, 60 }, { spread, 360 }, { speed, 6 }, { lifetime, 1 }, { size, 0.4f }, { gravityY, 0 }, { collide, 0 },
            { wallTop, Crystal }, { wallBottom, Crystal }, { wallLeft, Crystal }, { wallRight, Crystal }, { decay, 5 }, { brightness, 0.2f }, { bodyZap, 0 }, { smearMix, 0.6f }, { space, 0.85f }, { entropy, 0.3f }, { atmosphere, 0.4f }, { volume, -23.1f } } },
        { "Event Horizon", "Synth", { { launchMode, Scatter }, { burstCount, 16 }, { speed, 4 }, { fieldMode, Repel }, { fieldStrength, 0.3f }, { gravityY, 0 }, { elasticity, 0.85f }, { lifetime, 8 },
            { wallTop, Metal }, { wallBottom, Crystal }, { wallLeft, Void }, { wallRight, Void }, { decay, 6 }, { brightness, 0.3f }, { bodyZap, 0.05f }, { smearMix, 0.7f }, { space, 0.95f }, { entropy, 0.55f }, { chaosType, 2 }, { volume, -14.3f } } },
    };
    return presets;
}

static void setNormalised (juce::RangedAudioParameter& p, float v)
{
    p.beginChangeGesture();
    p.setValueNotifyingHost (v);
    p.endChangeGesture();
}

void applyPreset (juce::AudioProcessorValueTreeState& state, const Preset& preset)
{
    for (auto* base : state.processor.getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
        {
            float v = p->getDefaultValue();
            for (auto& [id, value] : preset.values)
                if (p->paramID == id) v = p->convertTo0to1 (value);
            if (p->getValue() != v) setNormalised (*p, v);
        }
}

void mutate (juce::AudioProcessorValueTreeState& state, juce::Random& random)
{
    for (auto* base : state.processor.getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
        {
            if (p->paramID == volume || p->paramID == gate || p->paramID == width) continue;
            const bool stepped = p->isDiscrete();
            if (random.nextFloat() > (stepped ? 0.3f : 0.6f)) continue;
            const float v = stepped ? random.nextFloat()
                                    : juce::jlimit (0.0f, 1.0f, p->getValue() + (random.nextFloat() - 0.5f) * 0.6f);
            setNormalised (*p, p->convertTo0to1 (p->convertFrom0to1 (v)));
        }
}

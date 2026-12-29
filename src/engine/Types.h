#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace collider
{
constexpr int kMaxParticles = 64;
constexpr int kVoices = 16;
constexpr int kMaxModes = 32;
constexpr int kSurfaces = 5;     // top, bottom, left, right, core (particle vs particle)
constexpr int kTick = 16;        // samples per physics/control tick
constexpr float kPi = 3.14159265358979f;

enum Surface { Top, Bottom, Left, Right, Core };
enum Material { Metal, Glass, Wood, Membrane, Crystal, Void, Sticky, kMaterials };
enum LaunchMode { Single, Burst, Stream, Scatter };
enum FieldMode { NoField, Attract, Repel, Orbit };

/** Plain snapshot of every parameter, taken once per audio block. */
struct Params
{
    int launchMode = Single, burstCount = 6;
    float streamRate = 8, speed = 4, angle = 30, spread = 20, mass = 1, elasticity = 0.9f, lifetime = 5;
    bool gate = false, collide = true;
    float emitX = 0, emitY = 0, size = 1;
    float gravityX = 0, gravityY = 0.3f, fieldStrength = 0, charge = 0, chaosTilt = 0;
    int fieldMode = NoField;
    std::array<int, kSurfaces> material { Metal, Metal, Glass, Glass, Crystal };
    int modes = 16;
    float warp = 0, strikePos = 0.3f, decay = 1.5f, brightness = 0.6f;
    float fmDepth = 0.4f, fmRatio = 1.5f, zapTime = 80, zapDrop = 3, bodyZap = 0.25f;
    float smearMix = 0.25f, space = 0.4f, atmosphere = 0.6f, entropy = 0.2f, chaosRate = 0.5f;
    int chaosType = 0;
    float drive = 0, width = 1, volumeDb = -6;
};

/** Small deterministic RNG: allocation-free and identical on every platform. */
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    float bipolar() { return next() * 2.0f - 1.0f; }
};

inline float clampf (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }
}

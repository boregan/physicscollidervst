#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace collider
{
constexpr float kPi = 3.14159265358979f;

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    explicit Rng (uint32_t seed = 1) : s (seed * 2654435761u + 0x9E3779B9u) { if (s == 0) s = 1; for (int i = 0; i < 4; ++i) next(); }
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    float bipolar() { return next() * 2.0f - 1.0f; }
    float range (float a, float b) { return a + (b - a) * next(); }
    int below (int n) { return std::min (n - 1, (int) (next() * (float) n)); }
};

inline float clampf (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }
}

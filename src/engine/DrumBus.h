#pragma once
#include "Types.h"
#include <vector>

namespace collider
{
/** A small, short room: four crossed delay lines behind two diffusers. */
class Room
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        static constexpr float lineMs[4] = { 7.3f, 11.9f, 16.7f, 22.1f }, diffMs[4] = { 1.7f, 3.1f, 2.3f, 3.7f };
        for (size_t i = 0; i < 4; ++i)
        {
            line[i].assign ((size_t) (lineMs[i] * 0.001f * sr) + 1, 0);
            diff[i].assign ((size_t) (diffMs[i] * 0.001f * sr) + 1, 0);
            feedback[i] = std::pow (0.001f, lineMs[i] * 0.001f / 0.30f);
        }
        lpK = 1.0f - std::exp (-2.0f * kPi * 7000.0f / sr);
        hpK = 1.0f - std::exp (-2.0f * kPi * 250.0f / sr);
        reset();
    }
    void reset()
    {
        for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& d : diff) std::fill (d.begin(), d.end(), 0.0f);
        at = {}; diffAt = {}; lp = {}; hpL = hpR = 0;
    }
    void process (float& l, float& r)
    {
        hpL += (l - hpL) * hpK; hpR += (r - hpR) * hpK;
        const float a = diffuse (1, diffuse (0, l - hpL)), b = diffuse (3, diffuse (2, r - hpR));
        std::array<float, 4> o;
        for (size_t i = 0; i < 4; ++i) { lp[i] += (line[i][at[i]] - lp[i]) * lpK; o[i] = lp[i] * feedback[i]; }
        const float half = 0.5f * (o[0] + o[1] + o[2] + o[3]);
        for (size_t i = 0; i < 4; ++i)
        {
            line[i][at[i]] = (i & 1 ? b : a) + o[i] - half;      // an energy-preserving mix, so it can only decay
            if (++at[i] >= line[i].size()) at[i] = 0;
        }
        l = o[0] + o[2] - 0.4f * o[3]; r = o[1] + o[3] - 0.4f * o[2];
    }
private:
    float diffuse (size_t i, float x)
    {
        auto& z = diff[i][diffAt[i]];
        const float y = z - 0.6f * x;
        z = x + 0.6f * y;
        if (++diffAt[i] >= diff[i].size()) diffAt[i] = 0;
        return y;
    }
    std::array<std::vector<float>, 4> line, diff;
    std::array<size_t, 4> at {}, diffAt {};
    std::array<float, 4> feedback {}, lp {};
    float sr = 48000, lpK = 1, hpK = 0, hpL = 0, hpR = 0;
};

/** What makes separate hits sound like one kit: a glue compressor, a crushed copy tucked underneath, then soft clipping. */
class DrumBus
{
public:
    void prepare (float sampleRate)
    {
        auto k = [sampleRate] (float s) { return 1.0f - std::exp (-1.0f / (s * sampleRate)); };
        glueUp = k (0.008f); glueDown = k (0.09f); smashUp = k (0.002f); smashDown = k (0.12f);
        reset();
    }
    void reset() { glueEnv = smashEnv = 0; }
    void process (float& l, float& r, float amount)
    {
        const float key = std::max (std::abs (l), std::abs (r)), a = amount * 2.0f;       // the middle is where it was tuned
        glueEnv += (key - glueEnv) * (key > glueEnv ? glueUp : glueDown);
        smashEnv += (key - smashEnv) * (key > smashEnv ? smashUp : smashDown);
        // Threshold -14 dB at 3:1, and -30 dB at 8:1
        const float g = glueEnv > 0.2f ? std::pow (glueEnv * 5.0f, -0.667f * std::min (1.35f, a)) : 1.0f;
        const float s = smashEnv > 0.0316f ? std::pow (smashEnv * 31.6f, -0.875f) : 1.0f;
        const float under = 0.16f * a, drive = 1.0f + 0.35f * a, level = 1.0f / (1.0f + 0.2f * a);
        l = std::tanh ((l * g + std::tanh (l * s * 7.0f) * under) * drive) * level;
        r = std::tanh ((r * g + std::tanh (r * s * 7.0f) * under) * drive) * level;
    }
private:
    float glueUp = 0, glueDown = 0, smashUp = 0, smashDown = 0, glueEnv = 0, smashEnv = 0;
};
}

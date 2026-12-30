#pragma once
#include "Types.h"
#include <memory>
#include <vector>

namespace collider
{
/** One mono one-shot, trimmed and levelled when it was loaded. Never changes afterwards, so any thread may read it. */
struct Sample
{
    std::vector<float> data;
    float rate = 48000;
};
using SamplePtr = std::shared_ptr<const Sample>;

/** Plays a Sample at any speed. Runs at the oversampled rate, which also removes the interpolation images. */
class SampleVoice
{
public:
    void trigger (SamplePtr s, float oversampledRate, float ratio, float length, float zap, float velocity)
    {
        sample = std::move (s);
        sr = oversampledRate;
        step = sample->rate / sr * ratio;
        pos = 0; env = 1; follow = 0;
        // Left alone, a sample plays exactly as recorded. Shorter gates it; past the middle, Zap makes it dive.
        gate = (float) sample->data.size() * std::min (1.0f, length / 0.6f);
        kGate = std::exp (-1.0f / std::max (0.002f * sr, 0.12f * gate / std::max (step, 1.0e-4f)));
        dive = std::max (0.0f, zap - 1.25f) * 2.2f;
        kDive = std::exp (-1.0f / (0.035f * sr));
        tone = 1.0f - std::exp (-2.0f * kPi * std::min (0.4f * sr, 5000.0f * std::exp2 (2.4f * velocity)) / sr);
        lp = 0;
        kFollow = std::exp (-1.0f / (0.03f * sr));
        playing = true;
    }
    void kill() { playing = false; follow = 0; }
    bool isPlaying() const { return playing; }
    float level() const { return follow; }

    float process (float patch)
    {
        if (! playing) return 0;
        const float x = read (pos + patch * 0.00015f * sample->rate) * env;
        pos += step * (dive > 0.001f ? std::exp2 (dive) : 1.0f);
        dive *= kDive;
        if (pos > gate) env *= kGate;
        if (pos >= (float) sample->data.size() || env < 1.0e-4f) playing = false;
        lp += (x - lp) * tone;
        follow = std::max (std::abs (lp), follow * kFollow);
        return lp;
    }

private:
    float at (int i) const { return i >= 0 && i < (int) sample->data.size() ? sample->data[(size_t) i] : 0.0f; }
    float read (float p) const
    {
        const int i = (int) std::floor (p);
        const float t = p - (float) i, a = at (i - 1), b = at (i), c = at (i + 1), d = at (i + 2);
        return b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
    }
    SamplePtr sample;
    float sr = 192000, step = 1, pos = 0, gate = 0, env = 1, kGate = 0, dive = 0, kDive = 0, tone = 1, lp = 0, follow = 0, kFollow = 0;
    bool playing = false;
};
}

#pragma once
#include "Types.h"

namespace collider
{
/** Partial ratio of mode i for each material, from the physics of the real object where there is one. */
inline float modeRatio (int material, int i)
{
    const float n = (float) i;
    switch (material)
    {
        case Metal:                                                     // free bar: ((2n+3)/3.011)^2
            { const float k = (2.0f * n + 3.0f) / 3.0112f; return i == 0 ? 1.0f : k * k; }
        case Glass:                                                     // rim of a wine glass
            { const float k = n + 2.0f; return (k * k - 1.0f) * k / std::sqrt (k * k + 1.0f) / (6.0f / 2.23607f); }
        case Wood:                                                      // marimba bar, tuned 1 : 4 : 10
            return 1.0f + 1.5f * n + 1.5f * n * n;
        case Membrane:                                                  // drum head, zeros of Bessel functions
            {
                static constexpr float b[] = { 1.0f, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.501f,
                                               3.600f, 3.652f, 4.060f, 4.154f, 4.230f, 4.601f, 4.610f, 4.832f };
                return i < 16 ? b[i] : 4.832f + 0.21f * (n - 15.0f);
            }
        case Crystal: return (n + 1.0f) * std::sqrt (1.0f + 0.0006f * (n + 1.0f) * (n + 1.0f));   // stiff string
        case Void:    return 0.5f * (1.0f + 0.37f * n);
        default:      return 1.0f + 0.83f * n;                          // sticky: dull cluster
    }
}

struct MaterialTone { float decay, damp, tilt, gain; };
inline MaterialTone materialTone (int m)
{
    static constexpr MaterialTone t[kMaterials] = {
        { 1.3f, 0.45f, 0.35f, 1.0f },    // metal
        { 0.9f, 0.70f, 0.45f, 1.0f },    // glass
        { 0.18f, 0.80f, 0.70f, 1.35f },  // wood
        { 0.35f, 0.75f, 0.60f, 1.2f },   // membrane
        { 1.8f, 0.55f, 0.80f, 0.9f },    // crystal
        { 0.12f, 0.3f, 1.10f, 0.8f },    // void
        { 0.06f, 0.5f, 0.90f, 1.2f } };  // sticky
    return t[m];
}

/** A bank of decaying rotating phasors, one per mode. A strike adds energy straight into the state, so
    the pitch is exact, it can't blow up, and the arithmetic is laid out four modes at a time for SIMD. */
class ModalBank
{
public:
    void prepare (double sampleRate) { sr = (float) sampleRate; reset(); f0 = 0; }
    void reset() { re.fill (0); im.fill (0); energy = 0; ringing = false; }
    bool isRinging() const { return ringing; }
    float getEnergy() const { return energy; }
    float modeLevel (int i) const { return std::sqrt (re[(size_t) i] * re[(size_t) i] + im[(size_t) i] * im[(size_t) i]); }

    void configure (float freq, int mat, const Params& p)
    {
        if (freq == f0 && mat == material && p.warp == warp && p.decay == decay && p.modes == modes) return;
        if (p.modes < modes)
            for (int i = p.modes; i < modes; ++i) re[(size_t) i] = im[(size_t) i] = 0;
        f0 = freq; material = mat; warp = p.warp; decay = p.decay; modes = p.modes;

        const auto tone = materialTone (mat);
        const float base = decay * tone.decay * std::pow (261.6f / f0, 0.3f);
        for (int i = 0; i < modes; ++i)
        {
            const float ratio = std::pow (modeRatio (mat, i), 1.0f + warp * 0.6f);
            const float f = f0 * ratio;
            freqs[(size_t) i] = f;
            if (f > sr * 0.45f) { c[(size_t) i] = s[(size_t) i] = 0; continue; }
            const float t60 = std::max (0.01f, base * std::pow (ratio, -tone.damp));
            const float r = std::pow (10.0f, -3.0f / (t60 * sr));
            const float w = 2.0f * kPi * f / sr;
            c[(size_t) i] = r * std::cos (w);
            s[(size_t) i] = r * std::sin (w);
        }
    }

    /** force 0..~1.5, position 0..1 along the object, hardness 0..1 sets how many partials wake up. */
    void strike (float force, float position, float hardness, float panX)
    {
        const auto tone = materialTone (material);
        const float cutoff = 350.0f * std::pow (2.0f, 5.5f * clampf (hardness, 0.0f, 1.0f)) + f0;
        std::array<float, kMaxModes> amp {};
        float sum = 1.0e-6f;
        position = clampf (position, 0.04f, 0.96f);
        for (int i = 0; i < modes; ++i)
        {
            const float f = freqs[(size_t) i];
            if (f > sr * 0.45f) continue;
            const float a = std::sin (kPi * (float) (i + 1) * position) * std::pow (f / f0, -tone.tilt) * std::exp (-f / cutoff);
            amp[(size_t) i] = a;
            sum += a * a;
        }
        const float g = 0.5f * tone.gain * force / std::sqrt (sum) / (1.0f + 2.0f * std::sqrt (energy));
        for (int i = 0; i < modes; ++i) re[(size_t) i] += amp[(size_t) i] * g;

        const float a = (clampf (panX, -1, 1) * 0.85f + 1.0f) * kPi * 0.25f;
        targetL = std::cos (a) * 1.41421f;
        targetR = std::sin (a) * 1.41421f;
        if (! ringing) { gainL = targetL; gainR = targetR; }
        ringing = true;
        energy += g * g * sum;
    }

    /** Adds n (<= kTick) samples into l/r. */
    void process (float* l, float* r, int n)
    {
        alignas (16) float acc[kTick][4] = {};
        for (int m = 0; m < modes; m += 4)
        {
            alignas (16) float x[4], y[4], cc[4], ss[4];
            for (int k = 0; k < 4; ++k)
            {
                const auto j = (size_t) (m + k);
                x[k] = re[j]; y[k] = im[j]; cc[k] = c[j]; ss[k] = s[j];
            }
            for (int i = 0; i < n; ++i)
                for (int k = 0; k < 4; ++k)
                {
                    const float nx = x[k] * cc[k] - y[k] * ss[k];
                    y[k] = x[k] * ss[k] + y[k] * cc[k];
                    x[k] = nx;
                    acc[i][k] += y[k];
                }
            for (int k = 0; k < 4; ++k) { re[(size_t) (m + k)] = x[k]; im[(size_t) (m + k)] = y[k]; }
        }
        for (int i = 0; i < n; ++i)
        {
            const float v = acc[i][0] + acc[i][1] + acc[i][2] + acc[i][3];
            gainL += (targetL - gainL) * 0.004f;
            gainR += (targetR - gainR) * 0.004f;
            l[i] += v * gainL;
            r[i] += v * gainR;
        }
    }

    void updateEnergy()
    {
        energy = 0;
        for (int i = 0; i < modes; ++i) energy += re[(size_t) i] * re[(size_t) i] + im[(size_t) i] * im[(size_t) i];
        if (energy < 1.0e-9f) reset();
    }

private:
    std::array<float, kMaxModes> re {}, im {}, c {}, s {}, freqs {};
    float sr = 44100, f0 = 0, warp = 0, decay = 0, energy = 0;
    float gainL = 1, gainR = 1, targetL = 1, targetR = 1;
    int material = 0, modes = 0;
    bool ringing = false;
};

/** Tuned FM "zap": the pitch falls from N octaves up and lands on the played note. */
class Zap
{
public:
    void prepare (double sampleRate) { sr = (float) sampleRate; env = target = 0; }
    bool isActive() const { return env > 1.0e-4f || target > 0; }
    float level() const { return env; }
    float octave() const { return oct; }
    void stop() { env = target = 0; }

    void trigger (float force, float panX, const Params& p)
    {
        if (! isActive()) { phase = mod = 0; }
        target = std::max (env, std::min (1.0f, force));
        oct = p.zapDrop;
        const float a = (clampf (panX, -1, 1) * 0.85f + 1.0f) * kPi * 0.25f;
        gl = std::cos (a) * 1.41421f;  gr = std::sin (a) * 1.41421f;
    }

    void process (float* l, float* r, int n, float f0, const Params& p)
    {
        const float t = std::max (0.004f, p.zapTime * 0.001f) * sr;
        const float octK = std::exp (-4.0f / t), envK = std::exp (-5.0f / t);
        const float attack = 1.0f / (0.0007f * sr), nyq = sr * 0.45f;
        for (int i = 0; i < n; ++i)
        {
            if (target > 0) { env += attack; if (env >= target) { env = target; target = 0; } }
            else env *= envK;
            oct *= octK;
            const float f = std::min (f0 * std::exp2 (oct), sr * 0.3f);
            const float fm = std::min (f * p.fmRatio, sr * 0.3f);
            // Carson's rule: never let the sidebands reach Nyquist, so it stays clean without oversampling
            const float index = std::min (p.fmDepth * 7.0f * env, std::max (0.0f, (nyq - f) / fm - 1.0f));
            phase += f / sr;   phase -= std::floor (phase);
            mod += fm / sr;    mod -= std::floor (mod);
            const float v = 0.5f * env * std::sin (2.0f * kPi * phase + index * std::sin (2.0f * kPi * mod));
            gainL += (gl - gainL) * 0.01f;  gainR += (gr - gainR) * 0.01f;
            l[i] += v * gainL;
            r[i] += v * gainR;
        }
        if (target <= 0 && env < 1.0e-4f) env = 0;
    }

private:
    float sr = 44100, env = 0, target = 0, oct = 0, phase = 0, mod = 0;
    float gl = 1, gr = 1, gainL = 1, gainR = 1;
};
}

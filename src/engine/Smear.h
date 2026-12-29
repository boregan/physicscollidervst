#pragma once
#include "Types.h"
#include <vector>

namespace collider
{
/** Four slow modulation sources with three outputs each, all scaled to roughly -1..1. */
class Chaos
{
public:
    std::array<float, 3> out {};

    void reset() { lx = 0.6f; ly = 0.4f; lz = 24; rx = 1; ry = 1; rz = 0; a1 = 2.0f; a2 = 2.6f; w1 = w2 = 0; phase = 0; }

    void step (int type, float seconds)
    {
        switch (type)
        {
            case 0:
                integrate (seconds, 0.004f, [this] (float dt)
                {
                    const float dx = 10.0f * (ly - lx), dy = lx * (28.0f - lz) - ly, dz = lx * ly - 2.6667f * lz;
                    lx += dx * dt; ly += dy * dt; lz += dz * dt;
                });
                set (lx / 20.0f, ly / 27.0f, (lz - 25.0f) / 24.0f);
                break;
            case 1:
                integrate (seconds * 5.0f, 0.01f, [this] (float dt)
                {
                    const float dx = -ry - rz, dy = rx + 0.2f * ry, dz = 0.2f + rz * (rx - 5.7f);
                    rx += dx * dt; ry += dy * dt; rz += dz * dt;
                });
                set (rx / 12.0f, ry / 11.0f, rz / 12.0f - 0.6f);
                break;
            case 2:
                integrate (seconds * 2.0f, 0.004f, [this] (float dt)
                {
                    constexpr float g = 9.81f;
                    const float d = a1 - a2, den = 3.0f - std::cos (2.0f * d);
                    const float t1 = (-3.0f * g * std::sin (a1) - g * std::sin (a1 - 2.0f * a2)
                                      - 2.0f * std::sin (d) * (w2 * w2 + w1 * w1 * std::cos (d))) / den;
                    const float t2 = (2.0f * std::sin (d) * (2.0f * w1 * w1 + 2.0f * g * std::cos (a1) + w2 * w2 * std::cos (d))) / den;
                    w1 = clampf (w1 + t1 * dt, -15, 15); w2 = clampf (w2 + t2 * dt, -15, 15);
                    a1 += w1 * dt; a2 += w2 * dt;
                    // Euler slowly gains or loses energy; if the arms nearly stop, kick them again
                    if (std::abs (w1) + std::abs (w2) < 0.01f && std::cos (a1) > 0.95f) w2 += 6.0f;
                });
                set (0.5f * (std::sin (a1) + std::sin (a2)), -0.5f * (std::cos (a1) + std::cos (a2)), std::sin (a2));
                break;
            default:
                phase += seconds * 0.5f; phase -= std::floor (phase);
                set (std::sin (2 * kPi * phase), std::cos (2 * kPi * phase), std::sin (4 * kPi * phase));
                break;
        }
    }

private:
    float lx, ly, lz, rx, ry, rz, a1, a2, w1, w2, phase;

    void set (float a, float b, float c) { out = { clampf (a, -1, 1), clampf (b, -1, 1), clampf (c, -1, 1) }; }

    template <typename Fn> static void integrate (float t, float maxStep, Fn&& fn)
    {
        const int n = std::max (1, (int) std::ceil (t / maxStep));
        for (int i = 0; i < n; ++i) fn (t / (float) n);
    }
public:
    Chaos() { reset(); }
};

/** Eight-line feedback delay network. Chaos bends the line lengths, which smears pitch and space. */
class Smear
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        int size = 1;
        while (size < (int) (sr * 0.4f)) size <<= 1;
        mask = size - 1;
        for (auto& b : buffers) b.assign ((size_t) size, 0.0f);
        reset();
    }

    void reset()
    {
        for (auto& b : buffers) std::fill (b.begin(), b.end(), 0.0f);
        lp.fill (0); hpL = hpR = 0; pos = 0; first = true; level = 0;
    }

    struct Settings { float mix, space, atmosphere, entropy; };

    void update (const Settings& p, const std::array<float, 3>& chaos)
    {
        static constexpr float ms[lines] = { 7.13f, 9.71f, 12.37f, 15.19f, 18.97f, 23.39f, 28.73f, 35.93f };
        const float scale = 0.3f + 4.7f * p.space * p.space;
        const float t60 = 0.15f * std::exp (4.4f * p.space);
        const float depth = p.entropy * p.entropy * 0.45f;
        for (size_t i = 0; i < lines; ++i)
        {
            const float base = ms[i] * 0.001f * scale;
            const float m = chaos[i % 3] * (i & 1 ? -1.0f : 1.0f);
            target[i] = clampf (base * (1.0f + depth * m), 0.0005f, 0.38f) * sr;
            fb[i] = std::pow (10.0f, -3.0f * base / t60);
            if (first) delay[i] = target[i];
        }
        first = false;
        damp = 0.06f + 0.9f * p.atmosphere * p.atmosphere;
        damp = 1.0f - std::pow (1.0f - std::min (damp, 0.96f), 44100.0f / sr);
        wetT = std::sin (p.mix * kPi * 0.5f);
        dryT = std::cos (p.mix * kPi * 0.5f);
        glide = 1.0f - std::exp (-1.0f / (0.05f * sr));
        hpK = 1.0f - std::exp (-2.0f * kPi * 70.0f / sr);
    }

    void process (float* l, float* r, int n)
    {
        float peak = 0;
        for (int i = 0; i < n; ++i)
        {
            wet += (wetT - wet) * 0.002f;  dry += (dryT - dry) * 0.002f;
            hpL += (l[i] - hpL) * hpK;     hpR += (r[i] - hpR) * hpK;
            const float inL = l[i] - hpL, inR = r[i] - hpR;

            std::array<float, lines> v;
            float sum = 0;
            for (size_t k = 0; k < lines; ++k)
            {
                delay[k] += (target[k] - delay[k]) * glide;
                const int whole = (int) delay[k];
                const float frac = delay[k] - (float) whole;
                const auto& b = buffers[k];
                const float a = b[(size_t) ((pos - whole) & mask)], c = b[(size_t) ((pos - whole - 1) & mask)];
                lp[k] += (a + (c - a) * frac - lp[k]) * damp;
                v[k] = lp[k] * fb[k];
                sum += v[k];
            }
            sum *= 2.0f / (float) lines;                       // Householder reflection: lossless mixing
            pos = (pos + 1) & mask;
            float oL = 0, oR = 0;
            for (size_t k = 0; k < lines; ++k)
            {
                buffers[k][(size_t) pos] = v[k] - sum + ((k & 1) ? inR : inL) * 0.5f;
                const float sign = (k & 2) ? -1.0f : 1.0f;
                ((k & 1) ? oR : oL) += lp[k] * sign;
            }
            peak = std::max (peak, std::abs (oL * wet));
            l[i] = l[i] * dry + oL * wet * 0.9f;
            r[i] = r[i] * dry + oR * wet * 0.9f;
        }
        level = std::max (peak, level * 0.995f);
    }

    float level = 0;

private:
    static constexpr size_t lines = 8;
    std::array<std::vector<float>, lines> buffers;
    std::array<float, lines> delay {}, target {}, fb {}, lp {};
    float sr = 44100, damp = 0.5f, wet = 0, dry = 1, wetT = 0, dryT = 1, glide = 0.001f, hpL = 0, hpR = 0, hpK = 0.01f;
    int pos = 0, mask = 0;
    bool first = true;
};
}

#pragma once
#include "Types.h"

namespace collider
{
/** How a hat or a clap is made: a flurry of noise and metal bursts with a tail, through a band that dulls as it falls, over a small thump. */
struct Burst
{
    float metal, metalHz;                      // blend of six clashing squares against noise, and where they sit
    float hits, gapMs, burstMs;                // the flurry
    float tail, tailMs, gateMs;                // what rings on after it, and where an old sampler would cut it off
    float cut, sweepOct, sweepMs, q, top;      // band centre, how far it starts above that, and the roof
    float body, bodyHz, bodyMs, click;
    float gain;
};

class BurstVoice
{
public:
    void trigger (const Burst& kind, float rate, float pitch, float length, float zap, float bright, uint32_t seed)
    {
        b = &kind; sr = rate; rng = Rng (seed);
        ratio = pitch;
        sweepOct = b->sweepOct * zap;
        bodyOct = 1.2f * zap;
        shine = std::exp2 (bright);
        const auto k = [this] (float ms) { return std::exp (-6.9f / (std::max (0.5f, ms) * 0.001f * sr)); };
        kBurst = k (b->burstMs * std::sqrt (length)); kTail = k (b->tailMs * length); kBody = k (b->bodyMs * length);
        kSweep = k (b->sweepMs); kClick = k (1.5f); kDrop = k (18.0f); kGate = k (9.0f);
        burst = 1; tail = b->tail; body = b->body; sweep = drop = click = gate = 1; attack = 0;
        left = (int) (b->hits + 0.5f) - 1;
        wait = nextGap();
        gateAt = (int) (b->gateMs * length * 0.001f * sr);
        age = countdown = 0;
        phase = 0;
        for (auto& v : cluster) v = rng.next();
        s1 = s2 = s3 = s4 = lp1 = lp2 = 0;
        boost = std::sqrt (sr / 48000.0f);
    }

    /** Envelope height, for meters and for knowing when it is over. */
    float level() const { return left > 0 ? 1.0f : std::max (std::max (burst, tail), body) * gate; }

    float process (float patch)
    {
        if (--countdown < 0) control();
        ++age;
        if (left > 0 && --wait <= 0) { burst = 1; attack = 0; --left; wait = nextGap(); }
        burst *= kBurst; tail *= kTail; body *= kBody; click *= kClick;
        attack = std::min (1.0f, attack + attackStep);
        if (age > gateAt) gate *= kGate;

        float x = rng.bipolar() * boost * (1.0f - b->metal);
        if (b->metal > 0.01f)
        {
            static constexpr float ratios[6] = { 1.0f, 1.4471f, 1.617f, 1.9265f, 2.5028f, 2.6637f };
            float c = 0;
            for (size_t i = 0; i < 6; ++i)
            {
                auto& p = cluster[i];
                p += metalStep * ratios[i]; p -= std::floor (p);
                c += p < 0.5f ? 1.0f : -1.0f;
            }
            x += c * 0.35f * b->metal;
        }
        x *= (std::max (burst * attack, tail) + b->click * click) * (1.0f + patch);

        x = band (x, s1, s2) ; x = band (x, s3, s4);
        lp1 += (x - lp1) * roof; lp2 += (lp1 - lp2) * roof;

        phase += bodyStep * (1.0f + 0.5f * patch); phase -= std::floor (phase);
        return (lp2 * 2.0f + std::sin (2.0f * kPi * phase) * body) * gate * b->gain;
    }

private:
    int nextGap() { return (int) (b->gapMs * (0.8f + 0.4f * rng.next()) * 0.001f * sr); }
    float band (float x, float& a, float& c) const
    {
        const float v3 = x - c, v1 = a1 * a + a2 * v3, v2 = c + a2 * a + a3 * v3;
        a = 2.0f * v1 - a; c = 2.0f * v2 - c;
        return v1 * kq;
    }
    void control()
    {
        countdown = 7;
        for (int i = 0; i < 8; ++i) { sweep *= kSweep; drop *= kDrop; }
        const float f = clampf (b->cut * ratio * shine * std::exp2 (sweepOct * sweep), 60, std::min (17000.0f, sr * 0.4f));
        const float g = std::tan (kPi * f / sr);
        kq = 1.0f / b->q;
        a1 = 1.0f / (1.0f + g * (g + kq)); a2 = g * a1; a3 = g * a2;
        roof = 1.0f - std::exp (-2.0f * kPi * std::min (b->top * shine, sr * 0.4f) / sr);
        metalStep = std::min (0.15f, b->metalHz * ratio / sr);
        bodyStep = b->bodyHz * ratio * std::exp2 (bodyOct * drop) / sr;
        attackStep = 1.0f / (0.0003f * sr);
    }

    const Burst* b = nullptr;
    Rng rng;
    float sr = 192000, ratio = 1, sweepOct = 0, bodyOct = 0, shine = 1, boost = 1;
    float kBurst = 0, kTail = 0, kBody = 0, kSweep = 0, kClick = 0, kDrop = 0, kGate = 0;
    float burst = 0, tail = 0, body = 0, sweep = 0, drop = 0, click = 0, gate = 0, attack = 0, attackStep = 1;
    float phase = 0, bodyStep = 0, metalStep = 0, roof = 1, a1 = 0, a2 = 0, a3 = 0, kq = 1;
    float s1 = 0, s2 = 0, s3 = 0, s4 = 0, lp1 = 0, lp2 = 0;
    std::array<float, 6> cluster {};
    int left = 0, wait = 0, gateAt = 0, age = 0, countdown = 0;
};
}

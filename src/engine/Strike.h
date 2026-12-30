#pragma once
#include "Types.h"

namespace collider
{
/** Things being hit, scraped and dropped: ringing modes, a noise or grain layer, and a short tuned tube. */
struct Strike
{
    float hz;                                      // pitch of the first mode
    float ratio[5], amp[5], ms[5];                 // the modes
    float glide, glideMs;                          // octaves above (or below) where the pitch starts
    float click;                                   // the stick
    float noise, noiseHz, noiseQ, noiseOct, noiseMs;
    int shape;                                     // noise: 0 falls away, 1 swells backwards, 2 shakes there and back
    float grainHz, grainOct;                       // above 0, the noise breaks into grains whose rate drifts by this much
    float tube, tubeHz;                            // feedback and pitch
    float crush;                                   // hold rate in Hz, 0 for none
    float drive, gain;
};

class StrikeVoice
{
public:
    void trigger (const Strike& s, float oversampledRate, float pitch, float length, float zap, float bright, uint32_t seed)
    {
        k = &s; sr = oversampledRate; mul = pitch; rng = Rng (seed);
        for (size_t i = 0; i < 5; ++i) { phase[i] = 0; ring[i] = s.amp[i]; kRing[i] = decay (s.ms[i] * length); }
        glide = s.glide * (0.4f + 0.6f * zap); kGlide = decay (s.glideMs * 2.5f);
        click = s.click; kClick = decay (6);
        noiseTime = 0; noiseLength = std::max (0.004f, s.noiseMs * 0.001f * (s.shape == 1 ? 1.0f : length));
        noiseOct = s.noiseOct * (0.4f + 0.6f * zap); tilt = std::exp2 (bright);
        grain = 1; grainLevel = 0; kGrain = decay (3.5f);
        tube.fill (0); tubeAt = 0; tubeLp = 0; tubeEnergy = 0;
        held = 0; hold = 1; ic1 = ic2 = 0; nz = 0; env = 1; countdown = 0;
        boost = std::sqrt (sr / 48000.0f);
        attack = 0;
        kFollow = decay (90);
    }
    float level() const { return env; }

    float process (float patch)
    {
        if (--countdown < 0) control();
        float x = 0;
        for (size_t i = 0; i < 5; ++i)
        {
            if (ring[i] < 1.0e-5f) continue;
            ring[i] *= kRing[i];
            phase[i] += step * k->ratio[i]; phase[i] -= std::floor (phase[i]);
            const float t = phase[i] + patch * 0.4f, w = t - std::floor (t + 0.5f), y = w * (8.0f - 16.0f * std::abs (w));
            x += y * (0.775f + 0.225f * std::abs (y)) * ring[i];
        }
        attack = std::min (1.0f, attack + 1.0f / (0.0005f * sr));
        x *= attack;

        const float white = rng.bipolar();
        click *= kClick;
        nz += (white - nz) * clickK;
        x += nz * click * boost;

        if (k->noise > 0)
        {
            noiseTime += 1.0f / sr;
            float source = white * boost;
            if (k->grainHz > 0)
            {
                grain += grainStep;
                if (grain >= 1) { grain -= 1.0f + 0.5f * rng.bipolar(); grainLevel = 0.5f + 0.5f * rng.next(); }
                grainLevel *= kGrain;
                source *= grainLevel * 2.0f;
            }
            const float v3 = source * noiseEnv - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
            x += v1 * kq * k->noise;
        }
        if (k->tube > 0)
        {
            const float back = tube[(size_t) ((tubeAt - tubeLength) & (tubeSize - 1))];
            tubeLp += (back - tubeLp) * tubeK;
            x += tubeLp * k->tube;
            tubeAt = (tubeAt + 1) & (tubeSize - 1);
            tube[(size_t) tubeAt] = x;
        }
        if (k->crush > 0)
        {
            hold += k->crush * tilt / sr;
            if (hold >= 1) { hold -= 1; held = std::round (x * 24.0f) / 24.0f; }
            x = held * 0.75f + x * 0.25f;
        }
        x = std::tanh (x * k->drive) * k->gain;
        env = std::max (std::abs (x), env * kFollow);
        // A swell is silent at first; it is not finished until its time is up
        if (k->noise > 0 && noiseTime < noiseLength) env = std::max (env, 0.001f);
        return x;
    }

private:
    float decay (float ms) const { return std::exp (-6.9f / (std::max (0.5f, ms) * 0.001f * sr)); }
    void control()
    {
        countdown = 15;
        for (int i = 0; i < 16; ++i) glide *= kGlide;
        const float hz = std::min (k->hz * mul * std::exp2 (glide), 0.08f * sr);
        step = hz / sr;
        const float t = noiseTime / noiseLength;
        switch (k->shape)
        {
            case 1:  noiseEnv = t < 1 ? t * t * t : std::exp (-(t - 1) * noiseLength / 0.004f); break;
            case 2:  noiseEnv = 0.45f * std::exp (-square ((t - 0.18f) / 0.11f)) + std::exp (-square ((t - 0.62f) / 0.13f)); break;
            default: noiseEnv = std::exp (-4.0f * t); break;
        }
        const float cut = clampf (k->noiseHz * std::sqrt (mul) * tilt * std::exp2 (noiseOct * std::min (1.0f, t)), 60, std::min (16000.0f, 0.3f * sr));
        const float g = std::tan (kPi * cut / sr);
        kq = 1.0f / k->noiseQ;
        a1 = 1.0f / (1.0f + g * (g + kq)); a2 = g * a1; a3 = g * a2;
        grainStep = k->grainHz * std::exp2 (k->grainOct * std::min (1.0f, t)) / sr;
        clickK = 1.0f - std::exp (-2.0f * kPi * 6500.0f * tilt / sr);
        tubeK = 1.0f - std::exp (-2.0f * kPi * 5200.0f / sr);
        if (k->tube > 0) tubeLength = std::min (tubeSize - 2, std::max (8, (int) (sr / (k->tubeHz * mul * std::exp2 (glide)))));
    }
    static float square (float v) { return v * v; }

    static constexpr int tubeSize = 4096;
    const Strike* k = nullptr;
    Rng rng;
    std::array<float, 5> phase {}, ring {}, kRing {};
    std::array<float, tubeSize> tube {};
    int tubeAt = 0, tubeLength = 100, countdown = 0;
    float sr = 192000, mul = 1, glide = 0, kGlide = 0, click = 0, kClick = 0, noiseTime = 0, noiseLength = 0.1f, noiseOct = 0, noiseEnv = 0, tilt = 1;
    float grain = 0, grainLevel = 0, kGrain = 0, grainStep = 0, tubeLp = 0, tubeK = 1, tubeEnergy = 0, held = 0, hold = 0, ic1 = 0, ic2 = 0;
    float a1 = 0, a2 = 0, a3 = 0, kq = 1, nz = 0, env = 0, boost = 1, attack = 0, kFollow = 0, clickK = 1, step = 0;
};

/** Knock and Warp are built entirely from these. */
inline const Strike& strike (bool warp, int kind)
{
    //              hz    ratios                          amps                          decays, ms                  glide      click noise: level hz q oct ms    shape grain      tube       crush drive gain
    static constexpr Strike knock[6] = {
        /* Knock  */ { 172, { 1, 1.59f, 2.14f, 2.9f, 4.1f }, { 1, .42f, .25f, .12f, .06f }, { 210, 110, 70, 40, 22 }, .42f, 14,  .55f, .25f, 1500, .8f, -.6f, 22, 0, 0, 0,     0, 100,    0, 1.5f, .80f },
        /* Wood   */ { 610, { 1, 2.57f, 4.95f, 7.1f, 9.3f }, { 1, .55f, .22f, .1f, .05f },  { 85, 42, 20, 12, 8 },    .10f, 5,   .60f, .20f, 2600, 1, -.4f, 10, 0, 0, 0,      0, 100,    0, 1.4f, .72f },
        /* Tabla  */ { 236, { 1, 2.0f, 3.01f, 4.02f, 5.1f }, { 1, .5f, .34f, .2f, .1f },    { 260, 170, 110, 60, 35 },-.38f, 48, .45f, .35f, 2100, .9f, -.8f, 16, 0, 0, 0,    0, 100,    0, 1.3f, .74f },
        /* Rim    */ { 455, { 1, 1.72f, 3.43f, 5.2f, 7.7f }, { .9f, .8f, .4f, .2f, .1f },   { 38, 30, 18, 10, 7 },    .15f, 4,   1.2f, .60f, 2900, .9f, -.5f, 14, 0, 0, 0,    .35f, 830, 0, 2.0f, .66f },
        /* Shaker */ { 400, { 1, 1, 1, 1, 1 }, {}, { 1, 1, 1, 1, 1 },                                               0, 5,      0,    1.9f, 5600, .9f, .3f, 120, 2, 900, .5f,  0, 100,    0, 1.6f, .55f },
        /* Tin    */ { 505, { 1, 1.51f, 2.28f, 3.17f, 4.77f }, { .7f, .8f, .6f, .5f, .3f }, { 120, 150, 90, 70, 45 }, .06f, 8,   .80f, .30f, 4200, 1, -.5f, 18, 0, 0, 0,     .30f, 317, 14000, 1.8f, .50f } };
    static constexpr Strike warp6[6] = {
        /* Warp    */ { 150, { 1, 1.414f, 2.7f, 1, 1 }, { 1, .5f, .2f, 0, 0 }, { 260, 160, 90, 1, 1 },              3.1f, 44,  .20f, .30f, 3000, 2, -2.2f, 90, 0, 0, 0,      0, 100,    9000, 2.0f, .58f },
        /* Zip     */ { 400, { 1, 1, 1, 1, 1 }, {}, { 1, 1, 1, 1, 1 },                                              0, 5,      .30f, 3.4f, 1300, 2.2f, 1.7f, 150, 0, 34, 3.2f, .45f, 640, 0, 5.0f, .85f },
        /* Suck    */ { 400, { 1, 1, 1, 1, 1 }, {}, { 1, 1, 1, 1, 1 },                                              0, 5,      0,    2.2f, 700, 1.4f, 2.6f, 107, 1, 0, 0,     .30f, 210, 0, 1.8f, .60f },
        /* Spring  */ { 300, { 1, 1, 1, 1, 1 }, {}, { 1, 1, 1, 1, 1 },                                              .9f, 70,   2.4f, .80f, 1700, 1.2f, -1, 30, 0, 0, 0,     .965f, 128, 0, 1.6f, .62f },
        /* Crumble */ { 210, { 1, 1.83f, 1, 1, 1 }, { .5f, .3f, 0, 0, 0 }, { 50, 30, 1, 1, 1 },                     .8f, 12,   .50f, 3.6f, 1900, 1.1f, -1.6f, 230, 0, 240, -3, 0, 100,   7000, 3.2f, .72f },
        /* Gulp    */ { 265, { 1, 2.02f, 1, 1, 1 }, { 1, .18f, 0, 0, 0 }, { 150, 70, 1, 1, 1 },                     -1.7f, 34, .15f, .15f, 1100, 1.5f, 1, 30, 0, 0, 0,        0, 100,    0, 1.5f, .78f } };
    return (warp ? warp6 : knock)[kind];
}
}

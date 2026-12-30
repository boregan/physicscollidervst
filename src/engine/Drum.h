#pragma once
#include "Scene.h"
#include "Burst.h"
#include "Sample.h"
#include "Strike.h"

namespace collider
{
/** Sine of a phase in cycles. Accurate to about 0.1 %, and far cheaper than std::sin. */
inline float sine (float phase)
{
    const float t = phase - std::floor (phase + 0.5f);
    const float y = t * (8.0f - 16.0f * std::abs (t));
    return y * (0.775f + 0.225f * std::abs (y));
}

/** How one drum is patched: complex oscillator, folder, then a low-pass gate or band/high-pass filter. */
struct Recipe
{
    float hz, ratio, index, sweep, sweepMs, decayMs, modMs;   // tone
    float noise, noiseMs, metal, stepHz;                      // noise burst, metallic cluster, random-step rate
    float cut, cutOct, res; int filter;                       // 0 low-pass gate, 1 band, 2 high
    float gain; bool tuned;
};
inline const Recipe& recipe (int s, int kind)
{
    static constexpr Recipe r[kSounds] = {
        //            hz    ratio  index sweep swMs  decMs modMs noise nMs  metal step  cut    oct  res   f  gain  tuned
/* Boom    */ { 49,   1.0f, 0.2f, 3.1f, 20,  260,  14,  0.18f, 4,  0,    0,   1100,  3.6f, 0.1f, 0, 1.15f, false },
        /* Zap     */ { 262,  2.0f, 0.7f, 3.4f, 42,  210,  70,  0.00f, 4,  0,    0,   1800,  3.6f, 0.45f,0, 0.70f, true },   // sugary laser
        /* Crack   */ { 210,  1.7f, 0.6f, 1.6f, 9,   115,  20,  1.15f, 85, 0,    0,   3500,  1.0f, 0.35f,1, 1.25f, false },  // crisp, woody snap
        /* Tick    */ { 620,  1.0f, 0.0f, 0.2f, 8,   34,   15,  0.55f, 22, 0.8f, 0,   8600,  0.0f, 0.2f, 2, 1.70f, false },
        /* Spray   */ { 700,  2.0f, 0.8f, 1.2f, 90,  210,  150, 0.80f, 190,0.3f, 0,   6200,  1.0f, 0.45f,1, 0.80f, false },  // fizz
        /* Bleep   */ { 392,  2.0f, 0.7f, 0.3f, 8,   230,  60,  0.00f, 4,  0,    0,    900,  4.0f, 0.4f, 0, 0.70f, true },   // boiled-sweet pluck
        /* Squelch */ { 98,   1.0f, 1.0f, 0.8f, 26,  210,  120, 0.00f, 4,  0,    0,    260,  4.8f, 0.84f,0, 0.70f, true },   // gummy
        /* Clang   */ { 523,  3.5f, 0.9f, 0.1f, 10,  480,  130, 0.03f, 4,  0,    0,   2600,  1.0f, 0.3f, 0, 0.95f, true },   // glass
        /* Bubble  */ { 440,  1.0f, 0.4f, 1.0f, 70,  190,  80,  0.00f, 4,  0,    34,  2200,  2.4f, 0.5f, 0, 0.65f, true },
        /* Drop    */ { 49,   1.0f, 0.35f,0.9f, 55,  620,  90,  0.00f, 4,  0,    0,    420,  2.8f, 0.3f, 0, 1.05f, true },    // rubber sub
        /* Knock   */ { 172,  1.0f, 0.0f, 0.0f, 10,  100,  10,  0.00f, 4,  0,    0,   1000,  1.0f, 0.1f, 0, 1.00f, false },  // both built from Strike
        /* Warp    */ { 150,  1.0f, 0.0f, 0.0f, 10,  100,  10,  0.00f, 4,  0,    0,   1000,  1.0f, 0.1f, 0, 1.00f, false } };
    //              hz    ratio  index sweep swMs  decMs modMs noise nMs  metal step  cut    oct  res   f  gain  tuned
    static constexpr Recipe candy[4][2] = {
        { { 523,  1.0f, 0.3f, 2.2f, 16,  120,  40,  0.10f, 5,  0,    0,   3200,  3.0f, 0.5f, 0, 0.72f, true },     // Zap: Sherbet, a quick fizzing ping
          { 330,  1.0f, 0.2f,-1.9f, 38,  150,  60,  0.00f, 4,  0,    0,   2400,  3.0f, 0.4f, 0, 0.80f, true } },   // Zap: Chirp, swoops up instead of down
        { { 196,  1.0f, 1.1f, 0.2f, 12,  300,  90,  0.00f, 4,  0,    0,    700,  3.6f, 0.35f,0, 0.85f, true },     // Bleep: Toffee, soft and chewy
          { 262,  3.0f, 1.3f, 0.5f, 30,  190,  45,  0.00f, 4,  0,    0,   1200,  3.8f, 0.6f, 0, 0.72f, true } },   // Bleep: Jelly, wobbly and hollow
        { { 698,  2.76f,0.8f, 0.0f, 10,  700,  220, 0.00f, 4,  0,    0,   3400,  1.2f, 0.2f, 0, 0.80f, true },     // Clang: Chime
          { 880,  1.41f,1.2f, 0.4f, 6,   70,   18,  0.12f, 3,  0,    0,   4200,  1.6f, 0.3f, 0, 1.05f, true } },   // Clang: Marble, two glass balls touching
        { { 587,  1.0f, 0.5f, 0.6f, 60,  170,  60,  0.25f, 60, 0,    72,  3600,  2.0f, 0.5f, 0, 0.72f, true },     // Bubble: Fizz
          { 520,  1.0f, 0.1f,-1.4f, 26,  85,   30,  0.00f, 4,  0,    0,   3000,  2.4f, 0.3f, 0, 0.95f, true } } }; // Bubble: Drip
    if (kind > 0)
    {
        if (s == Zap)    return candy[0][kind - 1];
        if (s == Bleep)  return candy[1][kind - 1];
        if (s == Clang)  return candy[2][kind - 1];
        if (s == Glitch) return candy[3][kind - 1];
    }
    return r[s];
}

/** Burst-built kinds of Crack and Tick, or null when the drum is made by the oscillator above.
    Each was fitted to the average of a family of real one-shots, not to any single recording. */
inline const Burst* burst (int s, int kind)
{
    //               metal   Hz   hits gap  burst  tail  tailMs gate   cut   sweep swMs  q     top   body  bodyHz bodyMs click gain
    static constexpr Burst cracks[] = {
        /* Tight  */ { 0.1417f, 518.5f, 1, 5.871f, 12.52f, 0.3021f, 345.4f, 72.58f, 1889, 0.01052f, 9.951f, 0.4013f, 1.468e+04f, 0.6275f, 281.6f, 20.11f, 2.455f, 1.072f },
        /* Clap   */ { 0.1665f, 383, 5, 8.503f, 8.271f, 0.5476f, 346.5f, 135, 1270, 1.7f, 14, 0.4171f, 1.074e+04f, 0.2118f, 290.8f, 89.24f, 0.5458f, 1.135f },
        /* Loose  */ { 0.1936f, 535.7f, 5, 9.639f, 16.03f, 0.6893f, 362, 216.6f, 1307, 0.8288f, 31.44f, 0.4515f, 1.311e+04f, 0.2509f, 242.9f, 74.27f, 1.651f, 0.902f },
        /* Flam   */ { 0.1077f, 593.1f, 6, 13.12f, 40.73f, 0.7763f, 335.7f, 196.9f, 1018, 0.5102f, 14.34f, 0.462f, 1.271e+04f, 0.2243f, 181.2f, 16.9f, 0.9847f, 0.933f } };
    static constexpr Burst ticks[] = {
        /* Pin    */ { 0.3496f, 580.9f, 3, 8.15f, 59.3f, 0.1884f, 561.5f, 239.8f, 6050, 0.3349f, 35.36f, 1.001f, 1.545e+04f, 0.1488f, 278.2f, 25.36f, 1.397f, 0.75f },
        /* Crisp  */ { 0.7146f, 319.7f, 2, 8.332f, 26.46f, 0.8241f, 216.9f, 191, 7745, 0.5934f, 17.52f, 0.6935f, 1.567e+04f, 0.06097f, 252.3f, 29.5f, 1.588f, 0.861f },
        /* Grain  */ { 0.5614f, 315.4f, 3, 11.21f, 17.69f, 0.6216f, 465.1f, 212.8f, 7940, 0.9368f, 18.43f, 0.8264f, 5182, 0.0862f, 275.5f, 7.232f, 2.067f, 1.95f },
        /* Long   */ { 0.8464f, 316.1f, 3, 9.398f, 37.31f, 0.8373f, 598, 227.4f, 9601, 0.5997f, 5.414f, 0.6351f, 8717, 0.05692f, 233.8f, 37.53f, 0.991f, 0.891f },
        /* Open   */ { 0.5588f, 305.2f, 2, 6.922f, 4.983f, 0.7126f, 827.2f, 221.2f, 6701, 0.9609f, 19.07f, 0.507f, 5766, 0.1118f, 388.3f, 19.28f, 0.117f, 0.733f } };
    if (kind == 0) return nullptr;
    return s == Crack ? &cracks[kind - 1] : s == Tick ? &ticks[kind - 1] : nullptr;
}

struct Macros { float zap = 0.5f, fold = 0.35f, length = 0.5f; };

/** One monophonic drum. Runs at the oversampled rate; process() is called once per oversampled sample. */
class Drum
{
public:
    void prepare (float oversampledRate) { sr = oversampledRate; kill(); }
    void kill() { amp = mod = sweep = noiseEnv = 0; attack = 1; take.kill(); synth = false; ic1 = ic2 = nz1 = last = residual = 0; active = false; }
    bool isActive() const { return active; }
    float level() const { return std::max (synth ? amp : 0.0f, take.isPlaying() ? take.level() : 0.0f); }
    float output() const { return last; }

    void trigger (const Object& o, const Event& e, const Macros& m, float transpose, uint32_t seed, const SamplePtr& sample = {})
    {
        r = &recipe (o.sound, o.kind);
        snap = burst (o.sound, o.kind);
        hit = o.sound == Knock || o.sound == Warp ? &strike (o.sound == Warp, o.kind) : nullptr;
        thump = o.sound == Boom && o.kind > 0;
        static constexpr float penta[] = { -12, -9, -7, -5, -2, 0, 3, 5, 7, 10, 12 };
        const float reach = o.spread * 5.49f;
        const int degree = (int) std::lround (clampf ((e.along * 2.0f - 1.0f) * reach, -5, 5));
        const float semis = o.pitch + e.pitch + penta[degree + 5] + (r->tuned ? transpose : 0.0f);
        hz = clampf (r->hz * std::exp2 (semis / 12.0f), 12.0f, 9000.0f);

        const float len = std::exp2 ((o.decay - 0.5f) * 5.0f + (m.length - 0.5f) * 4.0f) * (0.8f + 0.2f * e.velocity);
        const float zap = clampf (o.zap * 2.0f * (0.25f + 1.5f * m.zap), 0.0f, 2.6f);
        sweepOct = std::min (r->sweep * zap, std::log2 (std::min (15000.0f, sr * 0.2f) / hz));
        index = r->index * (0.35f + 0.65f * zap) * (0.6f + 0.8f * e.timbre + 0.3f * e.velocity);
        fold = 1.0f + 5.0f * o.fold * o.fold + 4.5f * m.fold * m.fold * (0.3f + o.fold) + 0.8f * e.timbre * (o.fold + m.fold);
        trim = 1.0f / (0.72f + 0.28f * fold);
        gain = r->gain * e.velocity * e.velocity * o.level * o.level * 1.6f;

        auto k = [this] (float ms) { return std::exp (-6.9f / (std::max (1.0f, ms) * 0.001f * sr)); };
        kAmp = k (r->decayMs * len * 2.0f);
        kMod = k (r->modMs * len * 2.0f);
        kSweep = k (r->sweepMs * (0.6f + 0.8f * zap) * 2.2f);
        kNoise = k (r->noiseMs * len * 1.6f);
        kResidual = k (4.0f);
        attackStep = 1.0f / (0.0004f * sr);

        if (snap != nullptr)
            voice.trigger (*snap, sr, std::exp2 (semis / 12.0f), len, zap, (e.timbre - 0.15f) * 0.5f, seed);

        if (hit != nullptr) struck.trigger (*hit, sr, std::exp2 (semis / 12.0f), len, zap, (e.timbre - 0.15f) * 0.5f, seed);
        if (thump)
        {
            // Two falls in pitch, one for the knock and one for the chest, over a body that holds and then lets go
            time = 0; thumpLength = (o.kind == 2 ? 0.065f : 0.17f) * std::pow (len, 0.7f); thumpZap = zap;
            thumpHz = (o.kind == 2 ? 57.0f : 47.0f) * std::exp2 ((o.pitch + e.pitch) / 12.0f);
            gain = (o.kind == 2 ? 1.05f : 0.95f) * std::pow (e.velocity, 0.7f) * o.level * o.level * 1.4f; thumpNoise = 0;
        }

        const bool sampled = sample != nullptr && ! sample->data.empty();
        const float mix = sampled ? clampf (o.blend, 0, 1) : 1.0f;
        synth = mix > 0.001f;
        gain *= std::sin (mix * kPi * 0.5f);
        if (sampled && mix < 0.999f)
        {
            static constexpr float loud[kSounds] = { 1.0f, 0.5f, 0.75f, 0.36f, 0.36f, 0.5f, 0.5f, 0.5f, 0.5f, 0.9f, 0.42f, 0.42f };
            takeGain = loud[o.sound] * std::cos (mix * kPi * 0.5f) * std::pow (e.velocity, 1.4f) * o.level * o.level * 1.6f;
            const float more = std::max (0.0f, m.fold - 0.4f);
            takeFold = 1.0f + 5.0f * o.fold * o.fold + 5.0f * more * more;
            take.trigger (sample, sr, std::exp2 ((o.pitch + e.pitch + penta[degree + 5]) / 12.0f), len, zap, e.velocity);
        }
        else take.kill();

        residual = last;                        // a retrigger starts from silence; this carries the old value out smoothly
        phase = 0; modPhase = 0.25f; stepPhase = 1; stepMul = 1;
        amp = mod = sweep = noiseEnv = 1;
        attack = 0; ic1 = ic2 = 0; countdown = 0;
        rng = Rng (seed);
        active = true;
    }

    float process (float patch)
    {
        if (! active) return last = 0;
        residual *= kResidual;
        float out = residual;
        if (synth) { out += tone (patch); if (amp < 1.0e-4f) synth = false; }
        if (take.isPlaying())
        {
            const float x = take.process (patch);
            out += (takeFold > 1.001f ? sine (std::tanh (x * 0.7f) * takeFold * 0.36f) * 1.1f : x) * takeGain;
        }
        last = out;
        if (! synth && ! take.isPlaying() && std::abs (residual) < 1.0e-4f) { active = false; last = 0; }
        return last;
    }

private:
    /** The synthesised half. */
    float tone (float patch)
    {
        if (hit != nullptr)
        {
            const float x = struck.process (patch);
            amp = struck.level();
            return sine (x * (1.0f + (fold - 1.0f) * 0.35f) * 0.25f) * trim * gain;
        }
        if (thump)
        {
            time += 1.0f / sr;
            if (--countdown < 0)
            {
                countdown = 7;
                const float z = 0.45f + 0.55f * thumpZap;
                dt = std::min (thumpHz + 95.0f * z * std::exp (-time / 0.012f) + 38.0f * z * std::exp (-time / 0.045f), sr * 0.2f) / sr;
                const float target = std::exp (-std::pow (time / thumpLength, 1.6f));
                ampStep = (target - amp) * 0.125f;
                noiseEnv = std::exp (-time / 0.0022f);
                noiseK = 1.0f - std::exp (-2.0f * kPi * 6000.0f / sr);
            }
            amp = std::max (0.0f, amp + ampStep);
            attack = std::min (1.0f, attack + attackStep);
            phase += dt; phase -= std::floor (phase);
            nz1 += (rng.bipolar() - nz1) * noiseK;
            thumpNoise += (nz1 - thumpNoise) * 0.02f;
            const float x = 1.9f * sine (phase + 0.05f + patch * 0.3f) * amp * attack + (nz1 - thumpNoise) * std::sqrt (sr / 48000.0f) * 0.9f * noiseEnv;
            return std::tanh (x * (1.0f + (fold - 1.0f) * 0.15f)) * gain;
        }
        if (snap != nullptr)
        {
            const float x = voice.process (patch);
            amp = voice.level();
            return sine (x * (1.0f + (fold - 1.0f) * 0.6f) * 0.25f) * trim * gain;
        }
        if (--countdown < 0) control();

        amp *= kAmp; mod *= kMod; noiseEnv *= kNoise;
        attack = std::min (1.0f, attack + attackStep);

        modPhase += dt * r->ratio;  modPhase -= std::floor (modPhase);
        phase += dt;                phase -= std::floor (phase);
        const float m = sine (modPhase + 0.12f * mod * last);
        float x = sine (phase + index * mod * m + patch);

        if (r->metal > 0)
        {
            static constexpr float ratios[6] = { 1.0f, 1.4471f, 1.617f, 1.9265f, 2.5028f, 2.6637f };
            float c = 0;
            for (int i = 0; i < 6; ++i)
            {
                auto& q = cluster[(size_t) i];
                q += dt * ratios[i]; q -= std::floor (q);
                c += q < 0.5f ? 1.0f : -1.0f;
            }
            x += (c * 0.24f - x) * r->metal;
        }
        const float white = rng.bipolar();
        nz1 += (white - nz1) * noiseK;                       // keep the burst's brightness independent of oversampling
        x += nz1 * noiseBoost * r->noise * noiseEnv;

        // Folding fades with the note, the way a patched envelope would open and close the folder
        const float f = 1.0f + (fold - 1.0f) * (0.25f + 0.75f * mod);
        x = sine (x * f * 0.25f) * trim;

        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        const float y = r->filter == 0 ? v2 : r->filter == 1 ? v1 * (0.6f + kq) + 0.35f * x : x - kq * v1 - v2;

        return y * amp * attack * gain;
    }

    void control()
    {
        countdown = 7;
        for (int i = 0; i < 8; ++i) sweep *= kSweep;
        if (r->stepHz > 0)
        {
            stepPhase += 8.0f * r->stepHz / sr;
            if (stepPhase >= 1) { stepPhase -= 1; static constexpr float up[] = { 0, 4, 7, 9, 12, 16, 19, 24 }; stepMul = std::exp2 (up[rng.below (8)] / 12.0f); }
        }
        dt = std::min (hz * stepMul * std::exp2 (sweepOct * sweep), sr * 0.2f) / sr;
        const float cutoff = clampf (r->cut * std::exp2 (r->cutOct * (r->filter == 0 ? std::sqrt (amp) : sweep) - (r->filter == 0 ? 1.2f : 0.0f)), 30, std::min (18000.0f, sr * 0.4f));
        const float g = std::tan (kPi * cutoff / sr);
        kq = 2.0f * (1.0f - r->res) + 0.08f;
        a1 = 1.0f / (1.0f + g * (g + kq)); a2 = g * a1; a3 = g * a2;
        noiseK = 1.0f - std::exp (-2.0f * kPi * 11000.0f / sr);
        noiseBoost = std::sqrt (sr / 48000.0f);
    }

    BurstVoice voice;
    StrikeVoice struck;
    SampleVoice take;
    const Strike* hit = nullptr;
    bool thump = false, synth = false;
    float time = 0, thumpHz = 47, thumpLength = 0.17f, thumpZap = 1, thumpNoise = 0, ampStep = 0, takeGain = 1, takeFold = 1;
    const Burst* snap = nullptr;
    const Recipe* r = &recipe (0, 0);
    Rng rng;
    float sr = 192000, hz = 50, sweepOct = 0, index = 0, fold = 1, trim = 1, gain = 1;
    float kAmp = 0, kMod = 0, kSweep = 0, kNoise = 0, kResidual = 0, attackStep = 1;
    float amp = 0, mod = 0, sweep = 0, noiseEnv = 0, attack = 1, residual = 0, last = 0;
    float phase = 0, modPhase = 0, stepPhase = 0, stepMul = 1, dt = 0, nz1 = 0, noiseK = 1, noiseBoost = 1;
    float ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0, kq = 1;
    std::array<float, 6> cluster {};
    int countdown = 0;
    bool active = false;
};

/** Halves the sample rate with a 31-tap half-band low-pass (over 70 dB of rejection). */
class Halver
{
public:
    Halver()
    {
        float sum = 0;
        for (int i = 0; i < taps; ++i)
        {
            const float n = (float) (i - taps / 2), w = 2.0f * kPi * (float) i / (float) (taps - 1);
            const float sinc = n == 0 ? 0.5f : std::sin (kPi * n * 0.5f) / (kPi * n);
            h[(size_t) i] = sinc * (0.35875f - 0.48829f * std::cos (w) + 0.14128f * std::cos (2 * w) - 0.01168f * std::cos (3 * w));
            sum += h[(size_t) i];
        }
        for (auto& v : h) v /= sum;
    }
    void reset() { z.fill (0); pos = 0; }
    float process (float a, float b)
    {
        push (a); push (b);
        float y = 0;
        for (int i = 0; i < taps; ++i) y += h[(size_t) i] * z[(size_t) (pos + i)];
        return y;
    }
private:
    static constexpr int taps = 31;
    void push (float v) { pos = pos == 0 ? taps - 1 : pos - 1; z[(size_t) pos] = z[(size_t) (pos + taps)] = v; }
    std::array<float, taps> h {};
    std::array<float, taps * 2> z {};
    int pos = 0;
};
}

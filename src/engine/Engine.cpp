#include "Engine.h"

namespace collider
{
void Engine::prepare (double sampleRate)
{
    sr = (float) sampleRate;
    for (auto& v : voices)
    {
        for (auto& b : v.banks) b.prepare (sampleRate);
        v.zap.prepare (sampleRate);
    }
    smear.prepare (sampleRate);
    reset();
}

void Engine::reset()
{
    world.clear();
    for (auto& v : voices)
    {
        for (auto& b : v.banks) b.reset();
        v.zap.stop();
        v.active = v.held = v.sustained = false;
    }
    chaos.reset();
    smear.reset();
    rng = {};
    tickPhase = 0;
    bend = bendNow = limiter = dcL = dcR = residualL = residualR = lastL = lastR = 0;
    gain = std::pow (10.0f, params.volumeDb / 20.0f);
    width = params.width;
    drive = params.drive;
    pedal = declick = false;
}

int Engine::activeVoices() const
{
    int n = 0;
    for (auto& v : voices) n += v.active ? 1 : 0;
    return n;
}

void Engine::noteOn (int note, float velocity)
{
    int pick = -1;
    for (int i = 0; i < kVoices && pick < 0; ++i) if (! voices[(size_t) i].active) pick = i;
    if (pick < 0)
    {
        // Steal: prefer released voices, then the oldest
        auto score = [this] (const Voice& v) { return (uint64_t) (clock - v.started) + (v.held ? 0u : (1ull << 33)); };
        pick = 0;
        for (int i = 1; i < kVoices; ++i)
            if (score (voices[(size_t) i]) > score (voices[(size_t) pick])) pick = i;
        world.killVoice (pick);
        for (auto& b : voices[(size_t) pick].banks) b.reset();
        voices[(size_t) pick].zap.stop();
        declick = true;
    }
    auto& v = voices[(size_t) pick];
    v.note = note;
    v.velocity = velocity;
    v.active = v.held = true;
    v.sustained = false;
    v.started = ++clock;
    v.streamClock = 1.0f;       // first stream particle leaves immediately
    if (params.launchMode != Stream) launch (pick);
}

void Engine::release (int i)
{
    auto& v = voices[(size_t) i];
    v.held = v.sustained = false;
    if (params.gate) world.killVoice (i);
}

void Engine::noteOff (int note)
{
    for (int i = 0; i < kVoices; ++i)
    {
        auto& v = voices[(size_t) i];
        if (! v.active || ! v.held || v.note != note) continue;
        if (pedal) v.sustained = true;
        else release (i);
    }
}

void Engine::setSustain (bool down)
{
    pedal = down;
    if (! down)
        for (int i = 0; i < kVoices; ++i)
            if (voices[(size_t) i].sustained) release (i);
}

void Engine::allNotesOff()
{
    pedal = false;
    for (int i = 0; i < kVoices; ++i)
    {
        voices[(size_t) i].held = voices[(size_t) i].sustained = false;
        world.killVoice (i);
    }
}

void Engine::spawnOne (int i, float offsetDegrees, float speedScale)
{
    const auto& v = voices[(size_t) i];
    const float x = clampf (params.emitX + (float) (v.note - 60) / 60.0f, -0.9f, 0.9f);   // keyboard spreads across the box
    const float a = (params.angle + offsetDegrees) * kPi / 180.0f;
    world.spawn (i, x, params.emitY, a, params.speed * speedScale * (0.4f + 0.6f * v.velocity), params);
}

void Engine::launch (int i)
{
    const int n = params.burstCount;
    if (params.launchMode == Single)
        spawnOne (i, rng.bipolar() * params.spread * 0.5f, 1.0f);
    else if (params.launchMode == Burst)
        for (int k = 0; k < n; ++k)     // a fan across the spread angle; 360 degrees closes into a ring
        {
            const float t = params.spread >= 359.0f ? (float) k / (float) n : (n > 1 ? (float) k / (float) (n - 1) : 0.5f);
            spawnOne (i, (t - 0.5f) * params.spread, 1.0f);
        }
    else
        for (int k = 0; k < n; ++k)
            spawnOne (i, rng.next() * 360.0f, 0.3f + 1.2f * rng.next());
}

void Engine::impact (const Impact& h)
{
    auto& v = voices[(size_t) h.voice];
    if (! v.active) return;
    const float heft = std::cbrt (h.mass);
    const float force = std::min (1.5f, std::pow (h.speed / 6.0f, 0.7f) * (0.5f + 0.5f * heft)) * (0.2f + 0.8f * v.velocity);
    const float hardness = params.brightness * (0.55f + 0.45f * std::min (1.2f, force)) / (0.75f + 0.25f * heft);
    // Where the particle lands moves the strike point, so no two bounces are quite alike
    const float where = params.strikePos + (h.along - 0.5f) * 0.5f;
    const int m = params.material[(size_t) h.surface];

    auto& b = v.banks[(size_t) h.surface];
    b.configure (440.0f * std::exp2 (((float) v.note - 69.0f + bendNow) / 12.0f), m, params);
    b.strike (rng.next() < 0.5f ? -force : force, where < 0 ? -where : (where > 1 ? 2 - where : where), hardness, h.x);
    v.zap.trigger (force, h.x, params);
    telemetry.push ({ h.x, h.y, h.along, force, h.surface, m });
}

void Engine::tick()
{
    const float dt = (float) kTick / sr;
    bendNow += (bend - bendNow) * std::min (1.0f, dt * 200.0f);
    if (std::abs (bend - bendNow) < 0.001f) bendNow = bend;

    chaos.step (params.chaosType, dt * params.chaosRate);
    tiltX = params.gravityX + params.chaosTilt * chaos.out[0];
    tiltY = params.gravityY + params.chaosTilt * chaos.out[1];

    if (params.launchMode == Stream)
        for (int i = 0; i < kVoices; ++i)
        {
            auto& v = voices[(size_t) i];
            if (! v.active || ! v.held) continue;
            v.streamClock += dt * params.streamRate;
            if (v.streamClock >= 1.0f)
            {
                v.streamClock = std::min (1.0f, v.streamClock - 1.0f);
                spawnOne (i, rng.bipolar() * params.spread * 0.5f, 1.0f);
            }
        }

    world.step (dt, params, tiltX, tiltY, [this] (const Impact& h) { impact (h); });

    for (int i = 0; i < kVoices; ++i)
    {
        auto& v = voices[(size_t) i];
        if (! v.active) continue;
        const float f0 = 440.0f * std::exp2 (((float) v.note - 69.0f + bendNow) / 12.0f);
        bool ringing = v.zap.isActive();
        for (int s = 0; s < kSurfaces; ++s)
        {
            auto& b = v.banks[(size_t) s];
            if (! b.isRinging()) continue;
            b.configure (f0, params.material[(size_t) s], params);
            b.updateEnergy();
            ringing |= b.isRinging();
        }
        if (! ringing && world.count (i) == 0 && ! (v.held && params.launchMode == Stream))
            v.active = false;
    }
    smear.update (params, chaos.out);
}

void Engine::renderChunk (float* l, float* r, int n)
{
    std::fill (l, l + n, 0.0f);
    std::fill (r, r + n, 0.0f);
    float zl[kTick] = {}, zr[kTick] = {};

    for (auto& v : voices)
    {
        if (! v.active) continue;
        for (auto& b : v.banks) if (b.isRinging()) b.process (l, r, n);
        if (v.zap.isActive())
            v.zap.process (zl, zr, n, 440.0f * std::exp2 (((float) v.note - 69.0f + bendNow) / 12.0f), params);
    }

    const float body = 0.5f * std::cos (params.bodyZap * kPi * 0.5f), zap = 0.5f * std::sin (params.bodyZap * kPi * 0.5f);
    for (int i = 0; i < n; ++i) { l[i] = l[i] * body + zl[i] * zap; r[i] = r[i] * body + zr[i] * zap; }

    // A stolen voice stops dead; fade out from the last sample instead of clicking
    if (declick) { residualL = lastL - l[0]; residualR = lastR - r[0]; declick = false; }
    const float fade = std::exp (-1.0f / (0.003f * sr));
    for (int i = 0; i < n; ++i)
    {
        l[i] += residualL; r[i] += residualR;
        residualL *= fade; residualR *= fade;
    }
    lastL = l[n - 1]; lastR = r[n - 1];

    smear.process (l, r, n);

    const float gainT = std::pow (10.0f, params.volumeDb / 20.0f);
    const float dcK = 1.0f - std::exp (-2.0f * kPi * 8.0f / sr);
    const float slow = 1.0f - std::exp (-1.0f / (0.15f * sr));
    for (int i = 0; i < n; ++i)
    {
        gain += (gainT - gain) * 0.002f;
        width += (params.width - width) * 0.002f;
        drive += (params.drive - drive) * 0.002f;

        dcL += (l[i] - dcL) * dcK;  l[i] -= dcL;
        dcR += (r[i] - dcR) * dcK;  r[i] -= dcR;

        const float mid = 0.5f * (l[i] + r[i]), side = 0.5f * (l[i] - r[i]) * width;
        const float pre = 1.0f + drive * drive * 11.0f, blend = std::min (1.0f, drive * 5.0f), post = 1.0f / std::sqrt (pre);
        auto shape = [&] (float x) { return (x + (std::tanh (x * pre) * post - x) * blend) * gain; };
        float a = shape (mid + side), b = shape (mid - side);

        // Instant-attack limiter: the output can never exceed full scale
        const float peak = std::max (std::abs (a), std::abs (b));
        limiter = peak > limiter ? peak : limiter + (peak - limiter) * slow;
        const float g = limiter > 0.97f ? 0.97f / limiter : 1.0f;
        l[i] = a * g;
        r[i] = b * g;
    }
}

void Engine::render (float* left, float* right, int n)
{
    auto w = telemetry.scopeWrite.load (std::memory_order_relaxed);
    float pl = 0, pr = 0;
    while (n > 0)
    {
        if (tickPhase == 0) tick();
        const int c = std::min (n, kTick - tickPhase);
        renderChunk (left, right, c);
        for (int i = 0; i < c; ++i)
        {
            pl = std::max (pl, std::abs (left[i]));
            pr = std::max (pr, std::abs (right[i]));
            telemetry.scope[w++ % Telemetry::scopeSize].store (0.5f * (left[i] + right[i]), std::memory_order_relaxed);
        }
        tickPhase = (tickPhase + c) % kTick;
        left += c; right += c; n -= c;
    }
    telemetry.scopeWrite.store (w, std::memory_order_release);
    telemetry.peakL.store (std::max (pl, telemetry.peakL.load() * 0.93f));
    telemetry.peakR.store (std::max (pr, telemetry.peakR.load() * 0.93f));
}

void Engine::publish()
{
    constexpr auto rx = std::memory_order_relaxed;
    int alive = 0;
    for (size_t i = 0; i < kMaxParticles; ++i)
    {
        const auto& p = world.particles[i];
        auto& d = telemetry.dots[i];
        d.x.store (p.x, rx); d.y.store (p.y, rx); d.radius.store (p.radius, rx);
        d.fade.store (std::min (1.0f, (p.life - p.age) * 4.0f), rx);
        d.material.store (params.material[(size_t) p.lastSurface], rx);
        d.id.store (p.alive ? p.id : 0, rx);
        alive += p.alive ? 1 : 0;
    }
    std::array<float, kMaxModes> levels {};
    float zapLevel = 0, zapOct = 0;
    for (auto& v : voices)
    {
        if (! v.active) continue;
        for (auto& b : v.banks)
            if (b.isRinging())
                for (int m = 0; m < params.modes; ++m) levels[(size_t) m] = std::max (levels[(size_t) m], b.modeLevel (m));
        if (v.zap.level() > zapLevel) { zapLevel = v.zap.level(); zapOct = v.zap.octave(); }
    }
    for (size_t m = 0; m < kMaxModes; ++m) telemetry.modes[m].store (levels[m], rx);
    for (size_t k = 0; k < 3; ++k) telemetry.chaos[k].store (chaos.out[k], rx);
    telemetry.gx.store (tiltX, rx); telemetry.gy.store (tiltY, rx);
    telemetry.zapLevel.store (zapLevel, rx); telemetry.zapOctave.store (zapOct, rx);
    telemetry.smear.store (smear.level, rx);
    telemetry.voices.store (activeVoices(), rx); telemetry.particles.store (alive, rx);
}
}

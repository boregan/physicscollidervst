#include "Engine.h"

namespace collider
{
static constexpr int kChunk = 32;
static constexpr float kMakeUp = 1.15f;

void Engine::prepare (double sampleRate)
{
    sr = (float) sampleRate;
    factor = sampleRate > 60000 ? 2 : 4;
    for (auto& d : drums) d.prepare (sr * (float) factor);
    smear.prepare (sampleRate);
    chamber.prepare (sr);
    bus.prepare (sr);
    int size = 1;
    while (size < (int) (sr * 1.6f)) size <<= 1;
    echoL.assign ((size_t) size, 0.0f);
    echoR.assign ((size_t) size, 0.0f);
    reset();
}

void Engine::reset()
{
    for (auto& d : drums) d.kill();
    for (auto& ch : halvers) for (auto& h : ch) h.reset();
    smear.reset(); chaos.reset(); chamber.reset(); bus.reset();
    glue = controls.glue; room = controls.room;
    std::fill (echoL.begin(), echoL.end(), 0.0f);
    std::fill (echoR.begin(), echoR.end(), 0.0f);
    echoPos = 0; echoTime = 0;
    echoLpL = echoLpR = echoHpL = echoHpR = duck = subDuck = limiter = dcL = dcR = 0;
    gain = std::pow (10.0f, controls.volumeDb / 20.0f);
    space = controls.space;
    expected = -1; wasPlaying = false; dirty = true;
}

void Engine::setScene (const Scene& s, const Kit& k)
{
    for (size_t i = 0; i < kObjects; ++i)
        if (! s.objects[i].used) drums[i].kill();
    scene = s;
    kit = k;
    dirty = true;
}

void Engine::refreshPattern (int c, double local)
{
    // Moving a hit just as it plays could double or lose it, so new swing waits for the start of an eighth
    const bool safe = local < 0 || cursor < 0 || local * 2.0 - std::floor (local * 2.0) < 0.12;
    const float swing = safe ? controls.swing : solved.swing;
    if (! dirty && solved.chaos == controls.chaos && solved.smash == controls.smash && solved.cycle == c && solved.swing == swing) return;
    solved = { controls.chaos, controls.smash, c, swing };
    solve (scene, solved, pattern);
    dirty = false;
    cursor = -1;      // find our place again
}

void Engine::fire (const Event& e)
{
    const auto& o = scene.objects[e.object];
    if (! o.used || o.mute) return;
    drums[e.object].trigger (o, e, { controls.zap, controls.fold, controls.length }, transpose, ++hitSeed * 7919u + e.object, kit[e.object]);
    const bool low = o.sound == Boom || o.sound == Drop;
    const float a = ((o.x / kWorldW * 2.0f - 1.0f) * (low ? 0.0f : 0.95f) + 1.0f) * kPi * 0.25f;
    panL[e.object] = std::cos (a) * 1.41421f;
    panR[e.object] = std::sin (a) * 1.41421f;
    telemetry.hits[e.object].fetch_add (1, std::memory_order_relaxed);
}

void Engine::hit (int object, float velocity)
{
    if (object < 0 || object >= kObjects) return;
    Event e;
    e.object = (uint8_t) object;
    e.velocity = velocity;
    fire (e);
}

void Engine::render (float* left, float* right, int n, const Transport& t)
{
    const double perSample = t.bpm / 60.0 / (double) sr;
    double beat = t.beat;
    if (t.playing)
    {
        // A jump in the song position: start cleanly from the new place
        if (! wasPlaying || std::abs (beat - expected) > 0.02) cursor = -1;
        else beat = expected;                       // keep our own running count between blocks, free of rounding gaps
    }
    wasPlaying = t.playing;
    float peak = 0;

    while (n > 0)
    {
        int c = std::min (n, kChunk);
        if (t.playing)
        {
            const double loop = (double) scene.bars * 4.0;
            const int now = (int) std::floor (beat / loop + 1.0e-9);
            if (now != cycle) { cycle = now; cursor = -1; }
            const double local = beat - (double) cycle * loop;
            refreshPattern (cycle, local);
            auto due = [&] (int i) { return (double) pattern.events[(size_t) i].at; };
            if (cursor < 0)
            {
                cursor = 0;
                // Hits fire up to half a sample early or late; anything not yet past that is still to come
                while (cursor < pattern.count && due (cursor) <= local - perSample * 0.5) ++cursor;
            }
            while (cursor < pattern.count && due (cursor) <= local + perSample * 0.5) fire (pattern.events[(size_t) cursor++]);
            // Stop the chunk exactly at the next hit or the loop point, whichever is sooner
            const double next = cursor < pattern.count ? std::min (due (cursor), loop) : loop;
            c = std::min (c, std::max (1, (int) std::ceil ((next - local) / perSample - 0.5)));
        }
        else refreshPattern (cycle, -1);

        renderChunk (left, right, c, t.bpm);
        auto w = telemetry.scopeWrite.load (std::memory_order_relaxed);
        for (int i = 0; i < c; ++i)
        {
            peak = std::max (peak, std::max (std::abs (left[i]), std::abs (right[i])));
            telemetry.scope[(w + (uint32_t) i) % Telemetry::scopeSize].store (0.5f * (left[i] + right[i]), std::memory_order_relaxed);
        }
        telemetry.scopeWrite.store (w + (uint32_t) c, std::memory_order_release);
        left += c; right += c; n -= c;
        beat += perSample * c;
    }
    expected = beat;
    telemetry.playing.store (t.playing);
    telemetry.beat.store (beat);
    telemetry.peak.store (std::max (peak, telemetry.peak.load() * 0.92f));
    telemetry.space.store (smear.level);
    for (size_t i = 0; i < kObjects; ++i) telemetry.levels[i].store (drums[i].isActive() ? drums[i].level() : 0.0f, std::memory_order_relaxed);
}

void Engine::renderChunk (float* l, float* r, int n, double bpm)
{
    // Which drums are sounding, and which patch cables carry audio into them
    std::array<int, kObjects> live;
    int liveCount = 0;
    for (int i = 0; i < kObjects; ++i) if (drums[(size_t) i].isActive()) live[(size_t) liveCount++] = i;
    std::array<const Cable*, kCables> patches;
    int patchCount = 0;
    for (auto& c : scene.cables)
        if (c.used && c.modulate && drums[c.from].isActive() && drums[c.to].isActive()) patches[(size_t) patchCount++] = &c;

    // Drums go through the room and the bus. Everything odd goes to the echo instead, and ducks under the kick.
    auto isDrum = [] (int s) { return s == Crack || s == Tick || s == Spray || s == Knock; };
    std::array<float, kChunk> lowBus {}, dryL {}, dryR {};
    float low = 0;
    for (int i = 0; i < kObjects; ++i)
        if (drums[(size_t) i].isActive() && scene.objects[(size_t) i].sound == Boom) low = std::max (low, drums[(size_t) i].level());

    for (int i = 0; i < n; ++i)
    {
        subDuck += (low - subDuck) * (low > subDuck ? 0.01f : 0.0008f);
        float in[5][4] = {};
        for (int s = 0; s < factor; ++s)
        {
            std::array<float, kObjects> patch {};
            for (int k = 0; k < patchCount; ++k)
                patch[patches[(size_t) k]->to] += drums[patches[(size_t) k]->from].output() * patches[(size_t) k]->amount * 2.5f;
            for (int k = 0; k < liveCount; ++k)
            {
                const auto j = (size_t) live[(size_t) k];
                float v = drums[j].process (patch[j]);
                if (scene.objects[j].sound == Drop) v *= 1.0f - 0.75f * std::min (1.0f, subDuck);   // the sub steps aside for the kick
                if (scene.objects[j].sound == Boom) in[0][s] += v;
                else { const int to = isDrum (scene.objects[j].sound) ? 1 : 3; in[to][s] += v * panL[j]; in[to + 1][s] += v * panR[j]; }
            }
        }
        float out[5];
        for (size_t ch = 0; ch < 5; ++ch)
        {
            auto& h = halvers[ch];
            out[ch] = factor == 4 ? h[1].process (h[0].process (in[ch][0], in[ch][1]), h[0].process (in[ch][2], in[ch][3]))
                                  : h[0].process (in[ch][0], in[ch][1]);
        }
        lowBus[(size_t) i] = out[0]; dryL[(size_t) i] = out[1]; dryR[(size_t) i] = out[2]; l[i] = out[3]; r[i] = out[4];
    }

    // Space: a dirty ping-pong echo in time with the song, feeding the smear. The kick stays dry and pushes it all down.
    chaos.step (0, (float) n / sr * 0.7f);
    space += (controls.space - space) * std::min (1.0f, (float) n / (0.03f * sr));
    const float sp = space;
    smear.update ({ 1.0f, 0.25f + 0.55f * sp, 0.45f, 0.25f + 0.35f * sp }, chaos.out);
    const int mask = (int) echoL.size() - 1;
    const float target = std::min ((float) (60.0 / bpm * 0.75) * sr, (float) mask - 4.0f);
    if (echoTime <= 0) echoTime = target;
    const float feedback = 0.25f + 0.5f * sp, lpK = 1.0f - std::exp (-2.0f * kPi * 3600.0f / sr), hpK = 1.0f - std::exp (-2.0f * kPi * 260.0f / sr);
    float wl[kChunk], wr[kChunk], el[kChunk], er[kChunk];
    for (int i = 0; i < n; ++i)
    {
        echoTime += (target - echoTime) * 0.0004f;
        const int whole = (int) echoTime;
        const float frac = echoTime - (float) whole;
        auto read = [&] (const std::vector<float>& b) { const float a = b[(size_t) ((echoPos - whole) & mask)], c = b[(size_t) ((echoPos - whole - 1) & mask)]; return a + (c - a) * frac; };
        const float dl = read (echoL), dr = read (echoR);
        echoLpL += (dl - echoLpL) * lpK; echoLpR += (dr - echoLpR) * lpK;
        echoHpL += (echoLpL - echoHpL) * hpK; echoHpR += (echoLpR - echoHpR) * hpK;
        el[i] = echoLpL - echoHpL; er[i] = echoLpR - echoHpR;
        echoPos = (echoPos + 1) & mask;
        const float mono = 0.5f * (l[i] + r[i]);
        echoL[(size_t) echoPos] = std::tanh (mono * 0.9f + er[i] * feedback * 1.2f);
        echoR[(size_t) echoPos] = std::tanh (el[i] * feedback * 1.2f);
        wl[i] = l[i] * 0.6f + el[i] * 0.7f;
        wr[i] = r[i] * 0.6f + er[i] * 0.7f;
    }
    smear.process (wl, wr, n);

    const float gainT = std::pow (10.0f, controls.volumeDb / 20.0f), wet = sp * sp * 0.75f + sp * 0.2f;
    const float release = 1.0f - std::exp (-1.0f / (0.12f * sr)), dcK = 1.0f - std::exp (-2.0f * kPi * 12.0f / sr);
    for (int i = 0; i < n; ++i)
    {
        duck += (low - duck) * (low > duck ? 0.02f : 0.0006f);
        const float down = std::min (1.0f, duck), fx = wet * (1.0f - 0.7f * down), bed = 1.0f - 0.5f * down;
        gain += (gainT - gain) * 0.002f;
        glue += (controls.glue - glue) * 0.001f;
        room += (controls.room - room) * 0.001f;
        float dl = dryL[(size_t) i], dr = dryR[(size_t) i], rl = dl, rr = dr;
        chamber.process (rl, rr);
        dl += lowBus[(size_t) i] + rl * room * 0.55f; dr += lowBus[(size_t) i] + rr * room * 0.55f;
        bus.process (dl, dr, glue);
        float a = dl + l[i] * bed + (wl[i] * 0.7f + el[i] * 0.8f) * fx;
        float b = dr + r[i] * bed + (wr[i] * 0.7f + er[i] * 0.8f) * fx;
        dcL += (a - dcL) * dcK; dcR += (b - dcR) * dcK;
        a = std::tanh ((a - dcL) * kMakeUp) * gain;
        b = std::tanh ((b - dcR) * kMakeUp) * gain;
        const float p = std::max (std::abs (a), std::abs (b));
        limiter = p > limiter ? p : limiter + (p - limiter) * release;
        const float g = limiter > 0.97f ? 0.97f / limiter : 1.0f;
        l[i] = a * g; r[i] = b * g;
    }
}
}

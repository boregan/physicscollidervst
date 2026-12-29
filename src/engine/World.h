#pragma once
#include "Types.h"

namespace collider
{
struct Particle
{
    float x = 0, y = 0, vx = 0, vy = 0;
    float mass = 1, radius = 0.02f, age = 0, life = 1;
    int voice = -1, lastSurface = Core;
    uint32_t id = 0;
    bool alive = false;
};

struct Impact
{
    int voice, surface;
    float speed, mass;
    float along;      // 0..1 position along the wall (or 0.5 for particle hits)
    float x, y;       // -1..1 relative to the chamber
};

/** The shared 2D chamber. Every held note throws its particles into the same box, so notes collide. */
class World
{
public:
    void clear() { for (auto& p : particles) p.alive = false; }

    void spawn (int voice, float x, float y, float angle, float speed, const Params& p)
    {
        Particle* slot = &particles[0];
        for (auto& q : particles)
        {
            if (! q.alive) { slot = &q; break; }
            if (q.age / q.life > slot->age / slot->life) slot = &q;   // steal the one closest to death
        }
        *slot = {};
        slot->mass = p.mass;
        slot->radius = 0.022f * std::cbrt (p.mass) * p.size;
        const float lim = p.size - slot->radius;
        slot->x = clampf (x * p.size, -lim, lim);
        slot->y = clampf (y * p.size, -lim, lim);
        slot->vx = std::cos (angle) * speed;
        slot->vy = std::sin (angle) * speed;
        slot->life = p.lifetime;
        slot->voice = voice;
        slot->id = ++nextId;
        slot->alive = true;
    }

    void killVoice (int voice) { for (auto& q : particles) if (q.voice == voice) q.alive = false; }

    int count (int voice) const
    {
        int n = 0;
        for (auto& q : particles) n += (q.alive && q.voice == voice) ? 1 : 0;
        return n;
    }

    /** Advances the simulation by dt seconds, calling onImpact (const Impact&) for every audible hit. */
    template <typename Fn>
    void step (float dt, const Params& p, float gx, float gy, Fn&& onImpact)
    {
        std::array<int, kMaxParticles> live;
        int n = 0;
        for (int i = 0; i < kMaxParticles; ++i)
            if (particles[(size_t) i].alive) live[(size_t) n++] = i;

        const float ax = gx * 12.0f, ay = gy * 12.0f, field = p.fieldStrength * 30.0f;

        for (int k = 0; k < n; ++k)
        {
            auto& q = particles[(size_t) live[(size_t) k]];
            q.vx += ax * dt;
            q.vy += ay * dt;

            if (p.fieldMode != NoField && field > 0)
            {
                const float d = std::sqrt (q.x * q.x + q.y * q.y) + 0.05f;
                const float ux = q.x / d, uy = q.y / d;
                float fr = p.fieldMode == Repel ? field : -field, ft = 0;
                if (p.fieldMode == Orbit)
                {
                    // spring towards the centre, and steer the swirl towards a target orbital speed
                    fr = -field * d;
                    const float swirl = -uy * q.vx + ux * q.vy;
                    ft = (std::sqrt (field) * 0.9f - swirl) * 3.0f * p.fieldStrength;
                }
                q.vx += (ux * fr - uy * ft) * dt;
                q.vy += (uy * fr + ux * ft) * dt;
            }
        }

        if (p.charge != 0.0f || p.collide)
            for (int a = 0; a < n; ++a)
                for (int b = a + 1; b < n; ++b)
                    interact (particles[(size_t) live[(size_t) a]], particles[(size_t) live[(size_t) b]], dt, p, onImpact);

        for (int k = 0; k < n; ++k)
            integrate (particles[(size_t) live[(size_t) k]], dt, p, onImpact);
    }

    std::array<Particle, kMaxParticles> particles;

private:
    static constexpr float quietSpeed = 0.08f;

    static float materialBounce (int m)
    {
        static constexpr float b[kMaterials] = { 1.0f, 1.0f, 0.92f, 1.08f, 1.0f, 0.0f, 0.3f };
        return b[m];
    }

    template <typename Fn>
    void interact (Particle& a, Particle& b, float dt, const Params& p, Fn& onImpact)
    {
        float dx = b.x - a.x, dy = b.y - a.y;
        const float d2 = dx * dx + dy * dy;

        if (p.charge != 0.0f)
        {
            const float inv = 1.0f / std::sqrt (d2 + 0.01f);
            const float f = p.charge * 1.5f * inv * inv * inv * dt;   // positive repels, negative attracts
            a.vx -= dx * f / a.mass;  a.vy -= dy * f / a.mass;
            b.vx += dx * f / b.mass;  b.vy += dy * f / b.mass;
        }

        const float r = a.radius + b.radius;
        // Fresh particles from the same launch point must not detonate on top of each other
        if (! p.collide || d2 >= r * r || d2 < 1.0e-10f || std::min (a.age, b.age) < 0.03f)
            return;

        const float d = std::sqrt (d2);
        dx /= d;  dy /= d;
        const float rel = (b.vx - a.vx) * dx + (b.vy - a.vy) * dy;
        const float invA = 1.0f / a.mass, invB = 1.0f / b.mass;
        const float push = (r - d) / (invA + invB);
        a.x -= dx * push * invA;  a.y -= dy * push * invA;
        b.x += dx * push * invB;  b.y += dy * push * invB;
        if (rel >= 0) return;

        const float j = -(1.0f + p.elasticity) * rel / (invA + invB);
        a.vx -= dx * j * invA;  a.vy -= dy * j * invA;
        b.vx += dx * j * invB;  b.vy += dy * j * invB;

        if (-rel > quietSpeed)
        {
            const float x = 0.5f * (a.x + b.x) / p.size, y = 0.5f * (a.y + b.y) / p.size;
            a.lastSurface = b.lastSurface = Core;
            onImpact (Impact { a.voice, Core, -rel, a.mass, 0.5f, x, y });
            if (b.voice != a.voice)
                onImpact (Impact { b.voice, Core, -rel, b.mass, 0.5f, x, y });
        }
    }

    template <typename Fn>
    void integrate (Particle& q, float dt, const Params& p, Fn& onImpact)
    {
        const float sp2 = q.vx * q.vx + q.vy * q.vy;
        if (sp2 > 1600.0f) { const float s = 40.0f / std::sqrt (sp2); q.vx *= s; q.vy *= s; }

        q.x += q.vx * dt;
        q.y += q.vy * dt;
        q.radius = 0.022f * std::cbrt (q.mass) * p.size;
        const float lim = p.size - q.radius;

        if (q.x >  lim) wall (q, q.x,  lim, q.vx, q.y, Right,  p, onImpact);
        if (q.x < -lim) wall (q, q.x, -lim, q.vx, q.y, Left,   p, onImpact);
        if (q.y >  lim) wall (q, q.y,  lim, q.vy, q.x, Bottom, p, onImpact);
        if (q.y < -lim) wall (q, q.y, -lim, q.vy, q.x, Top,    p, onImpact);

        q.age += dt;
        if (q.age >= q.life) q.alive = false;
    }

    template <typename Fn>
    void wall (Particle& q, float& pos, float lim, float& vel, float other, int surface, const Params& p, Fn& onImpact)
    {
        pos = lim;
        if (vel * lim <= 0) return;                 // the wall moved in on a particle that was already leaving
        const float speed = std::abs (vel);
        const int m = p.material[(size_t) surface];
        vel = speed > quietSpeed ? -vel * p.elasticity * materialBounce (m) : 0.0f;
        if (speed <= quietSpeed) return;            // resting contact is silent

        q.lastSurface = surface;
        onImpact (Impact { q.voice, surface, speed, q.mass, clampf (other / p.size * 0.5f + 0.5f, 0, 1),
                           q.x / p.size, q.y / p.size });
        if (m == Void) q.alive = false;             // the void swallows whatever touches it
    }

    uint32_t nextId = 0;
};
}

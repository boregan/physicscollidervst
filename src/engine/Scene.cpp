#include "Scene.h"

namespace collider
{
namespace
{
struct Hit { float distance = 1.0e9f, nx = 0, ny = 0, along = 0.5f; int object = -1; };

/** First thing a ray from (x, y) in unit direction (dx, dy) runs into. */
Hit cast (const Scene& s, float x, float y, float dx, float dy, int ignore)
{
    Hit h;
    constexpr float m = 0.012f, eps = 1.0e-4f;
    auto wall = [&h] (float t, float nx, float ny) { if (t < h.distance) h = { std::max (t, 0.0f), nx, ny, 0.5f, -1 }; };
    if (dx >  1.0e-6f) wall ((kWorldW - m - x) / dx, -1, 0);
    if (dx < -1.0e-6f) wall ((m - x) / dx, 1, 0);
    if (dy >  1.0e-6f) wall ((kWorldH - m - y) / dy, 0, -1);
    if (dy < -1.0e-6f) wall ((m - y) / dy, 0, 1);

    for (int i = 0; i < kObjects; ++i)
    {
        const auto& o = s.objects[(size_t) i];
        if (! o.used || i == ignore) continue;
        const float rx = o.x - x, ry = o.y - y;
        if (o.disc)
        {
            const float b = rx * dx + ry * dy, c = rx * rx + ry * ry - o.size * o.size, d = b * b - c;
            if (c <= 0 || b <= 0 || d <= 0) continue;                 // inside it, moving away, or a miss
            const float t = b - std::sqrt (d);
            if (t < eps || t >= h.distance) continue;
            const float nx = (x + dx * t - o.x) / o.size, ny = (y + dy * t - o.y) / o.size;
            h = { t, nx, ny, 0.5f + 0.5f * nx, i };
        }
        else
        {
            const float ux = std::cos (o.angle), uy = std::sin (o.angle), den = dx * uy - dy * ux;
            if (std::abs (den) < 1.0e-5f) continue;
            const float t = (rx * uy - ry * ux) / den, k = (rx * dy - ry * dx) / den;
            if (t < eps || t >= h.distance || std::abs (k) > o.size) continue;
            const float side = den > 0 ? -1.0f : 1.0f;                // normal facing the incoming ball
            h = { t, uy * side, -ux * side, 0.5f + 0.5f * k / o.size, i };
        }
    }
    return h;
}

uint32_t hash (uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
    h ^= h >> 15; h *= 0xC2B2AE3Du; h ^= h >> 13;
    return h;
}
float unit (uint32_t h) { return (float) (h >> 8) * (1.0f / 16777216.0f); }

/** Adds a hit, merging with one on the same drum at the same moment. */
bool add (Pattern& p, const Event& e)
{
    for (int i = 0; i < p.count; ++i)
    {
        auto& q = p.events[(size_t) i];
        if (q.object != e.object || std::abs (q.beat - e.beat) > 0.004f) continue;
        q.velocity = std::max (q.velocity, e.velocity);
        return false;
    }
    if (p.count >= kMaxEvents) return false;
    p.events[(size_t) p.count++] = e;
    return true;
}

int cellOf (float beat, int cells) { return (int) std::floor (beat * 4.0f + 0.5f) % cells; }

void dropMuted (const Scene& s, Pattern& p)
{
    int n = 0;
    for (int i = 0; i < p.count; ++i)
    {
        const auto& e = p.events[(size_t) i];
        if (s.objects[e.object].cells[(size_t) cellOf (e.beat, s.cells())] != Muted) p.events[(size_t) n++] = e;
    }
    p.count = n;
}
}

/** Sixteenths between the eighths play quieter. That contrast, more than late timing, is what makes a beat shuffle. */
static float accent (float beat)
{
    const float sixteenths = beat * 4.0f, nearest = std::floor (sixteenths + 0.5f);
    return std::abs (sixteenths - nearest) < 0.01f && ((int) nearest & 1) != 0 ? 0.72f : 1.0f;
}

void solve (const Scene& s, const Motion& motion, Pattern& p)
{
    p.count = 0;
    p.beats = (float) s.bars * 4.0f;

    for (int b = 0; b < kBalls; ++b)
    {
        const auto& ball = s.balls[(size_t) b];
        int& n = p.flightCount[(size_t) b];
        n = 0;
        if (! ball.used) continue;

        const float drift = motion.chaos * (unit (hash ((uint32_t) motion.cycle, (uint32_t) b)) * 2.0f - 1.0f) * 0.9f;
        float x = clampf (ball.x, 0.02f, kWorldW - 0.02f), y = clampf (ball.y, 0.02f, kWorldH - 0.02f);
        float dx = std::cos (ball.angle + drift), dy = std::sin (ball.angle + drift);
        const float grid = gridBeats (ball.grid);
        const int total = (int) std::lround (p.beats / grid);
        int step = 0, last = -1;

        while (step < total && n < kMaxFlights)
        {
            const auto h = cast (s, x, y, dx, dy, last);
            // The whole idea: a flight lasts a whole number of grid steps, so every landing is in time
            const int steps = std::max (1, (int) std::lround (h.distance / ball.pace));
            const float hx = x + dx * h.distance, hy = y + dy * h.distance;
            const float t0 = (float) step * grid, t1 = (float) (step + steps) * grid;
            p.flights[(size_t) b][(size_t) n++] = { t0, t1, x, y, hx, hy, h.object };
            step += steps;

            const float facing = -(dx * h.nx + dy * h.ny);
            if (h.object >= 0 && step <= total)
            {
                Event e;
                e.beat = step == total ? 0.0f : t1;               // landing on the loop point is landing on the one
                e.velocity = (0.6f + 0.4f * clampf (facing, 0, 1)) * accent (e.beat);
                e.timbre = 1.0f - clampf (facing, 0, 1);
                e.along = h.along;
                e.object = (uint8_t) h.object;
                add (p, e);
            }
            dx += 2.0f * facing * h.nx;
            dy += 2.0f * facing * h.ny;
            const float len = std::sqrt (dx * dx + dy * dy);
            dx /= len; dy /= len;
            x = clampf (hx, 0.0121f, kWorldW - 0.0121f);
            y = clampf (hy, 0.0121f, kWorldH - 0.0121f);
            last = h.object;
        }
    }

    for (int i = 0; i < kObjects; ++i)
    {
        const auto& o = s.objects[(size_t) i];
        if (! o.used) continue;
        for (int c = 0; c < s.cells(); ++c)
            if (o.cells[(size_t) c] == Pinned)
            {
                bool there = false;
                for (int k = 0; k < p.count; ++k) there |= p.events[(size_t) k].object == i && cellOf (p.events[(size_t) k].beat, s.cells()) == c;
                Event e;
                e.beat = (float) c * 0.25f;
                e.velocity = (c % 4 == 0 ? 1.0f : 0.8f) * accent ((float) c * 0.25f);
                e.object = (uint8_t) i;
                e.source = FromPin;
                if (! there) add (p, e);
            }
    }
    dropMuted (s, p);

    // Trigger cables pass hits on, quieter each time. The queue is the event list itself.
    std::array<uint8_t, kMaxEvents> depth {};
    for (int i = 0; i < p.count; ++i)
    {
        const auto e = p.events[(size_t) i];
        if (depth[(size_t) i] >= 3) continue;
        for (auto& c : s.cables)
        {
            if (! c.used || c.modulate || c.from != e.object || c.to == c.from || ! s.objects[c.to].used) continue;
            Event t = e;
            t.object = c.to;
            t.source = FromCable;
            t.velocity *= 0.75f;
            t.beat += 0.25f * (float) c.delaySixteenths();
            if (t.beat >= p.beats - 0.001f) t.beat -= p.beats;
            if (add (p, t)) depth[(size_t) (p.count - 1)] = (uint8_t) (depth[(size_t) i] + 1);
        }
    }
    dropMuted (s, p);

    if (motion.smash > 0)
    {
        const int n = p.count;
        for (int i = 0; i < n; ++i)
        {
            const auto e = p.events[(size_t) i];
            const auto h = hash ((uint32_t) motion.cycle * 31u + (uint32_t) std::lround (e.beat * 48.0f), e.object + 77u);
            const float chance = motion.smash * (e.object < kObjects && s.objects[e.object].sound == Boom ? 0.35f : 0.8f);
            if (unit (h) >= chance) continue;
            const int repeats = 1 + (int) ((h & 0xff) * 4 / 256 * (0.4f + 0.6f * motion.smash) + 0.5f);
            const float gap = (h & 0x100) ? 0.125f : 0.0625f, climb = (h & 0x200) ? 3.0f : -4.0f;
            for (int r = 1; r <= repeats; ++r)
            {
                Event t = e;
                t.source = FromRatchet;
                t.beat += gap * (float) r;
                if (t.beat >= p.beats - 0.001f) t.beat -= p.beats;
                t.velocity *= 1.0f - 0.13f * (float) r;
                t.pitch = climb * (float) r;
                add (p, t);
            }
        }
    }
    for (int i = 0; i < p.count; ++i)
    {
        auto& e = p.events[(size_t) i];
        e.at = drags (s.objects[e.object].sound) ? (float) swung (e.beat, motion.swing) : e.beat;
    }
    std::sort (p.events.begin(), p.events.begin() + p.count,
               [] (const Event& a, const Event& b) { return a.at != b.at ? a.at < b.at : a.object < b.object; });
}
}

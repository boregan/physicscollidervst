#include "Groove.h"

namespace collider
{
Object makeObject (int sound, float x, float y, float angle)
{
    static constexpr float fold[kSounds]   = { 0.15f, 0.12f, 0.15f, 0.05f, 0.1f, 0.28f, 0.3f, 0.08f, 0.12f, 0.35f, 0.05f, 0.1f };
    static constexpr float spread[kSounds] = { 0, 0.4f, 0, 0, 0.3f, 0.8f, 0.6f, 0.4f, 0.7f, 0, 0, 0 };
    static constexpr float level[kSounds]  = { 0.85f, 0.7f, 0.8f, 0.6f, 0.55f, 0.7f, 0.7f, 0.6f, 0.6f, 0.75f, 0.7f, 0.65f };
    Object o;
    o.used = true;
    o.sound = (uint8_t) sound;
    o.kind = sound == Crack || sound == Tick ? 2 : sound == Boom ? 1 : 0;
    o.x = x; o.y = y; o.angle = angle;
    o.fold = fold[sound]; o.spread = spread[sound]; o.level = level[sound];
    return o;
}

namespace
{
enum Role { Kick, Snare, Hat, Perc, Bass, kRoles };
Role roleOf (int s)
{
    if (s == Boom) return Kick;
    if (s == Crack) return Snare;
    if (s == Tick || s == Spray) return Hat;
    if (s == Drop) return Bass;
    return Perc;
}

// X must land here, x good, . fine, - wrong
const char* templates[kStyles][5] = {
    { "X--..--x-.X-.-.-", "----X--.----X--.", "x.X.x.X.x.X.x.X.", "...x..x....x..x.", "X--x--x---X--x--" },   // garage: nearly straight, quiet sixteenths, held sub
    { "X--x--X-..X---x-", "----X-------X--.", "x.x.x.x.x.x.x.xx", "..x..x.x..x..x.x", "..x..x.x..x..x.x" },   // electro
    { "X---X---X---X---", "----x-------X---", ".-X.-.X.-.X.-.X.", "..x..x..x..x..x.", "..x..x..x..x..x." },   // techno
    { "X-x-------X--x--", "----X--x-x--X--x", "x.x.x.xxx.x.x.x.", ".x.x..x..x.x..x.", ".x.x..x..x.x..x." },   // broken
    { "X-----x---.x----", "--------X-----.x", "x.xxx.x.x.x.xxx.", "...x..x..x....x.", "...x..x..x....x." },   // halftime
    { "X------.--X-----", "----X-------X---", "..x...x...x...x.", "...x..x....x..x.", "...x..x....x..x." } }; // dub

float score (const Scene& s, int style, Pattern& p)
{
    solve (s, {}, p);
    const int cells = s.cells();
    std::array<std::array<bool, kMaxCells>, kRoles> on {};
    std::array<int, kObjects> hits {};
    float total = 0;
    for (int i = 0; i < p.count; ++i)
    {
        const auto& e = p.events[(size_t) i];
        const int cell = (int) std::floor (e.beat * 4.0f + 0.5f) % cells;
        const Role role = roleOf (s.objects[e.object].sound);
        ++hits[e.object];
        if (on[role][(size_t) cell] && role != Hat) { total -= 0.4f; continue; }
        on[role][(size_t) cell] = true;
        const char c = templates[style][role][cell % 16];
        const float w = role == Kick || role == Snare ? 1.6f : 1.0f;
        total += w * (c == 'X' ? 3.0f : c == 'x' ? 1.4f : c == '.' ? (role == Kick || role == Snare ? -0.9f : -0.25f) : -2.2f);
    }
    for (int r = 0; r < kRoles; ++r)
        for (int c = 0; c < cells; ++c)
            if (templates[style][r][c % 16] == 'X' && ! on[(size_t) r][(size_t) c]) total -= 1.5f;
    for (int i = 0; i < kObjects; ++i)
    {
        if (! s.objects[(size_t) i].used) continue;
        if (hits[(size_t) i] < s.bars) total -= 3.0f * (float) (s.bars - hits[(size_t) i]);   // nobody likes a drum that never plays
        const Role role = roleOf (s.objects[(size_t) i].sound);
        const float dense = (float) hits[(size_t) i] / (float) s.bars - (role == Hat ? 9.0f : 5.0f);
        if (dense > 0) total -= dense * 0.8f;
    }
    return total;
}

bool crowded (const Scene& s, int index)
{
    const auto& o = s.objects[(size_t) index];
    for (int i = 0; i < kObjects; ++i)
        if (i != index && s.objects[(size_t) i].used && std::hypot (s.objects[(size_t) i].x - o.x, s.objects[(size_t) i].y - o.y) < 0.24f) return true;
    return false;
}

void search (Scene& s, int style, Rng& rng, int tries, float reach)
{
    static thread_local Pattern p;
    float best = score (s, style, p);
    for (int t = 0; t < tries; ++t)
    {
        const float heat = reach * (1.0f - 0.8f * (float) t / (float) tries);
        Scene n = s;
        if (rng.next() < 0.25f)
        {
            auto& b = n.balls[(size_t) rng.below (kBalls)];
            if (! b.used) continue;
            b.angle += rng.bipolar() * heat * 2.0f;
            b.x = clampf (b.x + rng.bipolar() * heat * 0.4f, 0.1f, kWorldW - 0.1f);
            b.y = clampf (b.y + rng.bipolar() * heat * 0.3f, 0.1f, kWorldH - 0.1f);
        }
        else
        {
            const int i = rng.below (kObjects);
            auto& o = n.objects[(size_t) i];
            if (! o.used) continue;
            o.x = clampf (o.x + rng.bipolar() * heat * 0.8f, 0.14f, kWorldW - 0.14f);
            o.y = clampf (o.y + rng.bipolar() * heat * 0.5f, 0.12f, kWorldH - 0.12f);
            o.angle += rng.bipolar() * heat * 1.8f;
            if (crowded (n, i)) continue;
        }
        const float v = score (n, style, p);
        if (v >= best) { best = v; s = n; }
    }
}

/** Physics gets most of the way. Pin the hits a groove can't live without (so Chaos can't knock them out either)
    and mute the ones that trip it up. */
void finish (Scene& s, int style)
{
    static thread_local Pattern p;
    for (auto& o : s.objects) o.cells.fill (Follow);
    solve (s, {}, p);
    for (Role role : { Kick, Snare, Hat, Bass })
    {
        if (role == Bass && style != Garage) continue;
        int first = -1;
        for (int i = 0; i < kObjects; ++i)
            if (s.objects[(size_t) i].used && roleOf (s.objects[(size_t) i].sound) == role && first < 0) first = i;
        if (first < 0) continue;
        for (int i = 0; i < p.count; ++i)
        {
            const auto& e = p.events[(size_t) i];
            if (roleOf (s.objects[e.object].sound) != role) continue;
            const int c = (int) std::floor (e.beat * 4.0f + 0.5f) % s.cells();
            if (role != Hat && templates[style][role][c % 16] == '-') s.objects[e.object].cells[(size_t) c] = Muted;
        }
        for (int c = 0; c < s.cells(); ++c)
            if (templates[style][role][c % 16] == 'X') s.objects[(size_t) first].cells[(size_t) c] = Pinned;
    }
}

void flavour (Object& o, Rng& rng, float amount)
{
    static constexpr float keys[] = { 0, 0, 3, 5, 7, -5, 10, -2 };
    const auto& r = recipe (o.sound, o.kind);
    if (r.tuned) o.pitch = keys[rng.below (8)] + (o.sound == Drop ? 0.0f : 12.0f * (float) (rng.below (3) - 1));
    else o.pitch = std::round (rng.bipolar() * (o.sound == Boom ? 2.0f : 5.0f));
    o.decay = clampf (o.decay + rng.bipolar() * 0.22f * amount, 0.1f, 0.9f);
    o.zap = clampf (o.zap + rng.range (-0.2f, 0.4f) * amount, 0.1f, 1.0f);
    o.fold = clampf (o.fold + rng.range (-0.1f, 0.25f) * amount, 0.0f, 0.95f);
}
}

/** Its own dice, so choosing kinds never disturbs the pattern. Two hats in one world always differ. */
static void pickKinds (Scene& s, uint32_t seed)
{
    Rng rng (seed * 53u + 11u);
    int lastTick = 0;
    for (auto& o : s.objects)
    {
        if (! o.used) continue;
        const int count = kindCount (o.sound);
        o.kind = 0;
        if (o.sound == Crack) o.kind = (uint8_t) (1 + rng.below (count - 1));
        else if (o.sound == Tick)
        {
            do o.kind = (uint8_t) (1 + rng.below (count - 1)); while (o.kind == lastTick);
            lastTick = o.kind;
        }
        else if (o.sound != Boom && count > 1) o.kind = (uint8_t) rng.below (count);
    }
}

void dress (Scene& s, uint32_t seed)
{
    pickKinds (s, seed);
    Rng rng (seed * 71u + 29u);
    std::array<bool, 12> taken {};
    int turn = rng.below (2);
    for (auto& o : s.objects)
    {
        if (! o.used) continue;
        o.sample = 0; o.blend = 0;
        if (o.sound == Boom) { o.kind = rng.next() < 0.6f ? 1 : 2; o.pitch = (float) (rng.below (3) - 1); o.decay = rng.range (0.42f, 0.58f); o.zap = 0.5f; o.fold = 0.1f; continue; }
        if (roleOf (o.sound) != Perc && o.sound != Drop) continue;
        // Alternate struck things with strange ones, never the same one twice
        const bool warp = o.sound != Drop && (turn++ & 1) != 0;
        int kind = 0;
        for (int k = 0; k < 40; ++k) { kind = rng.below (6); if (! taken[(size_t) (kind + (warp ? 6 : 0))]) break; }
        taken[(size_t) (kind + (warp ? 6 : 0))] = true;
        const auto fresh = makeObject (warp ? Warp : Knock, o.x, o.y, o.angle);
        o.sound = fresh.sound; o.kind = (uint8_t) kind; o.spread = 0; o.fold = fresh.fold;
        o.level = warp ? 0.60f : 0.66f;
        o.pitch = std::round (rng.bipolar() * 4.0f);
        o.decay = rng.range (0.4f, 0.58f); o.zap = rng.range (0.4f, 0.65f);
    }
}

Scene generate (int style, uint32_t seed, int bars)
{
    Rng rng (seed * 97u + (uint32_t) style * 13u + 5u);
    Scene s;
    s.bars = bars;
    static constexpr uint8_t kits[kStyles][9] = {
        { Boom, Crack, Tick, Drop, Bleep, Zap, Glitch, Tick, Clang },
        { Boom, Crack, Tick, Zap, Bleep, Squelch, Glitch, Tick, Zap },
        { Boom, Crack, Tick, Squelch, Zap, Spray, Bleep, Clang, Tick },
        { Boom, Crack, Tick, Glitch, Zap, Clang, Bleep, Tick, Crack },
        { Boom, Crack, Tick, Drop, Zap, Glitch, Bleep, Spray, Tick },
        { Boom, Crack, Tick, Bleep, Zap, Drop, Clang, Spray, Squelch } };
    const int count = 7 + rng.below (3);

    // Several rough starts, then polish the most promising one
    Scene best;
    float bestScore = -1.0e9f;
    static thread_local Pattern p;
    for (int attempt = 0; attempt < 60; ++attempt)
    {
        Scene t;
        t.bars = bars;
        for (int i = 0; i < count; ++i)
        {
            for (int tries = 0; tries < 30; ++tries)
            {
                t.objects[(size_t) i] = makeObject (kits[style][i], rng.range (0.16f, kWorldW - 0.16f), rng.range (0.14f, kWorldH - 0.14f), rng.next() * kPi);
                if (! crowded (t, i)) break;
            }
            auto& o = t.objects[(size_t) i];
            o.disc = rng.next() < 0.22f;
            o.size = o.disc ? rng.range (0.06f, 0.09f) : rng.range (0.09f, 0.17f);
        }
        const int balls = 3 + rng.below (2);
        for (int b = 0; b < balls; ++b)
        {
            auto& q = t.balls[(size_t) b];
            q.used = true;
            q.x = rng.range (0.2f, kWorldW - 0.2f); q.y = rng.range (0.2f, kWorldH - 0.2f);
            q.angle = rng.next() * 2.0f * kPi;
            q.pace = rng.range (0.3f, 0.6f);
            q.grid = (style == Halftime || style == Broken) && b == 2 ? 4 : 2;
        }
        const float v = score (t, style, p);
        if (v > bestScore) { bestScore = v; best = t; }
    }
    s = best;
    search (s, style, rng, 7000, 0.5f);
    for (auto& o : s.objects) if (o.used) flavour (o, rng, 1.0f);
    if (style == Garage)
        for (auto& o : s.objects)
        {
            // The sub carries the track; everything tuned above it stays small
            if (o.sound == Drop) { o.decay = rng.range (0.88f, 0.96f); o.level = 0.9f; o.fold = std::min (o.fold, 0.35f); }
            else if (roleOf (o.sound) == Perc) o.level *= 0.74f;
            // Long, breathy hats fill the top end
            else if (o.sound == Tick)  { o.decay = rng.range (0.48f, 0.62f); o.level = 0.80f; }
            else if (o.sound == Spray) { o.decay = rng.range (0.60f, 0.75f); o.level = 0.75f; }
        }
    finish (s, style);

    // Patch it like a modular: one hit echoes into another drum, and one or two drums bend each other
    auto pick = [&] (int avoid) { for (int k = 0; k < 40; ++k) { const int i = 3 + rng.below (count - 3); if (i != avoid) return i; } return 3; };
    int a = pick (-1), b = pick (a);
    s.cables[0] = { true, true, (uint8_t) a, (uint8_t) b, rng.range (0.25f, 0.7f) };
    if (rng.next() < 0.7f) s.cables[1] = { true, false, 1, (uint8_t) pick (b), (float) (1 + 2 * rng.below (2)) / 7.0f };
    if (rng.next() < 0.5f) { a = pick (b); s.cables[2] = { true, true, (uint8_t) b, (uint8_t) a, rng.range (0.2f, 0.5f) }; }
    dress (s, seed);
    if (style == Garage) for (auto& o : s.objects) if (o.used && o.sound == Boom) o.kind = 1;       // the round one suits it best
    return s;
}

Scene vary (const Scene& original, uint32_t seed)
{
    Rng rng (seed);
    Scene s = original;
    // Judge it against whichever style it already resembles, so a variation keeps the feel
    static thread_local Pattern p;
    int style = 0;
    float best = -1.0e9f;
    for (int i = 0; i < kStyles; ++i) if (const float v = score (s, i, p); v > best) { best = v; style = i; }
    for (auto& o : s.objects)
        if (o.used)
        {
            o.angle += rng.bipolar() * 0.35f;
            const float pitch = o.pitch;
            flavour (o, rng, 0.5f);
            if (rng.next() < 0.7f) o.pitch = pitch;
        }
    for (auto& b : s.balls) if (b.used) b.angle += rng.bipolar() * 0.5f;
    search (s, style, rng, 2500, 0.2f);
    finish (s, style);
    return s;
}

const World& world (int i)
{
    //                                                 chaos  zap    fold   length smash  space  swing  vol
    static const World w[kWorlds] = {
        { "Sherbet",         Garage,    4, { 0,     0.50f, 0.22f, 0.42f, 0,     0.30f, 0.42f, 0 } },
        { "Fizzy Laces",     Garage,   11, { 0.05f, 0.58f, 0.28f, 0.38f, 0.10f, 0.35f, 0.50f, 0 } },
        { "Hard Boiled",     Garage,   22, { 0,     0.45f, 0.35f, 0.40f, 0.05f, 0.22f, 0.34f,     0 } },
        { "Cola Cubes",      Garage,   35, { 0.08f, 0.55f, 0.25f, 0.46f, 0,     0.45f, 0.50f, 0 } },
        { "Popping Candy",   Garage,   48, { 0.12f, 0.62f, 0.30f, 0.34f, 0.28f, 0.30f, 0.38f, 0 } },
        { "Parma Violet",    Garage,   61, { 0.04f, 0.42f, 0.18f, 0.55f, 0,     0.62f, 0.48f, 0 } },
        { "Tesla Funk",      Electro,  37, { 0,     0.50f, 0.28f, 0.40f, 0.08f, 0.32f, 0.35f, 0 } },
        { "Patch Bay Riot",  Electro,  23, { 0.05f, 0.65f, 0.45f, 0.42f, 0.18f, 0.28f, 0,     0 } },
        { "Four Volts",      Techno,    3, { 0,     0.48f, 0.30f, 0.45f, 0,     0.35f, 0.10f, 0 } },
        { "Coil Hypnosis",   Techno,   17, { 0.12f, 0.55f, 0.40f, 0.50f, 0.05f, 0.50f, 0.15f, 0 } },
        { "Short Circuit",   Broken,    7, { 0.10f, 0.65f, 0.40f, 0.38f, 0.30f, 0.25f, 0.20f, 0 } },
        { "Loose Wires",     Broken,   19, { 0.25f, 0.58f, 0.35f, 0.45f, 0.20f, 0.35f, 0.40f, 0 } },
        { "Heavy Water",     Halftime,  5, { 0,     0.55f, 0.45f, 0.62f, 0.10f, 0.45f, 0.10f, 0 } },
        { "Magnet Drag",     Halftime, 13, { 0.15f, 0.70f, 0.50f, 0.55f, 0.22f, 0.35f, 0.25f, 0 } },
        { "Deep Field",      Dub,       9, { 0.10f, 0.48f, 0.20f, 0.55f, 0,     0.80f, 0.30f, 0 } },
        { "Echo Chamber",    Dub,      27, { 0.20f, 0.55f, 0.28f, 0.50f, 0.06f, 0.90f, 0.40f, 0 } } };
    return w[(size_t) i];
}
}

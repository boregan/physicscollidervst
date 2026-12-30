#pragma once
#include "Types.h"

/** A world: drums placed in a box, balls that fly between them, cables that patch them together.
    solve() turns it into a drum pattern. It is a pure function, so the audio thread and the UI always agree. */
namespace collider
{
constexpr int kObjects = 12, kBalls = 4, kCables = 16, kMaxCells = 64, kMaxEvents = 1024, kMaxFlights = 132;
constexpr float kWorldW = 2.0f, kWorldH = 1.0f;

enum Sound : uint8_t { Boom, Zap, Crack, Tick, Spray, Bleep, Squelch, Clang, Glitch, Drop, Knock, Warp, kSounds };
inline const char* soundName (int s)
{
    static const char* n[] = { "Boom", "Zap", "Crack", "Tick", "Spray", "Bleep", "Squelch", "Clang", "Bubble", "Drop", "Knock", "Warp" };
    return n[s];
}

/** Several sounds come in different kinds. Kind 0 is the plain one and carries the sound's own name. */
constexpr int kKinds = 6;
inline const char* kindName (int sound, int kind)
{
    static const char* n[kSounds][kKinds - 1] = {
        { "Thump", "Stub" }, { "Sherbet", "Chirp" }, { "Tight", "Clap", "Loose", "Flam" }, { "Pin", "Crisp", "Grain", "Long", "Open" }, {},
        { "Toffee", "Jelly" }, {}, { "Chime", "Marble" }, { "Fizz", "Drip" }, {},
        { "Wood", "Tabla", "Rim", "Shaker", "Tin" }, { "Zip", "Suck", "Spring", "Crumble", "Gulp" } };
    return kind == 0 ? soundName (sound) : n[sound][kind - 1];
}
inline int kindCount (int sound) { int k = 1; while (k < kKinds && kindName (sound, k) != nullptr) ++k; return k; }

enum Cell : uint8_t { Follow, Pinned, Muted };

struct Object
{
    bool used = false, disc = false, mute = false;
    uint8_t sound = Boom, kind = 0;
    float x = 1, y = 0.5f, angle = 0, size = 0.14f;      // size: half length of a bar, radius of a disc
    float pitch = 0, decay = 0.5f, zap = 0.5f, fold = 0.2f, spread = 0, level = 0.75f;
    uint32_t sample = 0;                                  // which loaded one-shot, 0 for none
    float blend = 0;                                      // from the sample to the synth
    std::array<uint8_t, kMaxCells> cells {};              // per sixteenth: what the user decided about it
};

/** What to call a drum on screen. */
inline const char* drumName (const Object& o) { return o.sample != 0 && o.blend < 0.5f ? soundName (o.sound) : kindName (o.sound, o.kind); }

struct Ball
{
    bool used = false;
    float x = 0.3f, y = 0.5f, angle = 0.4f;
    float pace = 0.3f;                                    // distance covered in one grid step
    uint8_t grid = 2;
};
constexpr int kGrids = 5;
inline float gridBeats (int g) { static constexpr float b[kGrids] = { 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f }; return b[g]; }

struct Cable
{
    bool used = false, modulate = false;                  // trigger the target later, or bend its pitch with our audio
    uint8_t from = 0, to = 0;
    float amount = 0.4f;
    int delaySixteenths() const { return 1 + (int) (amount * 7.0f + 0.5f); }
};

struct Scene
{
    std::array<Object, kObjects> objects;
    std::array<Ball, kBalls> balls;
    std::array<Cable, kCables> cables;
    int bars = 2;
    int cells() const { return bars * 16; }
};

enum Source : uint8_t { FromBall, FromPin, FromCable, FromRatchet };

struct Event
{
    float beat = 0;           // position in the loop, on the grid
    float at = 0;             // when it actually plays: hats and percussion drag behind with swing
    float velocity = 1, timbre = 0, along = 0.5f, pitch = 0;
    uint8_t object = 0, source = FromBall;
};

struct Flight { float beat0, beat1, x0, y0, x1, y1; int object; };

struct Pattern
{
    std::array<Event, kMaxEvents> events;
    int count = 0;
    std::array<std::array<Flight, kMaxFlights>, kBalls> flights;
    std::array<int, kBalls> flightCount {};
    float beats = 8;
};

struct Motion { float chaos = 0, smash = 0; int cycle = 0; float swing = 0; };

void solve (const Scene&, const Motion&, Pattern&);

/** The kick, snare and sub never swing. Everything else hangs its in-between sixteenths behind them. */
inline bool drags (int sound) { return sound != Boom && sound != Crack && sound != Drop; }

/** Swing delays every second sixteenth, by up to a third of one. */
inline double swung (double beat, float swing)
{
    const double s = 0.0833 * swing, base = std::floor (beat * 2.0) * 0.5, u = beat - base;
    return base + (u < 0.25 ? u * (0.25 + s) / 0.25 : (0.25 + s) + (u - 0.25) * (0.25 - s) / 0.25);
}
}

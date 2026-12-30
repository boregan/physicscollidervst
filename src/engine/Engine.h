#pragma once
#include "Drum.h"
#include "Smear.h"
#include <atomic>

namespace collider
{
struct Controls { float chaos = 0, zap = 0.5f, fold = 0.35f, length = 0.5f, smash = 0, space = 0.3f, swing = 0, volumeDb = 0; };

struct Transport { bool playing = false; double beat = 0, bpm = 126; };

/** What the UI needs to stay in step. Written by the audio thread. */
struct Telemetry
{
    std::atomic<double> beat { 0 };                       // absolute position, swing removed
    std::atomic<bool> playing { false };
    std::array<std::atomic<uint32_t>, kObjects> hits {};  // counts up on every hit
    std::array<std::atomic<float>, kObjects> levels {};
    std::atomic<float> peak { 0 }, space { 0 };
    static constexpr uint32_t scopeSize = 1024;
    std::array<std::atomic<float>, scopeSize> scope {};
    std::atomic<uint32_t> scopeWrite { 0 };
};

class Engine
{
public:
    void prepare (double sampleRate);
    void reset();
    void setScene (const Scene& s);
    void setControls (const Controls& c) { controls = c; }
    void setTranspose (float semitones) { transpose = semitones; }
    void hit (int object, float velocity);                // MIDI or a click

    void render (float* left, float* right, int n, const Transport&);

    Telemetry telemetry;
    const Pattern& currentPattern() const { return pattern; }

private:
    void refreshPattern (int cycle);
    void fire (const Event&);
    void renderChunk (float* l, float* r, int n, double bpm);

    Scene scene;
    Controls controls;
    Pattern pattern;
    Motion solved { -1, -1, 0 };
    bool dirty = true, wasPlaying = false;
    double expected = -1;
    int cycle = 0, cursor = 0;
    uint32_t hitSeed = 1;
    float transpose = 0;

    std::array<Drum, kObjects> drums;
    std::array<float, kObjects> panL {}, panR {};
    std::array<std::array<Halver, 2>, 3> halvers;         // low drum, left, right; two stages
    int factor = 4;
    Chaos chaos;
    Smear smear;
    std::vector<float> echoL, echoR;
    int echoPos = 0;
    float echoTime = 0, echoLpL = 0, echoLpR = 0, echoHpL = 0, echoHpR = 0;
    float sr = 48000, duck = 0, subDuck = 0, limiter = 0, gain = 1, dcL = 0, dcR = 0, space = 0;
};
}

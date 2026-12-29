#pragma once
#include "ModalBank.h"
#include "Smear.h"
#include "World.h"
#include <atomic>

namespace collider
{
struct HitEvent { float x, y, along, force; int surface, material; };

/** Everything the UI draws. Written by the audio thread, read by the UI; no locks anywhere. */
struct Telemetry
{
    struct Dot { std::atomic<float> x { 0 }, y { 0 }, radius { 0 }, fade { 0 }; std::atomic<uint32_t> id { 0 }; std::atomic<int> material { 0 }; };
    std::array<Dot, kMaxParticles> dots;                 // id == 0 means empty
    std::array<std::atomic<float>, kMaxModes> modes {};
    std::array<std::atomic<float>, 3> chaos {};
    std::atomic<float> gx { 0 }, gy { 0 }, zapLevel { 0 }, zapOctave { 0 }, smear { 0 }, peakL { 0 }, peakR { 0 };
    std::atomic<int> voices { 0 }, particles { 0 };

    static constexpr uint32_t hitSize = 256, scopeSize = 2048;
    void push (const HitEvent& h)
    {
        const auto w = hitWrite.load (std::memory_order_relaxed);
        if (w - hitRead.load (std::memory_order_acquire) >= hitSize) return;   // UI closed or busy: drop it
        hits[w % hitSize] = h;
        hitWrite.store (w + 1, std::memory_order_release);
    }
    bool pop (HitEvent& h)
    {
        const auto r = hitRead.load (std::memory_order_relaxed);
        if (r == hitWrite.load (std::memory_order_acquire)) return false;
        h = hits[r % hitSize];
        hitRead.store (r + 1, std::memory_order_release);
        return true;
    }
    std::array<std::atomic<float>, scopeSize> scope {};
    std::atomic<uint32_t> scopeWrite { 0 };

private:
    std::array<HitEvent, hitSize> hits {};
    std::atomic<uint32_t> hitWrite { 0 }, hitRead { 0 };
};

class Engine
{
public:
    void prepare (double sampleRate);
    void reset();
    void setParams (const Params& p) { params = p; }

    void noteOn (int note, float velocity);
    void noteOff (int note);
    void setSustain (bool down);
    void setPitchBend (float semitones) { bend = semitones; }
    void allNotesOff();

    /** Renders n samples (any n; the control tick keeps its own phase so block size doesn't change the sound). */
    void render (float* left, float* right, int n);
    void publish();

    int activeVoices() const;
    Telemetry telemetry;

private:
    struct Voice
    {
        std::array<ModalBank, kSurfaces> banks;
        Zap zap;
        int note = 60;
        float velocity = 0, streamClock = 0;
        bool active = false, held = false, sustained = false;
        uint32_t started = 0;
    };

    void tick();
    void launch (int voiceIndex);
    void spawnOne (int voiceIndex, float offsetDegrees, float speedScale);
    void impact (const Impact&);
    void release (int voiceIndex);
    void renderChunk (float* l, float* r, int n);

    Params params;
    World world;
    Chaos chaos;
    Smear smear;
    Rng rng;
    std::array<Voice, kVoices> voices;
    float sr = 44100, bend = 0, bendNow = 0;
    float gain = 0, width = 1, drive = 0, limiter = 0;
    float dcL = 0, dcR = 0, residualL = 0, residualR = 0, lastL = 0, lastR = 0;
    float tiltX = 0, tiltY = 0;
    int tickPhase = 0;
    bool pedal = false, declick = false;
    uint32_t clock = 0;
};
}

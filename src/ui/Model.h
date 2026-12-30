#pragma once
#include "../PluginProcessor.h"
#include "Theme.h"

struct Selection
{
    enum Kind { nothing, drum, ball, cable } kind = nothing;
    int index = -1;
    bool operator== (const Selection& o) const { return kind == o.kind && index == o.index; }
    bool operator!= (const Selection& o) const { return ! (*this == o); }
};

/** The editor's copy of the world, with undo. Refreshed once per frame. */
class Model
{
public:
    explicit Model (ColliderProcessor& p) : processor (p), scene (p.getScene()), version (p.sceneVersion()) { resolve(); }

    ColliderProcessor& processor;
    collider::Scene scene;
    collider::Pattern pattern;
    Selection selection;

    // Live view of the transport, updated by refresh()
    bool playing = false;
    float beat = 0;                                   // position in the loop
    int cycle = 0;
    float dt = 0, time = 0;
    std::array<float, collider::kObjects> flash {};   // 1 at the moment of a hit, fading
    std::array<bool, collider::kObjects> struck {};   // hit during this frame

    /** Change the world. Set undoable once per gesture, on its first change. */
    template <typename Fn> void edit (bool undoable, Fn&& fn)
    {
        if (undoable) { undoStack.push_back (scene); if (undoStack.size() > 100) undoStack.erase (undoStack.begin()); redoStack.clear(); }
        fn (scene);
        publish();
    }
    void undo() { step (undoStack, redoStack); }
    void redo() { step (redoStack, undoStack); }
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }

    void refresh (float seconds)
    {
        dt = seconds; time += seconds;
        auto& t = processor.telemetry();
        playing = t.playing.load();
        const double loop = scene.bars * 4.0, b = t.beat.load();
        const int c = (int) std::floor (b / loop);
        beat = (float) (b - c * loop);
        const auto controls = processor.controls();
        const auto v = processor.sceneVersion();
        if (v != version) { scene = processor.getScene(); version = v; validate(); dirty = true; }
        if (dirty || c != cycle || controls.chaos != solvedChaos || controls.smash != solvedSmash || controls.swing != solvedSwing) { cycle = c; resolve(); }
        for (size_t i = 0; i < flash.size(); ++i)
        {
            const auto n = t.hits[i].load();
            struck[i] = n != seen[i];
            seen[i] = n;
            flash[i] = struck[i] ? 1.0f : flash[i] * std::exp (-dt * 7.0f);
        }
    }

    void remove (Selection s)
    {
        if (s.kind == Selection::nothing) return;
        edit (true, [s] (collider::Scene& w)
        {
            if (s.kind == Selection::ball) w.balls[(size_t) s.index].used = false;
            if (s.kind == Selection::cable) w.cables[(size_t) s.index].used = false;
            if (s.kind != Selection::drum) return;
            w.objects[(size_t) s.index] = {};
            for (auto& c : w.cables) if (c.from == s.index || c.to == s.index) c.used = false;
        });
        selection = {};
    }

    int addDrum (collider::Object o)
    {
        for (int i = 0; i < collider::kObjects; ++i)
            if (! scene.objects[(size_t) i].used)
            {
                edit (true, [&] (collider::Scene& w) { w.objects[(size_t) i] = o; });
                selection = { Selection::drum, i };
                processor.audition (i);
                return i;
            }
        return -1;
    }
    bool addBall()
    {
        for (int i = 0; i < collider::kBalls; ++i)
            if (! scene.balls[(size_t) i].used)
            {
                edit (true, [i] (collider::Scene& w) { w.balls[(size_t) i] = { true, 0.4f + 0.4f * (float) i, 0.5f, 0.6f + (float) i, 0.4f, 2 }; });
                selection = { Selection::ball, i };
                return true;
            }
        return false;
    }

private:
    std::vector<collider::Scene> undoStack, redoStack;
    uint32_t version;
    std::array<uint32_t, collider::kObjects> seen {};
    float solvedChaos = 0, solvedSmash = 0, solvedSwing = 0;
    bool dirty = true;

    void step (std::vector<collider::Scene>& from, std::vector<collider::Scene>& to)
    {
        if (from.empty()) return;
        to.push_back (scene);
        scene = from.back();
        from.pop_back();
        validate();
        publish();
    }
    void validate()
    {
        const auto i = (size_t) std::max (0, selection.index);
        if ((selection.kind == Selection::drum && ! scene.objects[i].used) || (selection.kind == Selection::ball && ! scene.balls[i].used)
            || (selection.kind == Selection::cable && ! scene.cables[i].used)) selection = {};
    }
    void publish() { processor.setScene (scene); version = processor.sceneVersion(); resolve(); }
    void resolve()
    {
        const auto c = processor.controls();
        solvedChaos = c.chaos; solvedSmash = c.smash; solvedSwing = c.swing;
        collider::solve (scene, { c.chaos, c.smash, cycle, c.swing }, pattern);
        dirty = false;
    }
};

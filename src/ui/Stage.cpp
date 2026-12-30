#include "Stage.h"

using namespace juce;
using namespace collider;

Stage::Stage (Model& m) : model (m)
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
    setTitle ("Chamber");
}

Stage::P Stage::jack (const Object& o) const
{
    const float reach = o.disc ? o.size * scale() + 15.0f : 19.0f;
    return centre (o) + P (std::sin (o.angle), -std::cos (o.angle)) * reach;
}

Path Stage::wire (P a, P b, float sway) const
{
    Path p;
    const float sag = 22.0f + a.getDistanceFrom (b) * 0.22f;
    p.startNewSubPath (a);
    p.cubicTo (a.x + (b.x - a.x) * 0.25f + sway, a.y + sag, a.x + (b.x - a.x) * 0.75f + sway, b.y + sag, b.x, b.y);
    return p;
}

Stage::Grab Stage::find (P p) const
{
    const auto& s = model.scene;
    // Handles of the selected thing win, then balls, then drums, then cables
    auto drumParts = [&] (int i) -> Part
    {
        const auto& o = s.objects[(size_t) i];
        const auto c = centre (o);
        const P along (std::cos (o.angle) * o.size * scale(), std::sin (o.angle) * o.size * scale());
        const bool selected = model.selection == Selection { Selection::drum, i };
        if ((selected || (hover.what == Selection { Selection::drum, i })) && p.getDistanceFrom (jack (o)) < 10) return Part::jack;
        if (! o.disc && p.getDistanceFrom (c + along) < 11) return Part::endB;
        if (! o.disc && p.getDistanceFrom (c - along) < 11) return Part::endA;
        if (o.disc && std::abs (p.getDistanceFrom (c) - o.size * scale()) < 5) return Part::rim;
        if (o.disc && p.getDistanceFrom (c) < o.size * scale()) return Part::body;
        P nearest;
        if (! o.disc && Line<float> (c - along, c + along).getDistanceFromPoint (p, nearest) < 11) return Part::body;
        return Part::none;
    };
    if (model.selection.kind == Selection::drum)
        if (const auto part = drumParts (model.selection.index); part != Part::none) return { model.selection, part };
    for (int i = 0; i < kBalls; ++i)
    {
        const auto& b = s.balls[(size_t) i];
        if (! b.used) continue;
        if (p.getDistanceFrom (aimTip (b)) < 12) return { { Selection::ball, i }, Part::aim };
        if (p.getDistanceFrom (toScreen (b.x, b.y)) < 14) return { { Selection::ball, i }, Part::body };
    }
    for (int i = kObjects; --i >= 0;)
        if (s.objects[(size_t) i].used)
            if (const auto part = drumParts (i); part != Part::none) return { { Selection::drum, i }, part };
    for (int i = 0; i < kCables; ++i)
        if (const auto& c = s.cables[(size_t) i]; c.used)
        {
            P nearest;
            wire (centre (s.objects[c.from]), centre (s.objects[c.to]), 0).getNearestPoint (p, nearest);
            if (nearest.getDistanceFrom (p) < 8) return { { Selection::cable, i }, Part::wire };
        }
    return {};
}

void Stage::mouseMove (const MouseEvent& e)
{
    pointer = e.position;
    hover = find (e.position);
    setMouseCursor (hover.part == Part::none ? MouseCursor::NormalCursor : hover.part == Part::wire ? MouseCursor::PointingHandCursor
                  : hover.part == Part::body ? MouseCursor::DraggingHandCursor : MouseCursor::CrosshairCursor);
}

void Stage::mouseDown (const MouseEvent& e)
{
    grabKeyboardFocus();
    pointer = e.position;
    held = find (e.position);
    changed = false;
    model.selection = held.what;
    if (held.what.kind == Selection::drum)
    {
        const auto& o = model.scene.objects[(size_t) held.what.index];
        offset = centre (o) - e.position;
        if (held.part != Part::jack) model.processor.audition (held.what.index);
        if (e.mods.isPopupMenu()) { model.remove (held.what); held = {}; }
    }
    else if (held.what.kind == Selection::ball)
    {
        const auto& b = model.scene.balls[(size_t) held.what.index];
        offset = toScreen (b.x, b.y) - e.position;
    }
}

void Stage::mouseDrag (const MouseEvent& e)
{
    pointer = e.position;
    if (held.part == Part::none || held.part == Part::wire || held.part == Part::jack || (! changed && e.getDistanceFromDragStart() < 3)) return;
    const bool first = ! std::exchange (changed, true);
    const auto at = (e.position + offset) / scale();
    const auto raw = e.position / scale();
    const auto i = (size_t) held.what.index;
    const auto part = held.part;
    const bool snap = e.mods.isShiftDown();
    auto snapped = [snap] (float a) { return snap ? std::round (a / (kPi / 12.0f)) * (kPi / 12.0f) : a; };

    model.edit (first, [&] (Scene& s)
    {
        if (held.what.kind == Selection::ball)
        {
            auto& b = s.balls[i];
            if (part == Part::aim) b.angle = snapped (std::atan2 (raw.y - b.y, raw.x - b.x));
            else { b.x = clampf (at.x, 0.03f, kWorldW - 0.03f); b.y = clampf (at.y, 0.03f, kWorldH - 0.03f); }
            return;
        }
        auto& o = s.objects[i];
        const P rel (raw.x - o.x, raw.y - o.y);
        if (part == Part::body) { o.x = clampf (at.x, 0.05f, kWorldW - 0.05f); o.y = clampf (at.y, 0.05f, kWorldH - 0.05f); }
        else if (part == Part::rim) o.size = clampf (rel.getDistanceFromOrigin(), 0.04f, 0.3f);
        else
        {
            o.size = clampf (rel.getDistanceFromOrigin(), 0.05f, 0.45f);
            o.angle = snapped (std::atan2 (rel.y, rel.x) + (part == Part::endA ? kPi : 0.0f));
        }
    });
}

void Stage::mouseUp (const MouseEvent& e)
{
    if (held.part == Part::jack)
    {
        const auto target = find (e.position).what;
        if (target.kind == Selection::drum && target.index != held.what.index)
            for (int i = 0; i < kCables; ++i)
                if (! model.scene.cables[(size_t) i].used)
                {
                    const auto from = (uint8_t) held.what.index, to = (uint8_t) target.index;
                    model.edit (true, [=] (Scene& s) { s.cables[(size_t) i] = { true, false, from, to, 2.0f / 7.0f }; });
                    model.selection = { Selection::cable, i };
                    break;
                }
    }
    held = {};
}

void Stage::mouseDoubleClick (const MouseEvent& e)
{
    if (find (e.position).part != Part::none) return;
    model.addDrum (makeObject (lastSound, e.position.x / scale(), e.position.y / scale(), 0.6f));
}

bool Stage::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) { model.remove (model.selection); return true; }
    if (k == KeyPress ('z', ModifierKeys::commandModifier, 0)) { model.undo(); return true; }
    if (k == KeyPress ('z', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)) { model.redo(); return true; }
    return false;
}

/** A sample dropped on a drum goes onto that drum. Dropped in the open, it becomes a new one. */
void Stage::filesDropped (const StringArray& files, int x, int y)
{
    ghostSound = -1;
    auto& bank = model.processor.samples;
    const File f (files[0]);
    const int hits = bank.hitsIn (f);
    if (hits == 0) return;
    const auto id = bank.idOf (f.getFullPathName() + "|" + String (hits > 1 ? 1 : 0));
    const auto under = find (P ((float) x, (float) y)).what;
    if (under.kind == Selection::drum)
    {
        model.edit (true, [=] (Scene& s) { auto& o = s.objects[(size_t) under.index]; o.sample = id; o.blend = 0; });
        model.selection = under;
        model.processor.audition (under.index);
        return;
    }
    auto o = makeObject (Knock, clampf ((float) x / scale(), 0.08f, kWorldW - 0.08f), clampf ((float) y / scale(), 0.08f, kWorldH - 0.08f), 0.6f);
    o.sample = id;
    model.addDrum (o);
}

void Stage::itemDropped (const SourceDetails& d)
{
    ghostSound = -1;
    lastSound = d.description;
    model.addDrum (makeObject (lastSound, clampf ((float) d.localPosition.x / scale(), 0.08f, kWorldW - 0.08f),
                               clampf ((float) d.localPosition.y / scale(), 0.08f, kWorldH - 0.08f), 0.6f));
}

Stage::P Stage::ballPosition (int ball, float beat, int* flight) const
{
    const auto& p = model.pattern;
    const auto& f = p.flights[(size_t) ball];
    const int n = p.flightCount[(size_t) ball];
    for (int i = 0; i < n; ++i)
        if (beat < f[(size_t) i].beat1 || i == n - 1)
        {
            const auto& q = f[(size_t) i];
            const float k = clampf ((beat - q.beat0) / (q.beat1 - q.beat0), 0, 1);
            if (flight != nullptr) *flight = i;
            return toScreen (q.x0 + (q.x1 - q.x0) * k, q.y0 + (q.y1 - q.y0) * k);
        }
    return {};
}

void Stage::tick()
{
    for (auto& s : sparks) s.age += model.dt;
    for (auto& r : rings) r.age += model.dt;
    for (auto& p : pulse) p += model.dt * 3.2f;

    const auto& s = model.scene;
    for (int i = 0; i < kObjects; ++i)
    {
        const auto& o = s.objects[(size_t) i];
        if (! model.struck[(size_t) i] || ! o.used) continue;
        const auto c = theme::sound (o.sound);
        P at = centre (o);
        float nearest = 60;                                    // put the flash where the ball actually is
        for (int b = 0; b < kBalls; ++b)
            if (s.balls[(size_t) b].used && model.playing)
                if (const auto q = ballPosition (b, model.beat); q.getDistanceFrom (at) < nearest) { nearest = q.getDistanceFrom (at); at = q; }
        rings[nextRing++ % rings.size()] = { at, 0, o.sound == Boom || o.sound == Drop ? 1.0f : 0.55f, c };
        Random r;
        for (int k = 0; k < 3; ++k)
        {
            const float a = r.nextFloat() * 2 * kPi, d = 30.0f + r.nextFloat() * 60.0f;
            sparks[nextSpark++ % sparks.size()] = { at, at + P (std::cos (a), std::sin (a)) * d, 0, c };
        }
        for (int k = 0; k < kCables; ++k)
            if (const auto& q = s.cables[(size_t) k]; q.used && q.from == i) pulse[(size_t) k] = 0;
    }
    for (int b = 0; b < kBalls; ++b)
    {
        auto& t = trails[(size_t) b];
        const auto& ball = s.balls[(size_t) b];
        const auto p = model.playing && ball.used ? ballPosition (b, model.beat) : toScreen (ball.x, ball.y);
        const bool jumped = p.getDistanceFrom (t[0]) > 160.0f;      // relaunched at the top of the loop
        for (size_t k = t.size() - 1; k > 0; --k) t[k] = jumped ? p : t[k - 1];
        t[0] = p;
    }
    repaint();
}

void Stage::lightning (Graphics& g, P a, P b, Colour c, float strength, int seed)
{
    Random r (seed);
    const auto d = b - a;
    const float len = d.getDistanceFromOrigin();
    if (len < 2) return;
    const P normal (-d.y / len, d.x / len);
    const int n = jlimit (3, 24, (int) (len / 9.0f));
    Path p;
    p.startNewSubPath (a);
    for (int i = 1; i < n; ++i)
    {
        const float k = (float) i / (float) n;
        const auto q = a + d * k + normal * ((r.nextFloat() - 0.5f) * 20.0f * std::sin (k * kPi));
        p.lineTo (q);
        if (r.nextFloat() < 0.18f) { p.lineTo (q + P (r.nextFloat() - 0.5f, r.nextFloat() - 0.5f) * 30.0f); p.startNewSubPath (q); }
    }
    p.lineTo (b);
    g.setColour (c.withAlpha (0.28f * strength)); g.strokePath (p, PathStrokeType (6.0f));
    g.setColour (c.interpolatedWith (Colours::white, 0.6f).withAlpha (strength)); g.strokePath (p, PathStrokeType (1.4f));
}

void Stage::drawLattice (Graphics& g)
{
    // A sheet of dots that every hit punches a shockwave through
    const int nx = 44, ny = 22;
    const float cell = (float) getWidth() / (float) nx;
    const float beatGlow = model.playing ? 0.10f * std::exp (-3.0f * (model.beat - std::floor (model.beat))) : 0.0f;
    for (int y = 0; y < ny; ++y)
        for (int x = 0; x < nx; ++x)
        {
            P p (((float) x + 0.5f) * cell, ((float) y + 0.5f) * cell);
            float heat = 0;
            Colour tint = theme::dim;
            P push;
            for (auto& r : rings)
            {
                if (r.age > 0.8f) continue;
                const auto d = p - r.at;
                const float dist = d.getDistanceFromOrigin() + 0.1f, front = dist - r.age * 520.0f;
                if (std::abs (front) > 70) continue;
                const float w = r.power * std::exp (-front * front / 700.0f) * (1.0f - r.age / 0.8f);
                push += d / dist * (w * 14.0f);
                if (w > heat) { heat = w; tint = r.colour; }
            }
            p += push;
            const float s = 1.3f + heat * 3.2f;
            g.setColour (tint.withAlpha (jmin (1.0f, 0.20f + beatGlow + heat)));
            g.fillRect (p.x - s * 0.5f, p.y - s * 0.5f, s, s);
        }
}

void Stage::drawPaths (Graphics& g)
{
    for (int b = 0; b < kBalls; ++b)
    {
        if (! model.scene.balls[(size_t) b].used) continue;
        const bool selected = model.selection == Selection { Selection::ball, b };
        const int n = model.pattern.flightCount[(size_t) b];
        int now = 0;
        if (model.playing) ballPosition (b, model.beat, &now);
        // The road ahead: the whole loop for a selected ball, otherwise the next few flights
        const int last = selected ? n : jmin (n, now + 5);
        for (int i = selected ? 0 : now; i < last; ++i)
        {
            const auto& f = model.pattern.flights[(size_t) b][(size_t) i];
            const float fade = selected ? 0.34f : 0.34f * (1.0f - (float) (i - now) / 5.0f);
            const auto p0 = toScreen (f.x0, f.y0), p1 = toScreen (f.x1, f.y1);
            g.setColour (theme::volt.withAlpha (fade));
            g.drawLine ({ p0, p1 }, 1.0f);
            // One tick per sixteenth, so distance reads as time
            const int ticks = roundToInt ((f.beat1 - f.beat0) * 4.0f);
            for (int k = 1; k < ticks; ++k)
            {
                const auto q = p0 + (p1 - p0) * ((float) k / (float) ticks);
                g.fillEllipse (Rectangle<float> (3.6f, 3.6f).withCentre (q));
            }
        }
    }
}

void Stage::drawCables (Graphics& g)
{
    const auto& s = model.scene;
    for (int i = 0; i < kCables; ++i)
    {
        const auto& c = s.cables[(size_t) i];
        if (! c.used) continue;
        const auto col = theme::sound (s.objects[c.from].sound);
        const float energy = model.flash[c.from];
        const auto path = wire (centre (s.objects[c.from]), centre (s.objects[c.to]), std::sin (model.time * 1.1f + (float) i) * 3.0f + energy * 7.0f * std::sin (model.time * 45.0f));
        const bool lit = model.selection == Selection { Selection::cable, i } || hover.what == Selection { Selection::cable, i };
        g.setColour (Colours::black.withAlpha (0.5f)); g.strokePath (path, PathStrokeType (6.5f));
        g.setColour (col.withMultipliedBrightness (lit ? 1.0f : 0.62f)); g.strokePath (path, PathStrokeType (lit ? 4.5f : 3.4f));
        if (c.modulate)
        {
            // Audio is running through this one: draw it live
            const float len = path.getLength();
            Path wave;
            for (int k = 0; k <= 60; ++k)
            {
                const float d = (float) k / 60.0f;
                const auto q = path.getPointAlongPath (len * d);
                const P r (q.x, q.y + energy * 8.0f * std::sin (d * 50.0f - model.time * 40.0f) * std::sin (d * kPi));
                k == 0 ? wave.startNewSubPath (r) : wave.lineTo (r);
            }
            g.setColour (Colours::white.withAlpha (0.25f + 0.7f * energy)); g.strokePath (wave, PathStrokeType (1.2f));
        }
        else if (pulse[(size_t) i] < 1)
        {
            const auto q = path.getPointAlongPath (path.getLength() * pulse[(size_t) i]);
            g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (9, 9).withCentre (q));
        }
    }
    if (held.part == Part::jack)
    {
        const auto col = theme::sound (s.objects[(size_t) held.what.index].sound);
        g.setColour (col); g.strokePath (wire (jack (s.objects[(size_t) held.what.index]), pointer, 0), PathStrokeType (4.0f));
        g.fillEllipse (Rectangle<float> (11, 11).withCentre (pointer));
    }
}

void Stage::drawDrums (Graphics& g)
{
    for (int i = 0; i < kObjects; ++i)
    {
        const auto& o = model.scene.objects[(size_t) i];
        if (! o.used) continue;
        const Selection me { Selection::drum, i };
        const bool selected = model.selection == me, over = hover.what == me;
        const float f = model.flash[(size_t) i];
        const auto col = o.mute ? theme::track : theme::sound (o.sound);
        const auto c = centre (o);
        const P dir (std::cos (o.angle), std::sin (o.angle)), up (dir.y, -dir.x);
        const float r = o.size * scale();

        Path body;
        if (o.disc)
        {
            // Rings like a struck plate
            for (int k = 0; k <= 72; ++k)
            {
                const float a = (float) k / 72.0f * 2 * kPi;
                const auto q = c + P (std::cos (a), std::sin (a)) * (r + f * 6.0f * std::sin (a * 5.0f + model.time * 60.0f));
                k == 0 ? body.startNewSubPath (q) : body.lineTo (q);
            }
            body.closeSubPath();
            g.setColour (col.withAlpha (0.10f + 0.5f * f)); g.fillPath (body);
        }
        else
            for (int k = 0; k <= 30; ++k)
            {
                // Vibrates like a plucked string, held at both ends
                const float u = (float) k / 15.0f - 1.0f;
                const auto q = c + dir * (u * r) + up * (f * 11.0f * std::cos (u * kPi * 0.5f) * std::sin (model.time * 75.0f + u * 4.0f));
                k == 0 ? body.startNewSubPath (q) : body.lineTo (q);
            }
        g.setColour (col.withAlpha (0.14f + 0.35f * f));
        g.strokePath (body, PathStrokeType (15.0f + 16.0f * f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (col.interpolatedWith (Colours::white, f * 0.75f));
        g.strokePath (body, PathStrokeType (o.disc ? 4.0f : 7.0f, PathStrokeType::curved, PathStrokeType::rounded));

        if (selected || over)
        {
            g.setColour (theme::text);
            if (! o.disc) for (float e : { -1.0f, 1.0f }) g.fillEllipse (Rectangle<float> (selected ? 11.0f : 8.0f, selected ? 11.0f : 8.0f).withCentre (c + dir * (e * r)));
            const auto j = jack (o);
            g.setColour (theme::ink); g.fillEllipse (Rectangle<float> (15, 15).withCentre (j));
            g.setColour (col); g.drawEllipse (Rectangle<float> (14, 14).withCentre (j), 2.5f);
        }
        g.setFont (theme::font (15, theme::semibold));
        const auto label = c - up * (o.disc ? 0.0f : 18.0f + 16.0f * std::abs (up.x));
        const auto box = Rectangle<float> (64, 18).withCentre (label);
        g.setColour (o.disc ? theme::text : col.interpolatedWith (theme::text, 0.35f));
        g.drawText (drumName (o), box, Justification::centred, false);
    }
}

void Stage::drawBalls (Graphics& g)
{
    for (int b = 0; b < kBalls; ++b)
    {
        const auto& ball = model.scene.balls[(size_t) b];
        if (! ball.used) continue;
        const Selection me { Selection::ball, b };
        const bool lit = model.selection == me || hover.what == me;
        const auto home = toScreen (ball.x, ball.y), tip = aimTip (ball);

        g.setColour (theme::volt.withAlpha (lit ? 0.95f : 0.45f));
        g.drawEllipse (Rectangle<float> (20, 20).withCentre (home), 1.6f);
        g.drawLine ({ home + (tip - home) * (10.0f / tip.getDistanceFrom (home)), tip }, 1.6f);
        Path head; head.addTriangle (0, -7, -5, 5, 5, 5);
        g.fillPath (head, AffineTransform::rotation (ball.angle + kPi * 0.5f).translated (tip));

        const auto& t = trails[(size_t) b];
        for (size_t k = 1; k < t.size(); ++k)
        {
            const float fade = 1.0f - (float) k / (float) t.size();
            g.setColour (theme::volt.withAlpha (0.65f * fade * fade));
            g.drawLine ({ t[k - 1], t[k] }, 9.0f * fade);
        }
        ColourGradient glow (theme::volt.withAlpha (0.5f), t[0], theme::volt.withAlpha (0.0f), t[0] + P (26, 0), true);
        g.setGradientFill (glow);
        g.fillEllipse (Rectangle<float> (52, 52).withCentre (t[0]));
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (11, 11).withCentre (t[0]));
    }
}

void Stage::paint (Graphics& g)
{
    g.fillAll (theme::well);
    drawLattice (g);
    drawPaths (g);
    drawCables (g);
    drawDrums (g);
    for (auto& r : rings)
        if (r.age < 0.5f)
        {
            const float k = r.age / 0.5f, size = 12.0f + 110.0f * std::sqrt (k) * r.power;
            g.setColour (r.colour.withAlpha ((1 - k) * (1 - k)));
            g.drawEllipse (Rectangle<float> (size * 2, size * 2).withCentre (r.at), 1.0f + 5.0f * (1 - k));
        }
    int seed = (int) (model.time * 30.0f) * 97;
    for (auto& s : sparks) { ++seed; if (s.age < 0.16f) lightning (g, s.a, s.b, s.colour, 1.0f - s.age / 0.16f, seed); }
    // A drum firing through a cable arcs straight across to its target
    for (auto& c : model.scene.cables)
        if (c.used && model.flash[c.from] > 0.55f)
            lightning (g, centre (model.scene.objects[c.from]), centre (model.scene.objects[c.to]), theme::sound (model.scene.objects[c.from].sound), (model.flash[c.from] - 0.55f) * 2.0f, ++seed);
    drawBalls (g);
    if (ghostSound >= 0)
    {
        g.setColour (theme::sound (ghostSound).withAlpha (0.8f));
        g.drawLine ({ ghost - P (52, 35), ghost + P (52, 35) }, 7.0f);
    }
    bool any = false;
    for (auto& o : model.scene.objects) any |= o.used;
    if (! any)
    {
        g.setColour (theme::dim); g.setFont (theme::font (22));
        g.drawText ("Drag a sound in from the right, or double-click anywhere", getLocalBounds(), Justification::centred, false);
    }
    g.setColour (theme::line); g.drawRect (getLocalBounds(), 2);
}

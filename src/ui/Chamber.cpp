#include "Chamber.h"

using namespace juce;
static const char* wallIds[] = { pid::wallTop, pid::wallBottom, pid::wallLeft, pid::wallRight };

Chamber::Chamber (State& s, std::function<void (bool)> a) : state (s), audition (std::move (a))
{
    setOpaque (true);
    setTitle ("Particle chamber");
}

void Chamber::resized()
{
    centre = getLocalBounds().toFloat().getCentre();
    half = (float) jmin (getWidth(), getHeight()) * 0.5f - 30.0f;
    const auto c = centre.toInt();
    const int h = (int) half + 17;
    chips = { Rectangle<int> (110, 22).withCentre (c.translated (0, -h)), Rectangle<int> (110, 22).withCentre (c.translated (0, h)),
              Rectangle<int> (22, 110).withCentre (c.translated (-h, 0)), Rectangle<int> (22, 110).withCentre (c.translated (h, 0)) };
}

Chamber::Point Chamber::emitter() const { return toScreen (value (pid::emitX) * shownSize, value (pid::emitY) * shownSize); }

Chamber::Point Chamber::aimTip() const
{
    const float a = degreesToRadians (value (pid::angle));
    return emitter() + Point (std::cos (a), std::sin (a)) * (26.0f + 2.6f * value (pid::speed));
}

int Chamber::wallAt (juce::Point<int> p) const
{
    for (int i = 0; i < 4; ++i) if (chips[(size_t) i].expanded (4).contains (p)) return i;
    return -1;
}

void Chamber::setParam (const char* id, float v)
{
    auto* p = state.getParameter (id);
    p->setValueNotifyingHost (p->convertTo0to1 (v));
}

String Chamber::getTooltip()
{
    if (hoverWall >= 0) return "Choose this wall's material";
    return {};
}

void Chamber::mouseMove (const MouseEvent& e)
{
    hoverWall = wallAt (e.getPosition());
    const bool grab = e.position.getDistanceFrom (aimTip()) < 13 || e.position.getDistanceFrom (emitter()) < 13;
    setMouseCursor (hoverWall >= 0 ? MouseCursor::PointingHandCursor : grab ? MouseCursor::DraggingHandCursor : MouseCursor::CrosshairCursor);
}

void Chamber::mouseDown (const MouseEvent& e)
{
    if (const int w = wallAt (e.getPosition()); w >= 0)
    {
        showMaterialMenu (*state.getParameter (wallIds[w]), *this, chips[(size_t) w]);
        return;
    }
    drag = e.position.getDistanceFrom (aimTip()) < 13 ? Drag::aim : Drag::emitter;
    if (drag == Drag::aim) state.getParameter (pid::angle)->beginChangeGesture();
    else
    {
        state.getParameter (pid::emitX)->beginChangeGesture();
        state.getParameter (pid::emitY)->beginChangeGesture();
        mouseDrag (e);
        sounding = true;
        audition (true);
    }
}

void Chamber::mouseDrag (const MouseEvent& e)
{
    if (drag == Drag::aim)
    {
        const auto d = e.position - emitter();
        float a = radiansToDegrees (std::atan2 (d.y, d.x));
        setParam (pid::angle, a < 0 ? a + 360.0f : a);
    }
    else if (drag == Drag::emitter)
    {
        const auto p = (e.position - centre) / (half * jmax (0.2f, shownSize));
        setParam (pid::emitX, jlimit (-0.9f, 0.9f, p.x));
        setParam (pid::emitY, jlimit (-0.9f, 0.9f, p.y));
    }
}

void Chamber::mouseUp (const MouseEvent&)
{
    if (drag == Drag::aim) state.getParameter (pid::angle)->endChangeGesture();
    if (drag == Drag::emitter)
    {
        state.getParameter (pid::emitX)->endChangeGesture();
        state.getParameter (pid::emitY)->endChangeGesture();
    }
    if (sounding) audition (false);
    sounding = false;
    drag = Drag::none;
}

void Chamber::tick (const Frame& f)
{
    t += f.dt;
    const float size = value (pid::size), drawn = std::sqrt (size);
    shownSize += (drawn - shownSize) * jmin (1.0f, f.dt * 14.0f);
    gx = f.data->gx.load();
    gy = f.data->gy.load();

    for (auto& r : ripples) r.age += f.dt;
    for (auto& w : walls) { w.age += f.dt; w.amp *= std::exp (-f.dt * 4.5f); }

    for (auto& h : f.hits)
    {
        ripples[nextRipple++ % ripples.size()] = { toScreen (h.x * shownSize, h.y * shownSize), 0, h.force, h.material };
        if (h.surface < 4)
        {
            auto& w = walls[(size_t) h.surface];
            w = { jmin (1.4f, w.amp + h.force), h.along, 0 };
        }
    }

    for (size_t i = 0; i < trails.size(); ++i)
    {
        auto& d = f.data->dots[i];
        auto& tr = trails[i];
        const auto id = d.id.load();
        if (id == 0)
        {
            if (tr.count > 0) { --tr.count; tr.fade *= 0.85f; }      // the tail drains after death
            tr.id = 0;
            continue;
        }
        if (id != tr.id) { tr.id = id; tr.count = 0; }
        tr.head = (tr.head + 1) % trailLength;
        tr.points[(size_t) tr.head] = toScreen (d.x.load() * drawn / size, d.y.load() * drawn / size);
        tr.count = jmin (trailLength, tr.count + 1);
        tr.radius = d.radius.load() * half * drawn / size;
        tr.fade = d.fade.load();
        tr.material = d.material.load();
    }
    repaint();
}

const Image& Chamber::glow (int m)
{
    auto& im = glows[(size_t) m];
    if (im.isNull())
    {
        im = Image (Image::ARGB, 96, 96, true);
        Graphics g (im);
        const auto c = theme::material (m);
        ColourGradient grad (c.withAlpha (0.75f), 48, 48, c.withAlpha (0.0f), 96, 48, true);
        grad.addColour (0.25, c.withAlpha (0.32f));
        grad.addColour (0.55, c.withAlpha (0.08f));
        g.setGradientFill (grad);
        g.fillAll();
    }
    return im;
}

void Chamber::drawField (Graphics& g)
{
    constexpr int n = 19;
    const int mode = roundToInt (value (pid::fieldMode));
    const float strength = value (pid::fieldStrength);
    const float cell = 2.0f * half / (float) n;
    for (int iy = 0; iy < n; ++iy)
        for (int ix = 0; ix < n; ++ix)
        {
            Point p (centre.x - half + ((float) ix + 0.5f) * cell, centre.y - half + ((float) iy + 0.5f) * cell);
            const auto rel = (p - centre) / half;
            const float d = rel.getDistanceFromOrigin() + 0.08f;
            const auto u = rel / d;
            Point v (gx, gy);
            if (mode == collider::Attract) v += u * (-strength * 1.2f);
            if (mode == collider::Repel)   v += u * (strength * 1.2f);
            if (mode == collider::Orbit)   v += Point (-u.y, u.x) * (strength * 1.2f) - u * (strength * 0.3f);

            // A slow breath keeps the filings alive even in silence
            const float breathe = 0.12f * std::sin (t * 0.9f + rel.x * 3.1f + rel.y * 2.3f);
            v += Point (breathe, 0.12f * std::cos (t * 0.7f + rel.y * 2.9f - rel.x * 1.7f));

            float heat = 0;
            auto tint = theme::dim;
            for (auto& r : ripples)
            {
                if (r.age > 0.9f) continue;
                const auto away = p - r.at;
                const float dist = away.getDistanceFromOrigin() + 0.1f;
                const float front = dist - r.age * 420.0f;
                const float w = r.force * std::exp (-front * front / 900.0f) * (1.0f - r.age / 0.9f);
                if (w < 0.01f) continue;
                v += away / dist * (w * 1.6f);
                if (w > heat) { heat = w; tint = theme::material (r.material); }
            }
            const float len = v.getDistanceFromOrigin();
            if (len > 1.3f) v *= 1.3f / len;
            const bool inside = std::abs (rel.x) < shownSize && std::abs (rel.y) < shownSize;
            g.setColour (tint.withAlpha (jmin (0.95f, (inside ? 0.26f : 0.10f) + heat * 0.8f)));
            const auto offset = v * (cell * 0.42f);
            g.drawLine ({ p - offset, p + offset }, 1.2f + jmin (1.6f, heat * 2.0f));
        }
}

void Chamber::drawWalls (Graphics& g)
{
    const float h = half * shownSize;
    for (int i = 0; i < 4; ++i)
    {
        const auto& w = walls[(size_t) i];
        const auto c = theme::material (roundToInt (value (wallIds[i])));
        const bool horizontal = i < 2;
        const float side = (i & 1) ? 1.0f : -1.0f;
        const float wave = w.amp * 9.0f * shownSize * std::cos (w.age * 70.0f);
        const float spread = 0.004f + w.age * 0.25f;       // the dent starts sharp and spreads along the wall
        Path path;
        constexpr int steps = 48;
        for (int k = 0; k <= steps; ++k)
        {
            const float s = (float) k / steps, d = s - w.where;
            const float pinned = jmin (1.0f, 8.0f * s * (1.0f - s));
            const float bend = wave * pinned * std::exp (-d * d / spread) * std::cos (d * 14.0f);
            const float along = (s * 2 - 1) * h, across = side * (h + bend);
            const auto p = centre + (horizontal ? Point (along, across) : Point (across, along));
            k == 0 ? path.startNewSubPath (p) : path.lineTo (p);
        }
        const float hot = jmin (1.0f, w.amp);
        if (hot > 0.02f)
        {
            g.setColour (c.withAlpha (0.30f * hot));
            g.strokePath (path, PathStrokeType (6.0f + 12.0f * hot));
        }
        g.setColour (c.interpolatedWith (Colours::white, hot * 0.6f));
        g.strokePath (path, PathStrokeType (3.0f + 1.5f * hot));

        // Material name on the outside of each wall
        const auto chip = chips[(size_t) i].toFloat();
        Graphics::ScopedSaveState save (g);
        auto box = chip;
        if (! horizontal)
        {
            g.addTransform (AffineTransform::rotation (side * MathConstants<float>::halfPi, chip.getCentreX(), chip.getCentreY()));
            box = Rectangle<float> (chip.getHeight(), chip.getWidth()).withCentre (chip.getCentre());
        }
        if (hoverWall == i) { g.setColour (c.withAlpha (0.2f)); g.fillRoundedRectangle (box, 4); }
        g.setColour (c.interpolatedWith (Colours::white, hot * 0.7f));
        g.setFont (theme::font (16.0f, theme::semibold));
        g.drawText (state.getParameter (wallIds[i])->getCurrentValueAsText(), box, Justification::centred, false);
    }
}

void Chamber::drawParticles (Graphics& g)
{
    for (auto& r : ripples)
    {
        if (r.age > 0.45f) continue;
        const float k = r.age / 0.45f, fade = (1 - k) * (1 - k);
        const auto c = theme::material (r.material);
        const float size = (14.0f + 60.0f * r.force) * shownSize * std::sqrt (k) + 3.0f;
        g.setColour (c.withAlpha (jmin (1.0f, fade * (0.4f + r.force))));
        g.drawEllipse (Rectangle<float> (size * 2, size * 2).withCentre (r.at), 1.0f + 2.5f * fade);
        for (int s = 0; s < 7; ++s)       // debris
        {
            const float a = (float) s * 0.8976f + r.at.x * 0.37f + r.at.y;
            const float reach = size * (0.9f + 0.5f * std::sin ((float) s * 2.4f + r.at.x));
            const Point dir (std::cos (a), std::sin (a));
            g.drawLine ({ r.at + dir * reach, r.at + dir * (reach + 9.0f * fade) }, 1.4f);
        }
    }

    for (auto& tr : trails)
    {
        if (tr.count < 1) continue;
        const auto c = theme::material (tr.material);
        const float r = jmax (1.6f, tr.radius);
        auto at = [&tr] (int back) { return tr.points[(size_t) ((tr.head - back + trailLength * 2) % trailLength)]; };
        for (int k = 1; k < tr.count; ++k)
        {
            const float f = 1.0f - (float) k / (float) trailLength;
            g.setColour (c.withAlpha (0.6f * f * f * tr.fade));
            g.drawLine ({ at (k - 1), at (k) }, jmax (0.8f, r * 1.3f * f));
        }
        if (tr.id == 0) continue;
        const auto p = at (0);
        const float halo = r * 3.0f + 9.0f;
        g.setOpacity (tr.fade);
        g.drawImage (glow (tr.material), Rectangle<float> (halo * 2, halo * 2).withCentre (p));
        g.setColour (c.interpolatedWith (Colours::white, 0.65f).withAlpha (tr.fade));
        g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (p));
    }
}

void Chamber::drawLauncher (Graphics& g)
{
    const auto c = theme::accent (theme::Launch);
    const auto e = emitter(), tip = aimTip();
    const float a = std::atan2 (tip.y - e.y, tip.x - e.x) + MathConstants<float>::halfPi;
    const float reach = tip.getDistanceFrom (e);
    const int mode = roundToInt (value (pid::launchMode));
    const float fan = mode == collider::Scatter ? MathConstants<float>::pi : degreesToRadians (value (pid::spread) * 0.5f);

    Path wedge;
    wedge.addPieSegment (Rectangle<float> (reach * 2, reach * 2).withCentre (e), a - fan, a + fan, 0.0f);
    g.setColour (c.withAlpha (0.07f));
    g.fillPath (wedge);

    g.setColour (c.withAlpha (0.85f));
    const float dashes[] = { 4.0f, 4.0f };
    g.drawDashedLine ({ e, tip }, dashes, 2, 1.4f);
    Path head;
    head.addTriangle (0, -8, -5, 4, 5, 4);
    g.fillPath (head, AffineTransform::rotation (a).translated (tip));

    const float pulse = 8.0f + 1.5f * std::sin (t * 3.0f);
    g.drawEllipse (Rectangle<float> (pulse * 2, pulse * 2).withCentre (e), 1.6f);
    g.fillEllipse (Rectangle<float> (5, 5).withCentre (e));
}

void Chamber::paint (Graphics& g)
{
    g.fillAll (theme::ink);
    const auto box = Rectangle<float> (half * 2, half * 2).withCentre (centre);
    g.setColour (theme::well);
    g.fillRect (box);
    g.setColour (Colour (0xff111316));
    g.fillRect (box.withSizeKeepingCentre (half * 2 * shownSize, half * 2 * shownSize));
    drawField (g);
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (box.expanded (8).toNearestInt());
        drawParticles (g);
        drawLauncher (g);
    }
    drawWalls (g);
}

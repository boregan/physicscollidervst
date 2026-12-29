#include "Displays.h"
#include "../engine/ModalBank.h"

using namespace juce;
using theme::accent;

static float raw (State& s, const char* id) { return s.getRawParameterValue (id)->load(); }

static void drawWell (Graphics& g, Component& c)
{
    g.fillAll (theme::panel);
    g.setColour (theme::well);
    g.fillRoundedRectangle (c.getLocalBounds().toFloat(), 4);
}

void ModeDisplay::tick (const Frame& f)
{
    t += f.dt;
    for (size_t i = 0; i < levels.size(); ++i)
        levels[i] = jmax (f.data->modes[i].load(), levels[i] * std::exp (-f.dt * 7.0f));
    repaint();
}

void ModeDisplay::paint (Graphics& g)
{
    drawWell (g, *this);
    const auto area = getLocalBounds().toFloat().reduced (10, 8);
    const int modes = roundToInt (raw (state, pid::modeCount)), mat = roundToInt (raw (state, pid::wallBottom));
    const float warp = raw (state, pid::warp), pos = jlimit (0.04f, 0.96f, raw (state, pid::strikePos)), bright = raw (state, pid::brightness);
    const float tilt = collider::materialTone (mat).tilt;
    for (int i = 0; i < modes; ++i)
    {
        const float ratio = std::pow (collider::modeRatio (mat, i), 1.0f + warp * 0.6f);
        const float x = area.getX() + area.getWidth() * std::log2 (jmax (0.5f, ratio * 1.05f)) / 9.0f;
        if (x > area.getRight()) break;
        // Ghost bar: how strongly a strike would excite this mode. Solid bar: how it is ringing now.
        const float shape = std::abs (std::sin (MathConstants<float>::pi * (float) (i + 1) * pos)) * std::pow (ratio, -tilt)
                            * std::exp (-260.0f * ratio / (350.0f * std::pow (2.0f, 5.5f * bright * 0.8f) + 260.0f));
        const float ghost = area.getHeight() * std::sqrt (shape) * (0.9f + 0.04f * std::sin (t * 2.0f + (float) i));
        const float live = area.getHeight() * jmin (1.0f, std::pow (levels[(size_t) i] * 2.2f, 0.45f));
        g.setColour (accent (theme::Body).withAlpha (0.22f));
        g.fillRect (Rectangle<float> (x - 1.0f, area.getBottom() - ghost, 2.0f, ghost));
        if (live > 1.0f)
        {
            g.setColour (accent (theme::Body).interpolatedWith (Colours::white, live / area.getHeight() * 0.4f));
            g.fillRect (Rectangle<float> (x - 1.75f, area.getBottom() - live, 3.5f, live));
        }
    }
}

void ZapDisplay::tick (const Frame& f)
{
    t += f.dt;
    level = jmax (f.data->zapLevel.load(), level * std::exp (-f.dt * 9.0f));
    octave = f.data->zapOctave.load();
    repaint();
}

void ZapDisplay::paint (Graphics& g)
{
    drawWell (g, *this);
    const auto area = getLocalBounds().toFloat().reduced (10, 10);
    const float drop = raw (state, pid::zapDrop), depth = raw (state, pid::fmDepth), ratio = raw (state, pid::fmRatio);
    const float width = jmap (std::log (raw (state, pid::zapTime) / 5.0f) / std::log (200.0f), 0.25f, 1.0f);
    const auto c = accent (theme::Zap);
    auto yFor = [&] (float oct) { return area.getBottom() - 2 - (area.getHeight() - 4) * jlimit (0.0f, 1.0f, oct / 6.0f); };

    Path p;
    for (int i = 0; i <= 150; ++i)
    {
        const float s = (float) i / 150.0f, x = s / width;
        const float wobble = depth * 9.0f * std::exp (-5.0f * x) * std::sin (s * 60.0f * std::sqrt (ratio) - t * 5.0f);
        const Point<float> q (area.getX() + area.getWidth() * s, jlimit (area.getY(), area.getBottom(), yFor (drop * std::exp (-4.0f * x)) + wobble));
        i == 0 ? p.startNewSubPath (q) : p.lineTo (q);
    }
    if (level > 0.02f) { g.setColour (c.withAlpha (0.25f * level)); g.strokePath (p, PathStrokeType (3.0f + 9.0f * level)); }
    g.setColour (c.withAlpha (0.65f + 0.35f * jmin (1.0f, level)));
    g.strokePath (p, PathStrokeType (1.8f));

    if (level > 0.03f && drop > 0.01f)
    {
        const float x = -std::log (jlimit (0.0001f, 1.0f, octave / drop)) / 4.0f * width;
        if (x < 1)
        {
            g.setColour (theme::text.withAlpha (jmin (1.0f, level * 3)));
            g.fillEllipse (Rectangle<float> (8, 8).withCentre ({ area.getX() + area.getWidth() * x, yFor (octave) }));
        }
    }
}

void AttractorDisplay::tick (const Frame& f)
{
    t += f.dt;
    energy = f.energy[theme::Smear];
    path.push_front ({ f.data->chaos[0].load(), f.data->chaos[1].load(), f.data->chaos[2].load() });
    if (path.size() > 420) path.pop_back();
    repaint();
}

void AttractorDisplay::paint (Graphics& g)
{
    drawWell (g, *this);
    const auto c = getLocalBounds().toFloat().getCentre();
    const float s = (float) jmin (getWidth(), getHeight()) * 0.42f, ca = std::cos (t * 0.25f), sa = std::sin (t * 0.25f);
    auto project = [&] (const std::array<float, 3>& p) { return c + Point<float> ((p[0] * ca + p[1] * sa) * s * 1.35f, -p[2] * s); };
    const auto col = accent (theme::Smear);
    for (size_t i = 1; i < path.size(); ++i)
    {
        const float k = 1.0f - (float) i / 420.0f;
        g.setColour (col.withAlpha (k * k * (0.45f + 0.5f * energy)));
        g.drawLine ({ project (path[i - 1]), project (path[i]) }, 1.0f + 1.5f * k);
    }
    if (! path.empty())
    {
        g.setColour (theme::text);
        g.fillEllipse (Rectangle<float> (6, 6).withCentre (project (path.front())));
    }
}

void Scope::tick (const Frame& f)
{
    using T = collider::Telemetry;
    const auto w = f.data->scopeWrite.load (std::memory_order_acquire);
    auto sample = [&] (uint32_t back) { return f.data->scope[(w - back) % T::scopeSize].load (std::memory_order_relaxed); };
    // Start on a rising zero crossing so pitched sounds stand still
    uint32_t start = 1024;
    for (uint32_t k = 1024; k < 1900; ++k)
        if (sample (k + 1) <= 0 && sample (k) > 0) { start = k; break; }
    for (uint32_t i = 0; i < wave.size(); ++i) wave[i] = sample (start - i * 2 + (start < i * 2 ? start : 0));
    peakL = f.data->peakL.load();
    peakR = f.data->peakR.load();
    repaint();
}

void Scope::paint (Graphics& g)
{
    drawWell (g, *this);
    auto area = getLocalBounds().toFloat().reduced (8);
    auto meters = area.removeFromRight (16);
    area.removeFromRight (8);
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto m = meters.withWidth (6).translated ((float) ch * 9.0f, 0);
        const float db = Decibels::gainToDecibels (ch == 0 ? peakL : peakR, -60.0f);
        g.setColour (theme::track);
        g.fillRect (m);
        g.setColour (db > -1.0f ? accent (theme::Forces) : accent (theme::Launch));
        g.fillRect (m.withTop (m.getBottom() - m.getHeight() * jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f)));
    }
    Path p;
    for (size_t i = 0; i < wave.size(); ++i)
    {
        const Point<float> q (area.getX() + area.getWidth() * (float) i / (float) (wave.size() - 1),
                              area.getCentreY() - area.getHeight() * 0.48f * std::tanh (wave[i] * 2.2f));
        i == 0 ? p.startNewSubPath (q) : p.lineTo (q);
    }
    g.setColour (theme::text);
    g.strokePath (p, PathStrokeType (1.6f));
}

GravityPad::GravityPad (State& s) : px (*s.getParameter (pid::gravityX)), py (*s.getParameter (pid::gravityY))
{
    setOpaque (true);
    setTitle ("Gravity");
    setTooltip ("Gravity: drag to tilt, double-click for weightless");
    setMouseCursor (MouseCursor::CrosshairCursor);
}

void GravityPad::set (float x, float y)
{
    px.setValueNotifyingHost (px.convertTo0to1 (jlimit (-1.0f, 1.0f, x)));
    py.setValueNotifyingHost (py.convertTo0to1 (jlimit (-1.0f, 1.0f, y)));
}

void GravityPad::mouseDown (const MouseEvent& e) { px.beginChangeGesture(); py.beginChangeGesture(); mouseDrag (e); }
void GravityPad::mouseUp (const MouseEvent&) { px.endChangeGesture(); py.endChangeGesture(); }
void GravityPad::mouseDoubleClick (const MouseEvent&) { set (0, 0); }
void GravityPad::mouseDrag (const MouseEvent& e)
{
    auto p = (e.position - getLocalBounds().toFloat().getCentre()) / ((float) getWidth() * 0.5f - 12.0f);
    if (std::abs (p.x) < 0.06f) p.x = 0;       // snap to straight down or sideways
    if (std::abs (p.y) < 0.06f) p.y = 0;
    set (p.x, p.y);
}

void GravityPad::tick (const Frame& f)
{
    // The marker is a ball on a spring, so it swings to where gravity points (including chaos tilt)
    const auto target = f.data->particles.load() > 0 || f.energy[theme::Out] > 0.01f
                      ? Point<float> (f.data->gx.load(), f.data->gy.load())
                      : Point<float> (px.convertFrom0to1 (px.getValue()), py.convertFrom0to1 (py.getValue()));
    tilt = { px.convertFrom0to1 (px.getValue()), py.convertFrom0to1 (py.getValue()) };
    const float dt = jmin (f.dt, 0.03f);
    velocity += (target - ball) * (180.0f * dt);
    velocity *= std::exp (-9.0f * dt);
    ball += velocity * dt;
    repaint();
}

void GravityPad::paint (Graphics& g)
{
    drawWell (g, *this);
    const auto c = getLocalBounds().toFloat().getCentre();
    const float r = (float) getWidth() * 0.5f - 12.0f;
    const auto col = accent (theme::Forces);
    g.setColour (theme::line);
    for (int i = 1; i <= 3; ++i)      // rings sink towards the ball like a weight on a sheet
        g.drawEllipse (Rectangle<float> (r * 2, r * 2).withSizeKeepingCentre (r * 0.66f * (float) i, r * 0.66f * (float) i)
                           .withCentre (c + ball * (r * 0.22f * (float) (4 - i) / 3.0f)), 1.2f);
    const auto p = c + ball * r;
    g.setColour (col.withAlpha (0.5f));
    g.drawLine ({ c, p }, 2.0f);
    g.drawEllipse (Rectangle<float> (13, 13).withCentre (c + tilt * r), 1.2f);
    g.setColour (col);
    g.fillEllipse (Rectangle<float> (11, 11).withCentre (p));
}

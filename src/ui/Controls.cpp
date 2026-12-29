#include "Controls.h"
#include <BinaryData.h>

using namespace juce;

juce::Font theme::font (float size, Weight w, float tracking)
{
    static const Typeface::Ptr faces[] = {
        Typeface::createSystemTypefaceFor (Assets::BarlowCondensedMedium_ttf, Assets::BarlowCondensedMedium_ttfSize),
        Typeface::createSystemTypefaceFor (Assets::BarlowCondensedSemiBold_ttf, Assets::BarlowCondensedSemiBold_ttfSize),
        Typeface::createSystemTypefaceFor (Assets::BarlowCondensedBold_ttf, Assets::BarlowCondensedBold_ttfSize) };
    return juce::Font (FontOptions (faces[w]).withHeight (size)).withExtraKerningFactor (tracking);
}

theme::LookAndFeel::LookAndFeel()
{
    setColour (PopupMenu::backgroundColourId, panel);
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::headerTextColourId, dim);
    setColour (PopupMenu::highlightedBackgroundColourId, accent (Launch));
    setColour (PopupMenu::highlightedTextColourId, ink);
    setColour (TooltipWindow::backgroundColourId, panel);
    setColour (TooltipWindow::textColourId, text);
    setColour (TooltipWindow::outlineColourId, line);
}

static RangedAudioParameter& find (State& s, const char* id)
{
    auto* p = s.getParameter (id);
    jassert (p != nullptr);
    return *p;
}

//==============================================================================
Knob::Knob (State& s, const char* id, const String& l, int sec)
    : Slider (RotaryHorizontalVerticalDrag, NoTextBox), param (find (s, id)), label (l), section (sec),
      bipolar (param.getNormalisableRange().start < 0 && param.getNormalisableRange().end == -param.getNormalisableRange().start),
      attachment (param, *this)
{
    setTitle (param.getName (64));
    setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
    setMouseDragSensitivity (180);
    phase = Random::getSystemRandom().nextFloat();
}

void Knob::tick (const Frame& f)
{
    const float e = f.energy[(size_t) section];
    const bool lively = e > 0.01f || energy > 0.01f;
    energy = e;
    if (! lively) return;           // idle knobs cost nothing
    phase += f.dt * (0.3f + e * 1.4f);
    phase -= std::floor (phase);
    repaint();
}

void Knob::paint (Graphics& g)
{
    const auto colour = theme::accent (section);
    auto area = getLocalBounds().toFloat();
    const auto caption = area.removeFromBottom (17);
    const auto c = area.getCentre();
    const float r = jmin (area.getWidth(), area.getHeight()) * 0.5f - 4.0f;
    const auto rp = getRotaryParameters();
    const float pos = (float) valueToProportionOfLength (getValue());
    const float a = rp.startAngleRadians + pos * (rp.endAngleRadians - rp.startAngleRadians);
    const float from = bipolar ? 0.5f * (rp.startAngleRadians + rp.endAngleRadians) : rp.startAngleRadians;
    const bool active = isMouseOverOrDragging();

    Path track, arc;
    track.addCentredArc (c.x, c.y, r, r, 0, rp.startAngleRadians, rp.endAngleRadians, true);
    arc.addCentredArc (c.x, c.y, r, r, 0, from, a, true);
    g.setColour (theme::track);
    g.strokePath (track, PathStrokeType (2.5f));
    if (energy > 0.02f)
    {
        g.setColour (colour.withAlpha (0.28f * energy));
        g.strokePath (arc, PathStrokeType (3.0f + 6.0f * energy, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour (colour);
    g.strokePath (arc, PathStrokeType (3.0f));

    // A spark runs along the lit arc while this part of the sound is alive
    if (energy > 0.02f)
    {
        const auto spark = c.getPointOnCircumference (r, from + (a - from) * phase);
        const float s = 2.0f + 2.5f * energy;
        g.setColour (theme::text.withAlpha (jmin (1.0f, energy * 2.0f)));
        g.fillEllipse (Rectangle<float> (s * 2, s * 2).withCentre (spark));
    }

    const float ir = r - 6.0f;
    g.setColour (Colour (0xff24272b).interpolatedWith (colour, 0.04f + 0.13f * energy).brighter (active ? 0.15f : 0.0f));
    g.fillEllipse (Rectangle<float> (ir * 2, ir * 2).withCentre (c));
    g.setColour (theme::text);
    g.drawLine (Line<float> (c.getPointOnCircumference (ir * 0.35f, a), c.getPointOnCircumference (ir - 2.0f, a)), 2.2f);

    g.setFont (theme::font (15.0f, active ? theme::semibold : theme::medium));
    g.setColour (active ? colour : theme::dim);
    g.drawText (active ? param.getCurrentValueAsText() : label, caption, Justification::centred, false);
}

//==============================================================================
Segments::Segments (State& s, const char* id, int sec)
    : param (dynamic_cast<AudioParameterChoice&> (find (s, id))), section (sec),
      attachment (param, [this] (float v) { index = roundToInt (v); repaint(); })
{
    setTitle (param.getName (64));
    setTooltip (param.getName (64));
    setWantsKeyboardFocus (true);
    attachment.sendInitialUpdate();
    shown = (float) index;
}

void Segments::tick (const Frame& f)
{
    if (std::abs (shown - (float) index) < 0.005f) return;
    shown += ((float) index - shown) * jmin (1.0f, f.dt * 16.0f);
    repaint();
}

void Segments::mouseDown (const MouseEvent& e)
{
    const int n = param.choices.size();
    attachment.setValueAsCompleteGesture ((float) jlimit (0, n - 1, e.x * n / jmax (1, getWidth())));
}

bool Segments::keyPressed (const KeyPress& k)
{
    const int step = k == KeyPress::rightKey ? 1 : k == KeyPress::leftKey ? -1 : 0;
    if (step == 0) return false;
    attachment.setValueAsCompleteGesture ((float) jlimit (0, param.choices.size() - 1, index + step));
    return true;
}

void Segments::paint (Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (theme::well);
    g.fillRoundedRectangle (area, 4);
    const int n = param.choices.size();
    const float w = area.getWidth() / (float) n;
    g.setColour (theme::accent (section));
    g.fillRoundedRectangle (Rectangle<float> (shown * w, 0, w, area.getHeight()).reduced (2), 3);
    g.setFont (theme::font (15.0f, theme::semibold));
    for (int i = 0; i < n; ++i)
    {
        const float on = jlimit (0.0f, 1.0f, 1.0f - std::abs (shown - (float) i));
        g.setColour (theme::dim.interpolatedWith (theme::ink, on));
        g.drawText (param.choices[i], Rectangle<float> ((float) i * w, 0, w, area.getHeight()), Justification::centred, false);
    }
    if (hasKeyboardFocus (false)) { g.setColour (theme::text.withAlpha (0.6f)); g.drawRoundedRectangle (area.reduced (0.5f), 4, 1); }
}

//==============================================================================
Switch::Switch (State& s, const char* id, const String& l, int sec)
    : label (l), section (sec), attachment (find (s, id), [this] (float v) { on = v > 0.5f; repaint(); })
{
    setTitle (l);
    setWantsKeyboardFocus (true);
    attachment.sendInitialUpdate();
    shown = on ? 1.0f : 0.0f;
}

bool Switch::keyPressed (const KeyPress& k)
{
    if (k != KeyPress::spaceKey && k != KeyPress::returnKey) return false;
    attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
    return true;
}

void Switch::tick (const Frame& f)
{
    const float target = on ? 1.0f : 0.0f;
    if (std::abs (shown - target) < 0.01f) return;
    shown += (target - shown) * jmin (1.0f, f.dt * 18.0f);
    repaint();
}

void Switch::paint (Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    auto pill = area.removeFromLeft (30).withSizeKeepingCentre (28, 14);
    g.setColour (theme::track.interpolatedWith (theme::accent (section), shown));
    g.fillRoundedRectangle (pill, 7);
    g.setColour (theme::text.interpolatedWith (theme::ink, shown));
    g.fillEllipse (Rectangle<float> (10, 10).withCentre ({ pill.getX() + 7 + shown * 14, pill.getCentreY() }));
    if (hasKeyboardFocus (false)) { g.setColour (theme::text); g.drawRoundedRectangle (pill.expanded (1.5f), 8, 1); }
    g.setColour (on ? theme::text : theme::dim);
    g.setFont (theme::font (15.0f));
    g.drawText (label, area.withTrimmedLeft (7), Justification::centredLeft, false);
}

//==============================================================================
void showMaterialMenu (RangedAudioParameter& p, Component& parent, Rectangle<int> area)
{
    auto& choice = dynamic_cast<AudioParameterChoice&> (p);
    PopupMenu menu;
    menu.setLookAndFeel (&parent.getLookAndFeel());
    menu.addSectionHeader (p.getName (64));
    for (int i = 0; i < choice.choices.size(); ++i)
    {
        auto dot = std::make_unique<DrawablePath>();
        Path path; path.addEllipse (0, 0, 10, 10);
        dot->setPath (path);
        dot->setFill (theme::material (i));
        menu.addItem (i + 1, choice.choices[i], true, i == choice.getIndex(), std::move (dot));
    }
    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (parent.localAreaToGlobal (area)),
        [&p, safe = Component::SafePointer<Component> (&parent)] (int r)
        {
            if (r == 0 || safe == nullptr) return;
            p.beginChangeGesture();
            p.setValueNotifyingHost (p.convertTo0to1 ((float) (r - 1)));
            p.endChangeGesture();
        });
}

MaterialChip::MaterialChip (State& s, const char* id, const String& pre)
    : param (find (s, id)), prefix (pre), attachment (param, [this] (float v) { value = roundToInt (v); repaint(); })
{
    setTitle (param.getName (64));
    setTooltip ("What particles ring like when they hit each other");
    setMouseCursor (MouseCursor::PointingHandCursor);
    attachment.sendInitialUpdate();
}

void MaterialChip::paint (Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setFont (theme::font (15.0f));
    g.setColour (theme::dim);
    g.drawText (prefix, area.removeFromTop (18), Justification::centred, false);
    area = area.withSizeKeepingCentre (area.getWidth(), 24);
    g.setColour (theme::well);
    g.fillRoundedRectangle (area, 4);
    const auto c = theme::material (value);
    g.setColour (c);
    g.fillEllipse (area.removeFromLeft (20).withSizeKeepingCentre (8, 8));
    g.setFont (theme::font (15.0f, theme::semibold));
    g.drawText (param.getCurrentValueAsText(), area, Justification::centredLeft, false);
}

void FlatButton::paintButton (Graphics& g, bool over, bool down)
{
    auto area = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? theme::accent (theme::Launch) : over ? theme::track : theme::panel);
    g.fillRoundedRectangle (area, 4);
    g.setColour (hasKeyboardFocus (false) ? theme::text : theme::line);
    g.drawRoundedRectangle (area, 4, 1);
    g.setColour (down ? theme::ink : theme::text);
    if (getName() == "<" || getName() == ">")
    {
        Path p;
        const float d = getName() == "<" ? -1.0f : 1.0f;
        const auto c = area.getCentre();
        p.addTriangle (c.x + 4 * d, c.y, c.x - 3 * d, c.y - 5, c.x - 3 * d, c.y + 5);
        g.fillPath (p);
        return;
    }
    g.setFont (theme::font (16.0f, theme::semibold));
    g.drawText (getName(), area, Justification::centred, false);
}

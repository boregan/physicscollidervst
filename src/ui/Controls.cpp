#include "Controls.h"
#include <BinaryData.h>

using namespace juce;

juce::Font theme::font (float size, Weight w)
{
    static const Typeface::Ptr faces[] = {
        Typeface::createSystemTypefaceFor (Assets::BarlowCondensedMedium_ttf, Assets::BarlowCondensedMedium_ttfSize),
        Typeface::createSystemTypefaceFor (Assets::BarlowCondensedSemiBold_ttf, Assets::BarlowCondensedSemiBold_ttfSize),
        Typeface::createSystemTypefaceFor (Assets::BarlowCondensedBold_ttf, Assets::BarlowCondensedBold_ttfSize) };
    return juce::Font (FontOptions (faces[w]).withHeight (size));
}

theme::LookAndFeel::LookAndFeel()
{
    setColour (PopupMenu::backgroundColourId, panel);
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::headerTextColourId, dim);
    setColour (PopupMenu::highlightedBackgroundColourId, volt);
    setColour (PopupMenu::highlightedTextColourId, ink);
    setColour (TooltipWindow::backgroundColourId, panel);
    setColour (TooltipWindow::textColourId, text);
    setColour (TooltipWindow::outlineColourId, line);
}

Dial::Dial (const String& l, Colour c, bool big) : Slider (RotaryHorizontalVerticalDrag, NoTextBox), label (l), colour (c), large (big)
{
    setTitle (l);
    setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    setMouseDragSensitivity (160);
}

void Dial::paint (Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    const auto caption = area.removeFromBottom (large ? 20.0f : 16.0f);
    const auto c = area.getCentre();
    const float r = jmin (area.getWidth(), area.getHeight()) * 0.5f - (large ? 5.0f : 3.0f), w = large ? 6.0f : 3.0f;
    const auto rp = getRotaryParameters();
    const float a = rp.startAngleRadians + (float) valueToProportionOfLength (getValue()) * (rp.endAngleRadians - rp.startAngleRadians);
    const float from = getMinimum() < 0 && getMaximum() > 0 ? rp.startAngleRadians + (float) valueToProportionOfLength (0) * (rp.endAngleRadians - rp.startAngleRadians)
                                                            : rp.startAngleRadians;
    const bool active = isMouseOverOrDragging();
    Path track, arc;
    track.addCentredArc (c.x, c.y, r, r, 0, rp.startAngleRadians, rp.endAngleRadians, true);
    g.setColour (theme::track);
    g.strokePath (track, PathStrokeType (w * 0.5f));

    // With heat the lit arc turns electric: it jitters like a live discharge
    const int steps = jmax (2, (int) (std::abs (a - from) * r / 4.0f));
    Random jitter ((int64) (time * 40.0f) + (int64) (pointer_sized_int) this);
    for (int i = 0; i <= steps; ++i)
    {
        const float q = heat * (large ? 4.0f : 2.0f) * (jitter.nextFloat() - 0.5f);
        const auto p = c.getPointOnCircumference (r + q, from + (a - from) * (float) i / (float) steps);
        i == 0 ? arc.startNewSubPath (p) : arc.lineTo (p);
    }
    if (heat > 0.03f) { g.setColour (colour.withAlpha (0.3f * jmin (1.0f, heat))); g.strokePath (arc, PathStrokeType (w * 2.6f)); }
    g.setColour (colour);
    g.strokePath (arc, PathStrokeType (w));

    const float ir = r - w - 2.0f;
    g.setColour (Colour (0xff22252b).brighter (active ? 0.12f : 0.0f));
    g.fillEllipse (Rectangle<float> (ir * 2, ir * 2).withCentre (c));
    g.setColour (theme::text);
    g.drawLine (Line<float> (c.getPointOnCircumference (ir * 0.4f, a), c.getPointOnCircumference (ir - 2, a)), large ? 3.0f : 2.0f);

    g.setFont (theme::font (large ? 18.0f : 14.5f, large || active ? theme::semibold : theme::medium));
    g.setColour (active ? colour : large ? theme::text : theme::dim);
    g.drawText (active ? (format ? format (getValue()) : getTextFromValue (getValue())) : label, caption, Justification::centred, false);
}

ParamDial::ParamDial (AudioProcessorValueTreeState& s, const char* id, const String& l, Colour c, bool big)
    : Dial (l, c, big), attachment (*s.getParameter (id), *this)
{
    auto* p = s.getParameter (id);
    setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    format = [p] (double) { return p->getCurrentValueAsText(); };
}

NumberBox::NumberBox (AudioProcessorValueTreeState& s, const char* id, const String& l)
    : Slider (LinearBarVertical, NoTextBox), label (l), param (*s.getParameter (id)), attachment (param, *this)
{
    setTitle (l);
    setSliderSnapsToMousePosition (false);
    setMouseDragSensitivity (240);
    setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
    setMouseCursor (MouseCursor::UpDownResizeCursor);
}

void NumberBox::paint (Graphics& g)
{
    auto a = getLocalBounds().toFloat();
    g.setColour (theme::panel); g.fillRoundedRectangle (a, 4);
    a.reduce (9, 0);
    g.setFont (theme::font (15)); g.setColour (theme::dim);
    g.drawText (label, a, Justification::centredLeft, false);
    g.setFont (theme::font (15, theme::semibold)); g.setColour (theme::text);
    g.drawText (overrideText.isNotEmpty() ? overrideText : param.getCurrentValueAsText(), a, Justification::centredRight, false);
}

void FlatButton::paintButton (Graphics& g, bool over, bool down)
{
    auto a = getLocalBounds().toFloat().reduced (0.5f);
    const bool lit = down || getToggleState();
    g.setColour (lit ? highlight : over ? theme::track : Colour (0xff20232a));
    g.fillRoundedRectangle (a, 4);
    if (hasKeyboardFocus (false)) { g.setColour (theme::text); g.drawRoundedRectangle (a, 4, 1); }
    g.setColour ((lit ? theme::ink : theme::text).withAlpha (isEnabled() ? 1.0f : 0.3f));
    const auto c = a.getCentre();
    const auto n = getName();
    Path p;
    if (n == "<" || n == ">")
    {
        const float d = n == "<" ? -1.0f : 1.0f;
        p.addTriangle (c.x + 4 * d, c.y, c.x - 3 * d, c.y - 5, c.x - 3 * d, c.y + 5);
        g.fillPath (p);
    }
    else if (n == "Play")
    {
        if (getToggleState()) { p.addRectangle (c.x - 6, c.y - 6, 4.5f, 12); p.addRectangle (c.x + 1.5f, c.y - 6, 4.5f, 12); }
        else p.addTriangle (c.x - 5, c.y - 7, c.x - 5, c.y + 7, c.x + 7, c.y);
        g.fillPath (p);
    }
    else if (n == "Undo" || n == "Redo")
    {
        const float d = n == "Undo" ? 1.0f : -1.0f;
        p.startNewSubPath (c.x - 5 * d, c.y - 3); p.lineTo (c.x + 2 * d, c.y - 3);
        p.quadraticTo (c.x + 7 * d, c.y - 3, c.x + 7 * d, c.y + 1.5f); p.quadraticTo (c.x + 7 * d, c.y + 6, c.x + 2 * d, c.y + 6); p.lineTo (c.x - 2 * d, c.y + 6);
        g.strokePath (p, PathStrokeType (1.8f));
        Path head; head.addTriangle (c.x - 9 * d, c.y - 3, c.x - 3.5f * d, c.y - 7.5f, c.x - 3.5f * d, c.y + 1.5f);
        g.fillPath (head);
    }
    else
    {
        g.setFont (theme::font (16, theme::semibold));
        g.drawText (n, a, Justification::centred, false);
    }
}

void Choice::mouseDown (const MouseEvent& e)
{
    set (jlimit (0, items.size() - 1, e.x * items.size() / jmax (1, getWidth())));
    if (onPick) onPick (index);
}

void Choice::paint (Graphics& g)
{
    const auto a = getLocalBounds().toFloat();
    g.setColour (theme::well); g.fillRoundedRectangle (a, 4);
    const float w = a.getWidth() / (float) items.size();
    g.setFont (theme::font (15, theme::semibold));
    for (int i = 0; i < items.size(); ++i)
    {
        const Rectangle<float> r ((float) i * w, 0, w, a.getHeight());
        if (i == index) { g.setColour (colour); g.fillRoundedRectangle (r.reduced (2), 3); }
        g.setColour (i == index ? theme::ink : theme::dim);
        g.drawText (items[i], r, Justification::centred, false);
    }
}

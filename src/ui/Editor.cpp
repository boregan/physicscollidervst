#include "Editor.h"

using namespace juce;
using namespace theme;

static const Identifier presetProperty ("preset"), widthProperty ("editorWidth");

Console::Console (ColliderProcessor& p)
    : processor (p), state (p.state), chamber (state, [&p] (bool down) { p.auditionNote (down); }),
      launchMode (state, pid::launchMode, Launch), fieldMode (state, pid::fieldMode, Forces), chaosType (state, pid::chaosType, theme::Smear),
      gate (state, pid::gate, "Stop on release", Launch), collide (state, pid::collide, "Particles collide", Launch),
      core (state, pid::coreMaterial, "Particles"), gravity (state), modes (state), zap (state)
{
    setOpaque (true);
    frame.data = &p.telemetry();
    frame.hits.reserve (collider::Telemetry::hitSize);

    knob (pid::burstCount, "Count", Launch);    knob (pid::streamRate, "Rate", Launch);
    knob (pid::speed, "Speed", Launch);         knob (pid::angle, "Angle", Launch);
    knob (pid::spread, "Spread", Launch);       knob (pid::mass, "Mass", Launch);
    knob (pid::elasticity, "Bounce", Launch);   knob (pid::lifetime, "Life", Launch);
    knob (pid::size, "Chamber", Forces);        knob (pid::fieldStrength, "Field", Forces);
    knob (pid::charge, "Charge", Forces);       knob (pid::chaosTilt, "Chaos tilt", Forces);
    knob (pid::modeCount, "Modes", Body);       knob (pid::warp, "Warp", Body);
    knob (pid::strikePos, "Strike", Body);      knob (pid::decay, "Decay", Body);
    knob (pid::brightness, "Bright", Body);     knob (pid::bodyZap, "Body / Zap", Body);
    knob (pid::fmDepth, "FM", theme::Zap);      knob (pid::fmRatio, "Ratio", theme::Zap);
    knob (pid::zapTime, "Time", theme::Zap);    knob (pid::zapDrop, "Drop", theme::Zap);
    knob (pid::smearMix, "Mix", theme::Smear);  knob (pid::space, "Space", theme::Smear);
    knob (pid::atmosphere, "Air", theme::Smear); knob (pid::entropy, "Entropy", theme::Smear);
    knob (pid::chaosRate, "Rate", theme::Smear);
    knob (pid::drive, "Drive", Out);            knob (pid::width, "Width", Out);
    knob (pid::volume, "Volume", Out);

    for (Component* c : std::initializer_list<Component*> { &chamber, &launchMode, &fieldMode, &chaosType, &gate, &collide, &core, &gravity,
                                                            &modes, &zap, &attractor, &scope, &previous, &next, &presetName, &mutateButton })
        addAndMakeVisible (c);
    for (Animated* a : std::initializer_list<Animated*> { &chamber, &launchMode, &fieldMode, &chaosType, &gate, &collide, &gravity,
                                                          &modes, &zap, &attractor, &scope })
        animated.push_back (a);

    previous.setTitle ("Previous preset");
    next.setTitle ("Next preset");
    mutateButton.setTooltip ("Nudge the current sound somewhere new");
    const int n = (int) factoryPresets().size();
    previous.onClick = [this, n] { loadPreset ((presetIndex + n - 1) % n); };
    next.onClick = [this, n] { loadPreset ((presetIndex + 1) % n); };
    presetName.onClick = [this] { showPresetMenu(); };
    mutateButton.onClick = [this]
    {
        mutate (state, random);
        const auto name = state.state.getProperty (presetProperty, "First Contact").toString();
        setPresetName (name.endsWith (" *") ? name : name + " *");
    };
    setPresetName (state.state.getProperty (presetProperty, "First Contact").toString());
    setSize (designWidth, designHeight);
}

Knob& Console::knob (const char* id, const String& label, int section)
{
    auto* k = knobs.add (new Knob (state, id, label, section));
    animated.push_back (k);
    addAndMakeVisible (k);
    return *k;
}

void Console::setPresetName (const String& name)
{
    state.state.setProperty (presetProperty, name, nullptr);
    presetName.setName (name);
    presetName.setTitle ("Preset: " + name);
    presetName.repaint();
    const auto base = name.upToLastOccurrenceOf (" *", false, false);
    const auto& all = factoryPresets();
    for (int i = 0; i < (int) all.size(); ++i)
        if (base == all[(size_t) i].name) presetIndex = i;
}

void Console::loadPreset (int index)
{
    applyPreset (state, factoryPresets()[(size_t) index]);
    setPresetName (factoryPresets()[(size_t) index].name);
}

void Console::showPresetMenu()
{
    PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    const auto& all = factoryPresets();
    String category;
    for (int i = 0; i < (int) all.size(); ++i)
    {
        if (category != all[(size_t) i].category) menu.addSectionHeader (category = all[(size_t) i].category);
        menu.addItem (i + 1, all[(size_t) i].name, true, i == presetIndex);
    }
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (presetName),
                        [safe = SafePointer<Console> (this)] (int r) { if (r > 0 && safe != nullptr) safe->loadPreset (r - 1); });
}

Rectangle<int> Console::sectionArea (int s)
{
    switch (s)
    {
        case Launch:       return { 12, 56, 320, 296 };
        case Forces:       return { 12, 362, 320, 206 };
        case Body:         return { 848, 56, 320, 296 };
        case theme::Zap:   return { 848, 362, 320, 206 };
        case theme::Smear: return { 12, 578, 660, 162 };
        default:           return { 682, 578, 486, 162 };
    }
}

void Console::resized()
{
    auto inner = [] (int s) { return sectionArea (s).reduced (12, 0).withTrimmedTop (32).withTrimmedBottom (8); };
    int k = 0;
    auto row = [&] (Rectangle<int> r, int count)
    {
        const int w = r.getWidth() / count;
        for (int i = 0; i < count; ++i) knobs[k++]->setBounds (r.removeFromLeft (w).reduced (2, 0));
    };

    chamber.setBounds (340, 56, 500, 512);

    auto a = inner (Launch);
    launchMode.setBounds (a.removeFromTop (28));
    a.removeFromTop (10);
    row (a.removeFromTop (86), 4);
    a.removeFromTop (8);
    row (a.removeFromTop (86), 4);
    a.removeFromTop (8);
    a = a.removeFromTop (22);
    collide.setBounds (a.removeFromLeft (a.getWidth() / 2));
    gate.setBounds (a);

    a = inner (Forces);
    fieldMode.setBounds (a.removeFromTop (28));
    a.removeFromTop (8);
    gravity.setBounds (a.removeFromLeft (130).withHeight (130));
    a.removeFromLeft (10);
    row (a.removeFromTop (65), 2);
    row (a.removeFromTop (65), 2);

    a = inner (Body);
    modes.setBounds (a.removeFromTop (72));
    a.removeFromTop (10);
    row (a.removeFromTop (80), 4);
    a.removeFromTop (8);
    a = a.removeFromTop (80);
    row (a.removeFromLeft (a.getWidth() / 2), 2);
    core.setBounds (a.reduced (16, 14));

    a = inner (theme::Zap);
    zap.setBounds (a.removeFromTop (76));
    a.removeFromTop (8);
    row (a, 4);

    a = inner (theme::Smear);
    attractor.setBounds (a.removeFromLeft (170));
    a.removeFromLeft (14);
    chaosType.setBounds (a.removeFromTop (28));
    a.removeFromTop (8);
    row (a, 5);

    a = inner (Out);
    row (a.removeFromRight (234).reduced (0, 18), 3);
    a.removeFromRight (10);
    scope.setBounds (a);

    previous.setBounds (430, 13, 30, 30);
    presetName.setBounds (464, 13, 200, 30);
    next.setBounds (668, 13, 30, 30);
    mutateButton.setBounds (712, 13, 78, 30);
}

void Console::advance (float dt)
{
    frame.dt = dt;
    frame.t += dt;
    frame.hits.clear();
    collider::HitEvent h;
    float hit = 0;
    while (frame.data->pop (h)) { frame.hits.push_back (h); hit = jmax (hit, h.force); }

    const float peak = jmax (frame.data->peakL.load(), frame.data->peakR.load());
    const int particles = frame.data->particles.load(), voices = frame.data->voices.load();
    auto follow = [&] (int s, float target)
    {
        auto& e = frame.energy[(size_t) s];
        target = jlimit (0.0f, 1.0f, target);
        e = target > e ? target : e + (target - e) * jmin (1.0f, dt * 5.0f);
        if (e < 0.005f) e = 0;
    };
    follow (Launch, jmax (hit * 0.5f, particles > 0 ? 0.25f + (float) particles / 64.0f : 0.0f));
    follow (Forces, particles > 0 ? 0.2f + 0.6f * std::hypot (frame.data->gx.load(), frame.data->gy.load()) : 0.0f);
    follow (Body, hit);
    follow (theme::Zap, frame.data->zapLevel.load());
    follow (theme::Smear, frame.data->smear.load() * 3.0f);
    follow (Out, peak);

    for (auto* a : animated) a->tick (frame);
    repaint (logoArea());
    if (voices != voiceCount || particles != particleCount) { voiceCount = voices; particleCount = particles; repaint (statusArea()); }
}

void Console::paint (Graphics& g)
{
    paintStart = Time::getMillisecondCounterHiRes();
    g.fillAll (ink);

    // Mark: two particles on a collision course, quicker when the sound is
    {
        const auto c = logoArea().toFloat().getCentre();
        const float a = frame.t * 1.3f, e = frame.energy[Out];
        const float r = 13.0f * std::abs (std::cos (a)) + 1.5f;
        g.setColour (theme::track);
        g.drawEllipse (logoArea().toFloat().reduced (4), 1.5f);
        const Point<float> d (std::cos (a * 0.31f) * r, std::sin (a * 0.31f) * r);
        g.setColour (accent (Launch));
        g.fillEllipse (Rectangle<float> (9, 9).expanded (e * 2).withCentre (c + d));
        g.setColour (accent (Body));
        g.fillEllipse (Rectangle<float> (9, 9).expanded (e * 2).withCentre (c - d));
    }
    g.setColour (theme::text);
    g.setFont (font (27.0f, bold));
    g.drawText ("The Collider", 62, 8, 200, 40, Justification::centredLeft, false);

    g.setColour (theme::dim);
    g.setFont (font (16.0f));
    auto plural = [] (int n, const char* w) { return String (n) + " " + w + (n == 1 ? "" : "s"); };
    g.drawText (plural (jmax (0, particleCount), "particle") + ",  " + plural (jmax (0, voiceCount), "voice"), statusArea(), Justification::centredRight, false);

    static const char* names[] = { "Launch", "Forces", "Body", "Zap", "Smear", "Output" };
    for (int s = 0; s < kSections; ++s)
    {
        const auto r = sectionArea (s).toFloat();
        if (! g.getClipBounds().toFloat().intersects (r)) continue;
        g.setColour (panel);
        g.fillRoundedRectangle (r, 6);
        g.setColour (accent (s));
        g.setFont (font (19.0f, bold));
        g.drawText (names[s], r.reduced (12, 0).withHeight (32), Justification::centredLeft, false);
    }
}

void Console::paintOverChildren (Graphics&)
{
    averagePaint += (Time::getMillisecondCounterHiRes() - paintStart - averagePaint) * 0.1;
}

//==============================================================================
ColliderEditor::ColliderEditor (ColliderProcessor& p)
    : AudioProcessorEditor (p), owner (p), console (p),
      vblank (this, [this] (double now)
      {
          const double dt = lastTime > 0 ? now - lastTime : 0.0;
          // 60 fps is plenty, even on a 120 Hz display; on a slow machine leave the host at least half the time
          if (lastTime > 0 && dt < jlimit (0.012, 0.05, console.paintMs() * 0.002)) return;
          lastTime = now;
          console.advance ((float) jlimit (0.0, 0.05, dt));
      })
{
    setLookAndFeel (&look);
    addAndMakeVisible (console);
    setOpaque (true);
    constexpr double ratio = (double) Console::designWidth / Console::designHeight;
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (ratio);
    setResizeLimits (Console::designWidth * 6 / 10, Console::designHeight * 6 / 10, Console::designWidth * 2, Console::designHeight * 2);
    const int w = jlimit (Console::designWidth * 6 / 10, Console::designWidth * 2,
                          (int) owner.state.state.getProperty (widthProperty, Console::designWidth));
    setSize (w, roundToInt (w / ratio));
}

ColliderEditor::~ColliderEditor() { setLookAndFeel (nullptr); }

void ColliderEditor::resized()
{
    console.setTransform (AffineTransform::scale ((float) getWidth() / (float) Console::designWidth));
    owner.state.state.setProperty (widthProperty, getWidth(), nullptr);
}

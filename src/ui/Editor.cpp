#include "Editor.h"

using namespace juce;

File MidiHandle::write (const Model& m)
{
    MidiMessageSequence track;
    for (int i = 0; i < m.pattern.count; ++i)
    {
        const auto& e = m.pattern.events[(size_t) i];
        if (m.scene.objects[e.object].mute) continue;
        const double at = (double) e.at * 960.0;
        track.addEvent (MidiMessage::noteOn (1, 36 + e.object, jlimit (0.05f, 1.0f, e.velocity)), at);
        track.addEvent (MidiMessage::noteOff (1, 36 + e.object), at + 55.0);
    }
    track.updateMatchedPairs();
    MidiFile file;
    file.setTicksPerQuarterNote (960);
    file.addTrack (track);
    const auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("Collider pattern.mid");
    f.deleteFile();
    FileOutputStream out (f);
    if (out.openedOk()) file.writeTo (out);
    return f;
}

void MidiHandle::mouseDrag (const MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 5) return;
    dragging = true;
    DragAndDropContainer::performExternalDragDropOfFiles ({ write (model).getFullPathName() }, false, this, [safe = SafePointer<MidiHandle> (this)] { if (safe != nullptr) safe->dragging = false; });
}

void MidiHandle::paint (Graphics& g)
{
    const auto a = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (theme::track);
    const float dash[] = { 4, 3 };
    Path p, d; p.addRoundedRectangle (a, 4);
    PathStrokeType (1.2f).createDashedStroke (d, p, dash, 2);
    g.fillPath (d);
    g.setColour (isMouseOver() ? theme::volt : theme::text); g.setFont (theme::font (16, theme::semibold));
    g.drawText ("Drag MIDI", a, Justification::centred, false);
}

//==============================================================================
Console::Console (ColliderProcessor& p)
    : model (p), processor (p), swing (p.state, pid::swing, "Swing"), tempo (p.state, pid::tempo, "Tempo"), volume (p.state, pid::volume, "Vol")
{
    setOpaque (true);
    struct M { const char *id, *name, *tip; Colour c; };
    for (auto& m : { M { pid::zap, "Zap", "How far every sound swoops as it lands", theme::sound (collider::Zap) },
                     M { pid::fold, "Fold", "Wavefolding: from clean sine to crackle", theme::sound (collider::Glitch) },
                     M { pid::length, "Length", "Tight clicks to long tails", theme::sound (collider::Bleep) },
                     M { pid::room, "Room", "A small room around the drums", theme::sound (collider::Knock) },
                     M { pid::chaos, "Chaos", "Balls launch a little differently every loop", theme::sound (collider::Boom) },
                     M { pid::smash, "Smash", "Shatters hits into rolls. Automate it for fills", theme::sound (collider::Crack) },
                     M { pid::space, "Space", "Echo and smear, ducked by the kick", theme::sound (collider::Spray) },
                     M { pid::glue, "Glue", "Squeezes the drums into one kit, with a crushed copy underneath", theme::sound (collider::Tick) } })
    {
        auto* d = macros.add (new ParamDial (p.state, m.id, m.name, m.c, true));
        d->setTooltip (m.tip);
        addAndMakeVisible (d);
    }

    for (Component* c : std::initializer_list<Component*> { &stage, &timeline, &inspector, &play, &previous, &next, &world, &style, &fresh, &varied, &sounds, &undo, &redo, &bars, &swing, &tempo, &volume, &midi })
        addAndMakeVisible (c);

    swing.setTooltip ("Drags the hats and percussion behind the beat. Kick, snare and sub stay put");
    play.onClick = [this] { processor.run.store (! processor.run.load()); };
    previous.onClick = [this] { loadWorld ((worldIndex + collider::kWorlds - 1) % collider::kWorlds); };
    next.onClick = [this] { loadWorld ((worldIndex + 1) % collider::kWorlds); };
    world.onClick = [this] { worldMenu(); };
    style.onClick = [this] { styleMenu(); };
    fresh.setTooltip ("Search for a new world whose collisions groove");
    fresh.onClick = [this]
    {
        const auto seed = (uint32_t) random.nextInt (1 << 24) + 1000u;
        auto s = collider::generate (styleIndex, seed, model.scene.bars);
        processor.samples.dress (s, seed);
        model.edit (true, [&s] (collider::Scene& w) { w = s; });
        model.selection = {};
        setName ("Untitled", styleIndex);
    };
    varied.setTooltip ("Same drums, new angles");
    varied.onClick = [this]
    {
        const auto s = collider::vary (model.scene, (uint32_t) random.nextInt());
        model.edit (true, [&s] (collider::Scene& w) { w = s; });
    };
    sounds.setTooltip ("Same beat, different drums");
    sounds.onClick = [this]
    {
        auto s = model.scene;
        processor.dress (s, (uint32_t) random.nextInt());
        model.edit (true, [&s] (collider::Scene& w) { w = s; });
    };
    undo.onClick = [this] { model.undo(); };
    redo.onClick = [this] { model.redo(); };
    bars.onPick = [this] (int i) { model.edit (true, [i] (collider::Scene& s) { s.bars = 1 << i; }); };
    for (auto* b : { &previous, &next, &undo, &redo }) b->setTitle (b == &previous ? "Previous world" : b == &next ? "Next world" : b->getName());
    setName (p.state.state.getProperty ("world", "Untitled").toString(), p.state.state.getProperty ("style", 0));
    setSize (designWidth, designHeight);
}

void Console::setName (const String& n, int s)
{
    processor.state.state.setProperty ("world", n, nullptr);
    processor.state.state.setProperty ("style", s, nullptr);
    world.setName (n); world.repaint();
    styleIndex = jlimit (0, collider::kStyles - 1, s);
    style.setName (collider::styleName (styleIndex)); style.repaint();
    for (int i = 0; i < collider::kWorlds; ++i) if (n == collider::world (i).name) worldIndex = i;
}

void Console::loadWorld (int i)
{
    model.selection = {};
    model.edit (true, [] (collider::Scene&) {});       // so undo brings the old world back
    processor.loadWorld (i);
    setName (collider::world (i).name, collider::world (i).style);
}

void Console::worldMenu()
{
    PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    int last = -1;
    for (int i = 0; i < collider::kWorlds; ++i)
    {
        const auto& w = collider::world (i);
        if (w.style != last) menu.addSectionHeader (collider::styleName (last = w.style));
        menu.addItem (i + 1, w.name, true, world.getName() == w.name);
    }
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (world), [safe = SafePointer<Console> (this)] (int r) { if (r > 0 && safe != nullptr) safe->loadWorld (r - 1); });
}

void Console::styleMenu()
{
    PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    for (int i = 0; i < collider::kStyles; ++i) menu.addItem (i + 1, collider::styleName (i), true, i == styleIndex);
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (style), [safe = SafePointer<Console> (this)] (int r)
        { if (r > 0 && safe != nullptr) safe->setName (safe->world.getName(), r - 1); });
}

void Console::resized()
{
    auto h = Rectangle<int> (12, 10, designWidth - 24, 34);
    h.removeFromLeft (128);
    auto put = [&h] (Component& c, int w, int gap = 6) { c.setBounds (h.removeFromLeft (w)); h.removeFromLeft (gap); };
    put (play, 46, 14);
    put (previous, 28, 3); put (world, 122, 3); put (next, 28, 14);
    put (style, 74, 3); put (fresh, 88, 3); put (varied, 46, 3); put (sounds, 92, 10);
    put (undo, 28, 3); put (redo, 28, 10);
    put (swing, 92, 4); put (tempo, 98, 4); put (volume, 88, 0);
    midi.setBounds (h.removeFromRight (94));

    stage.setBounds (12, 54, 908, 454);
    inspector.setBounds (930, 54, 258, 454);
    bars.setBounds (802, 518, 118, 26);
    timeline.setBounds (12, 550, 908, 202);
    for (int i = 0; i < 8; ++i) macros[i]->setBounds (928 + (i % 4) * 66, 526 + (i / 4) * 114, 66, 106);
}

void Console::advance (float dt)
{
    model.refresh (dt);
    stage.tick();
    inspector.tick();
    timeline.repaint();

    const bool host = processor.hostPlaying.load();
    play.setToggleState (model.playing, dontSendNotification);
    play.setEnabled (! host);
    undo.setEnabled (model.canUndo());
    redo.setEnabled (model.canRedo());
    bars.set (model.scene.bars == 4 ? 2 : model.scene.bars - 1);
    const auto t = processor.hasHostTempo.load() ? String (processor.bpm.load(), 1) : String();
    if (t != tempo.overrideText) { tempo.overrideText = t; tempo.setEnabled (t.isEmpty()); tempo.repaint(); }

    float any = 0, kick = 0;
    for (int i = 0; i < collider::kObjects; ++i)
    {
        any = jmax (any, model.flash[(size_t) i]);
        if (model.scene.objects[(size_t) i].sound == collider::Boom) kick = jmax (kick, model.flash[(size_t) i]);
    }
    for (int i = 0; i < 8; ++i)
    {
        const float amount = (float) macros[i]->getValue();
        const float drive = i == 6 ? jmin (1.0f, processor.telemetry().space.load() * 4.0f) : i == 4 || i == 7 ? kick : any;
        macros[i]->setHeat (drive * amount, model.time);
    }
    repaint (0, 0, 140, 50);
}

void Console::paint (Graphics& g)
{
    paintStart = Time::getMillisecondCounterHiRes();
    g.fillAll (theme::ink);
    g.setColour (theme::text); g.setFont (theme::font (26, theme::bold));
    g.drawText ("Collider", 44, 10, 100, 34, Justification::centredLeft, false);
    // The mark closes on every beat
    const float b = model.playing ? model.beat - std::floor (model.beat) : 0.5f + 0.2f * std::sin (model.time);
    const float gap = 2.0f + 8.0f * std::sin (b * MathConstants<float>::pi);
    g.setColour (theme::volt); g.fillEllipse (Rectangle<float> (9, 9).withCentre ({ 26.0f - gap, 27.0f }));
    g.setColour (theme::sound (collider::Crack)); g.fillEllipse (Rectangle<float> (9, 9).withCentre ({ 26.0f + gap, 27.0f }));

    g.setColour (theme::dim); g.setFont (theme::font (15));
    g.drawText ("The pattern your world makes. Click a step to pin or mute it.", 14, 518, 500, 26, Justification::centredLeft, false);
    g.drawText ("Bars", 760, 518, 36, 26, Justification::centredRight, false);
}

void Console::paintOverChildren (Graphics&) { averagePaint += (Time::getMillisecondCounterHiRes() - paintStart - averagePaint) * 0.1; }

//==============================================================================
ColliderEditor::ColliderEditor (ColliderProcessor& p)
    : AudioProcessorEditor (p), owner (p), console (p),
      vblank (this, [this] (double now)
      {
          const double dt = lastTime > 0 ? now - lastTime : 0.0;
          // 60 fps is plenty; on a slow machine leave the host at least half the time
          if (lastTime > 0 && dt < jlimit (0.012, 0.05, console.paintMs() * 0.002)) return;
          lastTime = now;
          console.advance ((float) jlimit (0.0, 0.05, dt));
      })
{
    setLookAndFeel (&look);
    setOpaque (true);
    addAndMakeVisible (console);
    constexpr double ratio = (double) Console::designWidth / Console::designHeight;
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (ratio);
    setResizeLimits (Console::designWidth * 6 / 10, Console::designHeight * 6 / 10, Console::designWidth * 2, Console::designHeight * 2);
    const int w = jlimit (Console::designWidth * 6 / 10, Console::designWidth * 2, (int) p.state.state.getProperty ("editorWidth", Console::designWidth));
    setSize (w, roundToInt (w / ratio));
}

void ColliderEditor::resized()
{
    console.setTransform (AffineTransform::scale ((float) getWidth() / (float) Console::designWidth));
    owner.state.state.setProperty ("editorWidth", getWidth(), nullptr);
}

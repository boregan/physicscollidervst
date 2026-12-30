#include "Panels.h"

using namespace juce;
using namespace collider;

std::vector<int> Timeline::rows() const
{
    std::vector<int> r;
    for (int i = 0; i < kObjects; ++i) if (model.scene.objects[(size_t) i].used) r.push_back (i);
    return r;
}

void Timeline::applyAt (juce::Point<int> p, bool first)
{
    const auto list = rows();
    if (list.empty()) return;
    const float h = (float) getHeight() / (float) list.size();
    const int row = first ? jlimit (0, (int) list.size() - 1, (int) ((float) p.y / h)) : paintRow;
    if (! isPositiveAndBelow (row, (int) list.size())) return;
    const int drum = list[(size_t) row], cells = model.scene.cells();
    if (p.x < labelWidth)
    {
        if (first) { model.selection = { Selection::drum, drum }; model.processor.audition (drum); paintRow = -1; }
        return;
    }
    const int cell = jlimit (0, cells - 1, (p.x - labelWidth) * cells / jmax (1, getWidth() - labelWidth));
    if (! first && cell == lastCell) return;
    lastCell = cell;
    const auto now = model.scene.objects[(size_t) drum].cells[(size_t) cell];
    if (first)
    {
        paintRow = row;
        bool natural = false;
        for (int i = 0; i < model.pattern.count; ++i)
        {
            const auto& e = model.pattern.events[(size_t) i];
            natural |= e.object == drum && e.source != FromPin && (int) std::floor (e.beat * 4 + 0.5f) % cells == cell;
        }
        painting = now != Follow ? Follow : natural ? Muted : Pinned;
    }
    if (painting < 0 || now == painting) return;
    const auto v = (uint8_t) painting;
    model.edit (first, [=] (Scene& s) { s.objects[(size_t) drum].cells[(size_t) cell] = v; });
}

void Timeline::mouseDown (const MouseEvent& e) { applyAt (e.getPosition(), true); }
void Timeline::mouseDrag (const MouseEvent& e) { if (paintRow >= 0) applyAt (e.getPosition(), false); }

void Timeline::paint (Graphics& g)
{
    g.fillAll (theme::panel);
    const auto list = rows();
    if (list.empty()) return;
    const int cells = model.scene.cells();
    const float h = (float) getHeight() / (float) list.size(), w = (float) (getWidth() - labelWidth) / (float) cells;
    for (size_t r = 0; r < list.size(); ++r)
    {
        const int d = list[r];
        const auto& o = model.scene.objects[(size_t) d];
        const auto c = o.mute ? theme::track : theme::sound (o.sound);
        const float y = (float) r * h, f = model.flash[(size_t) d];
        if (model.selection == Selection { Selection::drum, d }) { g.setColour (theme::track); g.fillRect (0.0f, y, (float) labelWidth - 4, h - 2); }
        g.setColour (c.interpolatedWith (Colours::white, f * 0.7f));
        g.fillRect (0.0f, y, 4.0f + 7.0f * f, h - 2);
        g.setColour (theme::text.withAlpha (o.mute ? 0.4f : 1.0f));
        g.setFont (theme::font (jmin (16.0f, h), theme::semibold));
        g.drawText (drumName (o), Rectangle<float> (16, y, labelWidth - 18, h - 2), Justification::centredLeft, false);
        for (int k = 0; k < cells; ++k)
        {
            const Rectangle<float> box (labelWidth + (float) k * w, y, w - 1.5f, h - 2);
            g.setColour (k % 16 < 8 ? (k % 4 == 0 ? Colour (0xff23262c) : Colour (0xff1b1e23)) : (k % 4 == 0 ? Colour (0xff202329) : Colour (0xff181a1f)));
            g.fillRect (box);
            if (o.cells[(size_t) k] == Muted)
            {
                g.setColour (c.withAlpha (0.55f));
                g.drawLine (Line<float> (box.getCentreX() - 3, box.getCentreY() - 3, box.getCentreX() + 3, box.getCentreY() + 3), 1.4f);
                g.drawLine (Line<float> (box.getCentreX() + 3, box.getCentreY() - 3, box.getCentreX() - 3, box.getCentreY() + 3), 1.4f);
            }
        }
    }
    for (int i = 0; i < model.pattern.count; ++i)
    {
        const auto& e = model.pattern.events[(size_t) i];
        const auto it = std::find (list.begin(), list.end(), (int) e.object);
        if (it == list.end()) continue;
        const auto& o = model.scene.objects[e.object];
        const float y = (float) (it - list.begin()) * h, x = labelWidth + e.beat * 4.0f * w;
        const float since = model.playing ? model.beat - e.beat : -1.0f;
        const float hot = since >= 0 && since < 0.3f ? 1.0f - since / 0.3f : 0.0f;
        const float tall = (h - 4) * (0.35f + 0.65f * e.velocity);
        const Rectangle<float> box (x + 1, y + (h - 2 - tall) * 0.5f, (e.source == FromRatchet ? w * 0.28f : w - 3.5f), tall);
        g.setColour ((o.mute ? theme::track : theme::sound (o.sound)).interpolatedWith (Colours::white, hot * 0.8f).withAlpha (e.source == FromCable ? 0.6f : 1.0f));
        g.fillRoundedRectangle (box, 2);
        if (e.source == FromPin) { g.setColour (theme::ink); g.fillEllipse (Rectangle<float> (5, 5).withCentre (box.getCentre())); }   // a pin has a hole
    }
    for (int b = 1; b < model.scene.bars; ++b) { g.setColour (theme::ink); g.fillRect (labelWidth + (float) b * 16.0f * w - 2.0f, 0.0f, 2.5f, (float) getHeight()); }
    if (model.playing) { g.setColour (theme::volt); g.fillRect (labelWidth + model.beat * 4.0f * w - 1.0f, 0.0f, 2.0f, (float) getHeight()); }
}

//==============================================================================
void SoundTile::paint (Graphics& g)
{
    const auto a = getLocalBounds().toFloat().reduced (2);
    const auto c = theme::sound (sound);
    const bool over = isMouseOver();
    g.setColour (over ? theme::track : Colour (0xff1f2228)); g.fillRoundedRectangle (a, 5);
    g.setColour (c);
    const auto m = a.getTopLeft() + juce::Point<float> (20, a.getHeight() * 0.5f);
    g.drawLine ({ m - juce::Point<float> (8, 6), m + juce::Point<float> (8, 6) }, 4.0f);
    g.setColour (over ? c : theme::text);
    g.setFont (theme::font (17, theme::semibold));
    g.drawText (soundName (sound), a.withTrimmedLeft (38), Justification::centredLeft, false);
}

void SoundTile::mouseDrag (const MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 4) return;
    if (auto* c = DragAndDropContainer::findParentDragContainerFor (this); c != nullptr && ! c->isDragAndDropActive())
        c->startDragging (sound, this, ScaledImage (Image (Image::ARGB, 1, 1, true)));
}

void SoundTile::mouseDoubleClick (const MouseEvent&)
{
    Random r;
    model.addDrum (makeObject (sound, 0.3f + r.nextFloat() * 1.4f, 0.2f + r.nextFloat() * 0.6f, r.nextFloat() * kPi));
}

//==============================================================================
Inspector::Inspector (Model& m) : model (m)
{
    setOpaque (true);
    for (int i = 0; i < kSounds; ++i) addAndMakeVisible (tiles.add (new SoundTile (m, i)));
    auto pc = [] (double v) { return String (roundToInt (v * 100)) + "%"; };
    using S = Scene;
#define DRUM_FIELD(label, member, lo, hi, reset, format) \
    field (Selection::drum, label, lo, hi, reset, format, [] (const S& s, int i) { return s.objects[(size_t) i].member; }, [] (S& s, int i, float v) { s.objects[(size_t) i].member = v; });
    DRUM_FIELD ("Pitch", pitch, -24, 24, 0, [] (double v) { return (v > 0 ? "+" : "") + String (roundToInt (v)) + " st"; })
    DRUM_FIELD ("Decay", decay, 0, 1, 0.5, pc)
    DRUM_FIELD ("Zap", zap, 0, 1, 0.5, pc)
    DRUM_FIELD ("Fold", fold, 0, 1, 0.15, pc)
    DRUM_FIELD ("Blend", blend, 0, 1, 0, [] (double v) { return v < 0.005 ? String ("Sample") : v > 0.995 ? String ("Synth") : String (roundToInt (v * 100)) + "%"; })
    DRUM_FIELD ("Melody", spread, 0, 1, 0, pc)
    DRUM_FIELD ("Level", level, 0, 1, 0.75, pc)
#undef DRUM_FIELD
    fields[0].dial->setRange (-24, 24, 1);
    field (Selection::ball, "Speed", 0.1, 1.0, 0.4, pc, [] (const S& s, int i) { return s.balls[(size_t) i].pace; }, [] (S& s, int i, float v) { s.balls[(size_t) i].pace = v; });
    field (Selection::cable, "Amount", 0, 1, 0.4, {}, [] (const S& s, int i) { return s.cables[(size_t) i].amount; }, [] (S& s, int i, float v) { s.cables[(size_t) i].amount = v; });
    fields.back().dial->format = [this] (double v)
    {
        const auto& c = model.scene.cables[(size_t) jmax (0, model.selection.index)];
        return c.modulate ? String (roundToInt (v * 100)) + "%" : String (c.delaySixteenths()) + "/16 later";
    };

    for (Component* c : std::initializer_list<Component*> { &addBall, &soundButton, &kindButton, &sampleButton, &before, &after, &folder, &muteButton, &removeButton, &copyButton, &shape, &kind, &grid }) addAndMakeVisible (c);
    addBall.onClick = [this] { model.addBall(); };
    removeButton.onClick = [this] { model.remove (model.selection); };
    copyButton.onClick = [this]
    {
        auto o = model.scene.objects[(size_t) model.selection.index];
        o.x = std::fmod (o.x + 0.2f, kWorldW - 0.1f) + 0.05f;
        o.cells.fill (Follow);
        model.addDrum (o);
    };
    muteButton.onClick = [this] { const int i = model.selection.index; model.edit (true, [i] (S& s) { auto& o = s.objects[(size_t) i]; o.mute = ! o.mute; }); };
    soundButton.onClick = [this]
    {
        PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        const int i = model.selection.index;
        for (int k = 0; k < kSounds; ++k)
            menu.addColouredItem (k + 1, soundName (k), theme::sound (k), true, k == model.scene.objects[(size_t) i].sound);
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (soundButton), [safe = SafePointer<Inspector> (this), i] (int r)
        {
            if (r == 0 || safe == nullptr || ! safe->model.scene.objects[(size_t) i].used) return;
            safe->model.edit (true, [=] (S& s)
            {
                auto& o = s.objects[(size_t) i];
                const auto fresh = makeObject (r - 1, o.x, o.y, o.angle);
                o.sound = fresh.sound; o.kind = fresh.kind; o.fold = fresh.fold; o.spread = fresh.spread; o.level = fresh.level; o.sample = 0; o.zap = fresh.zap; o.decay = fresh.decay;
            });
            safe->model.processor.audition (i);
        });
    };
    kindButton.setTooltip ("Pick a different character for this drum");
    kindButton.onClick = [this]
    {
        PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        const int i = model.selection.index;
        const auto& o = model.scene.objects[(size_t) i];
        for (int k = 0; k < kindCount (o.sound); ++k) menu.addItem (k + 1, kindName (o.sound, k), true, k == o.kind);
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (kindButton), [safe = SafePointer<Inspector> (this), i, sound = o.sound] (int r)
        {
            if (r == 0 || safe == nullptr || ! safe->model.scene.objects[(size_t) i].used || safe->model.scene.objects[(size_t) i].sound != sound) return;
            safe->model.edit (true, [=] (Scene& s) { s.objects[(size_t) i].kind = (uint8_t) (r - 1); });
            safe->model.processor.audition (i);
        });
    };
    sampleButton.setTooltip ("Pick a sample for this drum, or drop a file on the drum itself");
    sampleButton.onClick = [this] { sampleMenu(); };
    before.setTitle ("Previous sample"); after.setTitle ("Next sample");
    before.onClick = [this] { stepSample (-1); };
    after.onClick = [this] { stepSample (1); };
    folder.setTooltip ("Point at a folder of one-shots or loops. New worlds then draw from it. The files stay where they are");
    folder.onClick = [this]
    {
        if (model.processor.samples.library->total() == 0) { chooseFolder(); return; }
        PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        menu.addItem (1, "Add another folder...");
        menu.addItem (2, "Forget my folders");
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (folder), [safe = SafePointer<Inspector> (this)] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1) safe->chooseFolder();
            if (r == 2) safe->model.processor.samples.library->forgetFolders();
        });
    };
    shape.onPick = [this] (int v) { const int i = model.selection.index; model.edit (true, [=] (S& s) { auto& o = s.objects[(size_t) i]; if (o.disc != (v == 1)) o.size *= v == 1 ? 0.55f : 1.8f; o.disc = v == 1; }); };
    kind.onPick = [this] (int v) { const int i = model.selection.index; model.edit (true, [=] (S& s) { s.cables[(size_t) i].modulate = v == 1; }); };
    grid.onPick = [this] (int v) { const int i = model.selection.index; model.edit (true, [=] (S& s) { s.balls[(size_t) i].grid = (uint8_t) v; }); };
}

static SampleLibrary::Group groupFor (int sound)
{
    return sound == Boom || sound == Drop ? SampleLibrary::Kicks : sound == Crack ? SampleLibrary::Snares : sound == Tick || sound == Spray ? SampleLibrary::Hats : SampleLibrary::Percs;
}

void Inspector::setSample (int drum, const String& reference)
{
    const auto id = model.processor.samples.idOf (reference);
    model.edit (true, [=] (Scene& s) { auto& o = s.objects[(size_t) drum]; if (o.sample == 0) o.blend = 0; o.sample = id; });
    model.processor.audition (drum);
}

/** Walks through the matching samples, and through the hits inside each loop. */
void Inspector::stepSample (int by)
{
    if (model.selection.kind != Selection::drum) return;
    auto& bank = model.processor.samples;
    const int i = model.selection.index;
    const auto& o = model.scene.objects[(size_t) i];
    const auto group = groupFor (o.sound);
    const int n = bank.library->size (group);
    if (n == 0) { sampleMenu(); return; }
    const auto now = bank.referenceOf (o.sample);
    const auto path = now.upToLastOccurrenceOf ("|", false, false);
    int at = -1, slice = now.fromLastOccurrenceOf ("|", false, false).getIntValue();
    for (int k = 0; k < n && at < 0; ++k) if (bank.library->pick (group, k).getFullPathName() == path) at = k;
    if (at < 0) { at = by > 0 ? -1 : n; slice = 0; }
    else if (slice > 0 && slice + by >= 1 && slice + by <= bank.hitsIn (File (path))) { setSample (i, path + "|" + String (slice + by)); return; }
    for (int tries = 0; tries < jmin (n, 20); ++tries)       // skip anything unreadable
    {
        at += by;
        const auto f = bank.library->pick (group, at);
        if (const int hits = bank.hitsIn (f); hits > 0) { setSample (i, f.getFullPathName() + "|" + String (hits == 1 ? 0 : by > 0 ? 1 : hits)); return; }
    }
}

void Inspector::sampleMenu()
{
    if (model.selection.kind != Selection::drum) return;
    PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    const int i = model.selection.index;
    auto& library = *model.processor.samples.library;
    menu.addItem (1, "Surprise me", library.size (groupFor (model.scene.objects[(size_t) i].sound)) > 0);
    menu.addItem (2, "Choose a file...");
    menu.addItem (3, library.total() > 0 ? "Add another folder..." : "Use my sample folder...");
    menu.addItem (4, "No sample", model.scene.objects[(size_t) i].sample != 0);
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (sampleButton), [safe = SafePointer<Inspector> (this), i] (int r)
    {
        if (r == 0 || safe == nullptr || ! safe->model.scene.objects[(size_t) i].used) return;
        auto& m = safe->model;
        auto& bank = m.processor.samples;
        const auto group = groupFor (m.scene.objects[(size_t) i].sound);
        Random random;
        if (r == 1)
            for (int tries = 0; tries < 20; ++tries)
            {
                const auto f = bank.library->pick (group, random.nextInt (1 << 20));
                if (const int hits = bank.hitsIn (f); hits > 0) { safe->setSample (i, f.getFullPathName() + "|" + String (hits > 1 ? 1 + random.nextInt (hits) : 0)); break; }
            }
        if (r == 2) safe->chooseFile();
        if (r == 3) safe->chooseFolder();
        if (r == 4) { m.edit (true, [i] (Scene& s) { s.objects[(size_t) i].sample = 0; }); m.processor.audition (i); }
    });
}

void Inspector::chooseFile()
{
    const int i = model.selection.index;
    chooser = std::make_unique<FileChooser> ("Pick a sample", File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe = SafePointer<Inspector> (this), i] (const FileChooser& c)
    {
        if (safe == nullptr || ! c.getResult().existsAsFile() || i < 0 || ! safe->model.scene.objects[(size_t) i].used) return;
        safe->setSample (i, c.getResult().getFullPathName() + "|" + String (safe->model.processor.samples.hitsIn (c.getResult()) > 1 ? 1 : 0));
    });
}

void Inspector::chooseFolder()
{
    chooser = std::make_unique<FileChooser> ("Pick a folder of drum samples");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [safe = SafePointer<Inspector> (this)] (const FileChooser& c)
    {
        if (safe == nullptr || ! c.getResult().isDirectory()) return;
        safe->model.processor.samples.library->addFolder (c.getResult());
        safe->dressWhenRead = 1;
    });
}

void Inspector::field (Selection::Kind k, const char* label, double lo, double hi, double reset, std::function<String (double)> format,
                       std::function<float (const Scene&, int)> get, std::function<void (Scene&, int, float)> set)
{
    auto d = std::make_unique<Dial> (label, theme::volt);
    d->setRange (lo, hi);
    d->setDoubleClickReturnValue (true, reset);
    d->format = std::move (format);
    addChildComponent (*d);
    auto* raw = d.get();
    const auto index = fields.size();
    auto fresh = std::make_shared<bool> (true);
    raw->onDragStart = [fresh] { *fresh = true; };
    raw->onDragEnd = [this, k, fresh] { *fresh = true; if (k == Selection::drum && model.selection.kind == k) model.processor.audition (model.selection.index); };
    raw->onValueChange = [this, index, raw, fresh]
    {
        const auto& f = fields[index];
        if (model.selection.kind != f.kind) return;
        const int i = model.selection.index;
        const bool first = *fresh;
        *fresh = false;
        model.edit (first, [&] (Scene& s) { f.set (s, i, (float) raw->getValue()); });
    };
    fields.push_back ({ std::move (d), k, std::move (get), std::move (set) });
}

void Inspector::rebuild()
{
    shown = model.selection;
    const auto k = shown.kind;
    for (auto* t : tiles) t->setVisible (k == Selection::nothing);
    for (auto& f : fields) f.dial->setVisible (f.kind == k);
    addBall.setVisible (k == Selection::nothing); folder.setVisible (k == Selection::nothing);
    for (Component* c : std::initializer_list<Component*> { &sampleButton, &before, &after }) c->setVisible (k == Selection::drum);
    soundButton.setVisible (k == Selection::drum); kindButton.setVisible (k == Selection::drum); muteButton.setVisible (k == Selection::drum); copyButton.setVisible (k == Selection::drum); shape.setVisible (k == Selection::drum);
    removeButton.setVisible (k != Selection::nothing);
    kind.setVisible (k == Selection::cable); grid.setVisible (k == Selection::ball);
    resized();
    repaint();
}

void Inspector::tick()
{
    if (model.selection != shown) rebuild();
    auto& library = *model.processor.samples.library;
    if (dressWhenRead != 0 && library.isReady())
    {
        // The folder has been read: put it to use straight away
        dressWhenRead = 0;
        auto fresh = model.scene;
        model.processor.samples.dress (fresh, (uint32_t) Random::getSystemRandom().nextInt());
        model.edit (true, [&fresh] (Scene& s) { s = fresh; });
    }
    const String folderText = ! library.isReady() ? "Reading..." : library.total() > 0 ? String (library.total()) + " samples" : String ("Use my samples");
    if (folder.getName() != folderText) { folder.setName (folderText); folder.repaint(); }
    const int i = shown.index;
    const auto& s = model.scene;
    if (shown.kind == Selection::nothing) return;
    for (auto& f : fields)
        if (f.kind == shown.kind)
        {
            f.dial->setValue (f.get (s, i), dontSendNotification);
            if (f.kind == Selection::drum) { f.dial->setColour (theme::sound (s.objects[(size_t) i].sound)); f.dial->setHeat (model.flash[(size_t) i], model.time); }
        }
    if (shown.kind == Selection::drum)
    {
        const auto& o = s.objects[(size_t) i];
        shape.colour = theme::sound (o.sound);
        shape.set (o.disc ? 1 : 0);
        if (soundButton.getName() != soundName (o.sound)) { soundButton.setName (soundName (o.sound)); soundButton.repaint(); }
        const String kindText = String ("Kind:  ") + kindName (o.sound, o.kind);
        if (kindButton.getName() != kindText) { kindButton.setName (kindText); kindButton.repaint(); repaint(); }
        String sampleText = o.sample == 0 ? String ("Add a sample") : model.processor.samples.nameOf (o.sample);
        if (sampleText.length() > 22) sampleText = "..." + sampleText.getLastCharacters (20);
        if (sampleButton.getName() != sampleText) { sampleButton.setName (sampleText); sampleButton.repaint(); }
        fields[4].dial->setEnabled (o.sample != 0); fields[4].dial->setAlpha (o.sample != 0 ? 1.0f : 0.35f);
        kindButton.setEnabled (kindCount (o.sound) > 1);
        muteButton.setToggleState (o.mute, dontSendNotification);
    }
    if (shown.kind == Selection::ball) grid.set (s.balls[(size_t) i].grid);
    if (shown.kind == Selection::cable) kind.set (s.cables[(size_t) i].modulate ? 1 : 0);
}

void Inspector::resized()
{
    auto a = getLocalBounds().reduced (14, 10);
    a.removeFromTop (54);
    if (shown.kind == Selection::nothing)
    {
        auto last = a.removeFromBottom (34);
        folder.setBounds (last.removeFromLeft (last.getWidth() / 2 + 6)); last.removeFromLeft (8); addBall.setBounds (last);
        a.removeFromBottom (8);
        const int h = a.getHeight() / 6;
        for (int i = 0; i < kSounds; ++i) tiles[i]->setBounds (a.getX() + (i % 2) * a.getWidth() / 2, a.getY() + (i / 2) * h, a.getWidth() / 2, h);
        return;
    }
    removeButton.setBounds (a.removeFromBottom (32));
    a.removeFromBottom (8);
    if (shown.kind == Selection::drum)
    {
        auto top = a.removeFromTop (32);
        soundButton.setBounds (top.removeFromLeft (top.getWidth() / 2 - 4)); top.removeFromLeft (8); shape.setBounds (top);
        a.removeFromTop (6);
        kindButton.setBounds (a.removeFromTop (30));
        a.removeFromTop (6);
        auto row = a.removeFromTop (30);
        before.setBounds (row.removeFromLeft (28)); row.removeFromLeft (4); after.setBounds (row.removeFromRight (28)); row.removeFromRight (4); sampleButton.setBounds (row);
        a.removeFromTop (10);
        auto bottom = a.removeFromBottom (32);
        muteButton.setBounds (bottom.removeFromLeft (bottom.getWidth() / 2 - 4)); bottom.removeFromLeft (8); copyButton.setBounds (bottom);
        a.removeFromBottom (8);
        for (int i = 0; i < 7; ++i)
        {
            const int across = i < 4 ? 4 : 3, column = i < 4 ? i : i - 4, w = a.getWidth() / across;
            fields[(size_t) i].dial->setBounds (Rectangle<int> (a.getX() + column * w, a.getY() + (i < 4 ? 0 : 1) * a.getHeight() / 2, w, a.getHeight() / 2).reduced (1, 3));
        }
        return;
    }
    (shown.kind == Selection::ball ? grid : kind).setBounds (a.removeFromTop (32));
    a.removeFromTop (16);
    fields[shown.kind == Selection::ball ? 7 : 8].dial->setBounds (a.removeFromTop (120).withSizeKeepingCentre (130, 120));
}

void Inspector::paint (Graphics& g)
{
    g.fillAll (theme::panel);
    const auto& s = model.scene;
    String title = "Sounds", hint = "Drag one into the chamber";
    if (shown.kind == Selection::drum) { title = soundName (s.objects[(size_t) shown.index].sound); hint = "Pull its small ring onto another drum to patch it"; }
    if (shown.kind == Selection::ball) { title = "Ball"; hint = "Every flight lasts whole steps of this grid"; }
    if (shown.kind == Selection::cable)
    {
        const auto& c = s.cables[(size_t) shown.index];
        title = "Cable"; hint = String (soundName (s.objects[c.from].sound)) + " into " + soundName (s.objects[c.to].sound);
    }
    auto a = getLocalBounds().reduced (16, 10).toFloat();
    g.setColour (theme::text); g.setFont (theme::font (23, theme::bold));
    g.drawText (title, a.removeFromTop (27), Justification::centredLeft, false);
    g.setColour (theme::dim); g.setFont (theme::font (15));
    g.drawText (hint, a.removeFromTop (18), Justification::centredLeft, true);
}

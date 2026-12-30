#include "PluginProcessor.h"
#include "ui/Editor.h"

using namespace juce;

static AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto percent = [&layout] (const char* id, const char* name, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 2 }, name, NormalisableRange<float> (0, 1), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100)) + "%"; })
                                           .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 100.0f; })));
    };
    percent (pid::zap, "Zap", 0.5f);
    percent (pid::fold, "Fold", 0.35f);
    percent (pid::length, "Length", 0.5f);
    percent (pid::chaos, "Chaos", 0);
    percent (pid::smash, "Smash", 0);
    percent (pid::space, "Space", 0.3f);
    percent (pid::swing, "Swing", 0);
    percent (pid::glue, "Glue", 0.5f);
    percent (pid::room, "Room", 0.5f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::tempo, 2 }, "Tempo", NormalisableRange<float> (60, 200, 0.1f), 140.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::volume, 2 }, "Volume", NormalisableRange<float> (-48, 6, 0.1f, 2.0f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    return layout;
}

ColliderProcessor::ColliderProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "ColliderWorld", makeLayout())
{
    auto raw = [this] (const char* id) { return state.getRawParameterValue (id); };
    pChaos = raw (pid::chaos); pZap = raw (pid::zap); pFold = raw (pid::fold); pLength = raw (pid::length); pSmash = raw (pid::smash);
    pSpace = raw (pid::space); pSwing = raw (pid::swing); pTempo = raw (pid::tempo); pVolume = raw (pid::volume);
    pGlue = raw (pid::glue); pRoom = raw (pid::room);
    loadWorld (0);
}

collider::Controls ColliderProcessor::controls() const
{
    return { pChaos->load(), pZap->load(), pFold->load(), pLength->load(), pSmash->load(), pSpace->load(), pSwing->load(), pVolume->load(), pGlue->load(), pRoom->load() };
}

collider::Scene ColliderProcessor::getScene() const
{
    const SpinLock::ScopedLockType lock (sceneLock);
    return scene;
}

void ColliderProcessor::setScene (const collider::Scene& s)
{
    // Read any new audio before taking the lock the audio thread also wants
    collider::Kit fresh;
    for (size_t i = 0; i < collider::kObjects; ++i) if (s.objects[i].used && s.objects[i].sample != 0) fresh[i] = samples.get (s.objects[i].sample);
    const SpinLock::ScopedLockType lock (sceneLock);
    scene = s;
    std::swap (kit, fresh);
    version.fetch_add (1);
}

void ColliderProcessor::dress (collider::Scene& s, uint32_t seed)
{
    collider::dress (s, seed);
    samples.dress (s, seed);
}

void ColliderProcessor::timerCallback()
{
    if (! samples.library->isReady()) return;
    stopTimer();
    auto s = getScene();
    if (undressed == version.load()) samples.dress (s, 1);       // a fresh world nobody has touched yet
    setScene (s);                                               // and look again for any samples a session couldn't find
}

void ColliderProcessor::loadWorld (int index)
{
    const auto& w = collider::world (index);
    auto s = collider::generate (w.style, w.seed);
    samples.dress (s, w.seed);
    setScene (s);
    if (! samples.library->isReady()) { undressed = version.load(); startTimer (100); }
    auto set = [this] (const char* id, float v)
    {
        auto* p = state.getParameter (id);
        if (std::abs (p->getValue() - p->convertTo0to1 (v)) > 1.0e-5f) p->setValueNotifyingHost (p->convertTo0to1 (v));
    };
    set (pid::chaos, w.controls.chaos);   set (pid::zap, w.controls.zap);     set (pid::fold, w.controls.fold);
    set (pid::length, w.controls.length); set (pid::smash, w.controls.smash); set (pid::space, w.controls.space);
    set (pid::swing, w.controls.swing);   set (pid::tempo, collider::styleTempo (w.style));
    state.state.setProperty ("world", w.name, nullptr);
    state.state.setProperty ("style", w.style, nullptr);
}

void ColliderProcessor::prepareToPlay (double sampleRate, int block)
{
    scratch.assign ((size_t) jmax (1, block), 0.0f);
    engine.setControls (controls());
    engine.prepare (sampleRate);
    { const SpinLock::ScopedLockType lock (sceneLock); engine.setScene (scene, kit); }
    audioVersion = version.load();
    freeBeat = 0;
}

bool ColliderProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == AudioChannelSet::stereo() || out == AudioChannelSet::mono();
}

void ColliderProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    if (version.load() != audioVersion)
    {
        // Never wait for the UI: if it is mid-write, pick the change up next block
        const SpinLock::ScopedTryLockType lock (sceneLock);
        if (lock.isLocked()) { engine.setScene (scene, kit); audioVersion = version.load(); }
    }
    engine.setControls (controls());

    collider::Transport t;
    t.bpm = pTempo->load();
    bool host = false, tempoFromHost = false;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            if (const auto b = pos->getBpm(); b.hasValue() && *b > 1.0 && ! JUCEApplicationBase::isStandaloneApp()) { t.bpm = *b; tempoFromHost = true; }
            if (const auto ppq = pos->getPpqPosition(); ppq.hasValue() && pos->getIsPlaying()) { t.beat = *ppq; host = true; }
        }
    hostPlaying.store (host);
    hasHostTempo.store (tempoFromHost);
    bpm.store (t.bpm);
    if (! host) { t.beat = freeBeat; if (! run.load()) freeBeat = 0; }
    t.playing = host || run.load();

    if (const auto mask = auditions.exchange (0); mask != 0)
        for (int i = 0; i < collider::kObjects; ++i) if (mask & (1u << i)) engine.hit (i, 0.9f);

    const int total = buffer.getNumSamples();
    const bool stereo = buffer.getNumChannels() > 1;
    const double perSample = t.bpm / 60.0 / getSampleRate();
    auto render = [&] (int from, int to)
    {
        while (from < to)
        {
            const int n = stereo ? to - from : jmin (to - from, (int) scratch.size());
            auto* l = buffer.getWritePointer (0, from);
            auto* r = stereo ? buffer.getWritePointer (1, from) : scratch.data();
            engine.render (l, r, n, t);
            if (! stereo) for (int i = 0; i < n; ++i) l[i] = 0.5f * (l[i] + r[i]);
            if (t.playing) t.beat += perSample * n;
            from += n;
        }
    };
    int done = 0;
    for (const auto meta : midi)
    {
        const int at = jlimit (done, total, meta.samplePosition);
        render (done, at);
        done = at;
        const auto m = meta.getMessage();
        if (! m.isNoteOn()) continue;
        if (m.getNoteNumber() < 48) engine.hit (m.getNoteNumber() - 36, m.getFloatVelocity());   // C1 up: play the drums
        else engine.setTranspose ((float) (m.getNoteNumber() - 60));                             // C2 up: transpose the tuned ones
    }
    render (done, total);
    if (! host && t.playing) freeBeat = t.beat;
}

//==============================================================================
static ValueTree toTree (const collider::Scene& s, const SampleBank& samples)
{
    ValueTree tree ("World");
    tree.setProperty ("bars", s.bars, nullptr);
    auto add = [&tree] (const char* type, int slot, std::initializer_list<std::pair<const char*, var>> values)
    {
        ValueTree t (type);
        t.setProperty ("slot", slot, nullptr);
        for (auto& [k, v] : values) t.setProperty (k, v, nullptr);
        tree.appendChild (t, nullptr);
    };
    for (int i = 0; i < collider::kObjects; ++i)
        if (const auto& o = s.objects[(size_t) i]; o.used)
        {
            String cells;
            for (auto c : o.cells) cells << String ((int) c);
            add ("Drum", i, { { "sound", o.sound }, { "kind", o.kind }, { "disc", o.disc }, { "mute", o.mute }, { "x", o.x }, { "y", o.y }, { "angle", o.angle }, { "size", o.size },
                              { "pitch", o.pitch }, { "decay", o.decay }, { "zap", o.zap }, { "fold", o.fold }, { "spread", o.spread }, { "level", o.level }, { "cells", cells },
                              { "sample", samples.referenceOf (o.sample) }, { "blend", o.blend } });
        }
    for (int i = 0; i < collider::kBalls; ++i)
        if (const auto& b = s.balls[(size_t) i]; b.used)
            add ("Ball", i, { { "x", b.x }, { "y", b.y }, { "angle", b.angle }, { "pace", b.pace }, { "grid", b.grid } });
    for (int i = 0; i < collider::kCables; ++i)
        if (const auto& c = s.cables[(size_t) i]; c.used)
            add ("Cable", i, { { "modulate", c.modulate }, { "from", c.from }, { "to", c.to }, { "amount", c.amount } });
    return tree;
}

/** Everything is range-checked: a damaged session must not be able to crash the audio thread. */
static collider::Scene fromTree (const ValueTree& tree, SampleBank& samples)
{
    collider::Scene s;
    const int bars = tree.getProperty ("bars", 2);
    s.bars = bars >= 4 ? 4 : bars >= 2 ? 2 : 1;
    for (const auto t : tree)
    {
        auto f = [&t] (const char* id, float def, float lo, float hi)
        {
            const float v = (float) t.getProperty (id, def);
            return std::isfinite (v) ? jlimit (lo, hi, v) : def;
        };
        const int slot = t.getProperty ("slot", -1);
        if (t.hasType ("Drum") && isPositiveAndBelow (slot, collider::kObjects))
        {
            collider::Object o;
            o.used = true;
            o.sound = (uint8_t) f ("sound", 0, 0, collider::kSounds - 1);
            o.kind = (uint8_t) f ("kind", 0, 0, (float) (collider::kindCount (o.sound) - 1));
            o.disc = t.getProperty ("disc"); o.mute = t.getProperty ("mute");
            o.x = f ("x", 1, 0, collider::kWorldW); o.y = f ("y", 0.5f, 0, collider::kWorldH);
            o.angle = f ("angle", 0, -100, 100); o.size = f ("size", 0.14f, 0.03f, 0.5f);
            o.pitch = f ("pitch", 0, -24, 24); o.decay = f ("decay", 0.5f, 0, 1); o.zap = f ("zap", 0.5f, 0, 1);
            o.fold = f ("fold", 0.2f, 0, 1); o.spread = f ("spread", 0, 0, 1); o.level = f ("level", 0.75f, 0, 1);
            o.blend = f ("blend", 0, 0, 1);
            o.sample = samples.idOf (t.getProperty ("sample").toString());
            const auto cells = t.getProperty ("cells").toString();
            for (int i = 0; i < jmin (collider::kMaxCells, cells.length()); ++i) o.cells[(size_t) i] = (uint8_t) jlimit (0, 2, (int) (cells[i] - '0'));
            s.objects[(size_t) slot] = o;
        }
        else if (t.hasType ("Ball") && isPositiveAndBelow (slot, collider::kBalls))
            s.balls[(size_t) slot] = { true, f ("x", 1, 0, collider::kWorldW), f ("y", 0.5f, 0, collider::kWorldH), f ("angle", 0, -100, 100),
                                       f ("pace", 0.3f, 0.05f, 2), (uint8_t) f ("grid", 2, 0, collider::kGrids - 1) };
        else if (t.hasType ("Cable") && isPositiveAndBelow (slot, collider::kCables))
            s.cables[(size_t) slot] = { true, (bool) t.getProperty ("modulate"), (uint8_t) f ("from", 0, 0, collider::kObjects - 1),
                                        (uint8_t) f ("to", 0, 0, collider::kObjects - 1), f ("amount", 0.4f, 0, 1) };
    }
    return s;
}

void ColliderProcessor::getStateInformation (MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.removeChild (tree.getChildWithName ("World"), nullptr);
    tree.appendChild (toTree (getScene(), samples), nullptr);
    if (auto xml = tree.createXml()) copyXmlToBinary (*xml, dest);
}

void ColliderProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return;
    auto tree = ValueTree::fromXml (*xml);
    if (const auto w = tree.getChildWithName ("World"); w.isValid())
    {
        setScene (fromTree (w, samples));
        if (! samples.library->isReady()) startTimer (100);
        tree.removeChild (w, nullptr);
    }
    state.replaceState (tree);
}

AudioProcessorEditor* ColliderProcessor::createEditor() { return new ColliderEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ColliderProcessor(); }

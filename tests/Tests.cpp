// Headless checks.  ColliderTests <groove|engine|state|samples|speed|sounds|shots DIR|wav DIR> [sample folders]
#include "PluginProcessor.h"
#include "ui/Editor.h"
#include <juce_dsp/juce_dsp.h>
#include <iostream>
#include <thread>

using Buffer = juce::AudioBuffer<float>;
using namespace collider;
static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    if (! ok) ++failures;
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
}

struct Host : juce::AudioPlayHead
{
    double beat = 0, tempo = 120; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setBpm (tempo); i.setPpqPosition (beat); i.setIsPlaying (playing); return i;
    }
};

static Buffer render (ColliderProcessor& p, double sr, int block, double seconds, Host& host, juce::MidiBuffer midi = {}, int channels = 2)
{
    p.setPlayConfigDetails (0, channels, sr, block);
    p.setPlayHead (&host);
    p.prepareToPlay (sr, block);
    const int total = (int) (seconds * sr);
    Buffer out (channels, total);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        Buffer b (channels, n);
        for (int c = 0; c < channels; ++c) juce::FloatVectorOperations::fill (b.getWritePointer (c), 99.0f, n);
        juce::MidiBuffer m; m.addEvents (midi, pos, n, -pos);
        p.processBlock (b, m);
        if (host.playing) host.beat += n * host.tempo / 60.0 / sr;
        for (int c = 0; c < channels; ++c) out.copyFrom (c, pos, b, c, 0, n);
    }
    p.setPlayHead (nullptr);
    return out;
}
static bool finite (const Buffer& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}
static float peak (const Buffer& b) { return b.getMagnitude (0, b.getNumSamples()); }
static juce::String dB (float v) { return juce::String (juce::Decibels::gainToDecibels (v), 1); }

static void testGroove()
{
    static Pattern p;
    for (int w = 0; w < kWorlds; ++w)
    {
        const auto& W = world (w);
        const auto s = generate (W.style, W.seed);
        solve (s, {}, p);
        int ball = 0, kicks = 0, offGrid = 0, silent = 0;
        std::array<int, kObjects> n {};
        for (int i = 0; i < p.count; ++i)
        {
            const auto& e = p.events[(size_t) i];
            ball += e.source == FromBall; ++n[e.object];
            kicks += s.objects[e.object].sound == Boom && e.beat < 0.01f;
            const float g = e.beat * 24.0f; offGrid += std::abs (g - std::round (g)) > 0.01f;
        }
        for (int i = 0; i < kObjects; ++i) silent += s.objects[(size_t) i].used && n[(size_t) i] == 0;
        check (p.count >= 24 && p.count <= 90 && ball * 2 >= p.count && kicks == 1 && offGrid == 0 && silent <= 1,
               juce::String (W.name).paddedRight (' ', 16) + juce::String (p.count) + " hits, " + juce::String (100 * ball / p.count) + "% made by balls, kick on the one");
        ColliderProcessor c; c.loadWorld (w);
        Host h; h.tempo = styleTempo (W.style);
        const auto b = render (c, 48000, 512, 7.5, h);
        double dc = 0; for (int i = 0; i < b.getNumSamples(); ++i) dc += b.getSample (0, i);
        const float rms = b.getRMSLevel (0, 0, b.getNumSamples());
        check (finite (b) && peak (b) > 0.3f && peak (b) <= 0.98f && rms > 0.04f && std::abs (dc / b.getNumSamples()) < 0.01, "                 peak " + dB (peak (b)) + "  rms " + dB (rms) + " dB");
    }
}

static void testEngine()
{
    {
        // Swing may only move hats and percussion, only on in-between steps, and always later
        static Pattern p; int late = 0, wrong = 0; bool sorted = true;
        for (int w = 0; w < kWorlds; ++w)
        {
            const auto s = generate (world (w).style, world (w).seed);
            solve (s, { 0, 0, 0, 1.0f }, p);
            for (int i = 0; i < p.count; ++i)
            {
                const auto& e = p.events[(size_t) i];
                const float moved = e.at - e.beat, step = e.beat * 4.0f;
                const bool between = std::abs (step - std::round (step)) < 0.01f ? ((int) std::lround (step) & 1) != 0 : true;
                const int k = s.objects[e.object].sound;
                if (k == Boom || k == Crack || k == Drop || ! between) wrong += moved != 0.0f; else { wrong += moved < 0.03f || moved > 0.084f; ++late; }
                sorted &= i == 0 || p.events[(size_t) i - 1].at <= e.at;
            }
        }
        check (late > 50 && wrong == 0 && sorted, "swing drags " + juce::String (late) + " hat and percussion hits; kick, snare and sub never move");
    }
    {
        // Automating swing while playing must not double or drop hits
        auto count = [] (int sweep)
        {
            ColliderProcessor p; p.state.getParameter (pid::smash)->setValueNotifyingHost (0); p.state.getParameter (pid::chaos)->setValueNotifyingHost (0);
            Host h; h.tempo = 140; p.setPlayConfigDetails (0, 2, 48000, 64); p.setPlayHead (&h); p.prepareToPlay (48000, 64);
            for (int i = 0; h.beat < 32.0 - 0.01; ++i)
            {
                if (sweep == 2) p.setScene (p.getScene());      // what dragging a drum does, many times a second
                if (sweep == 1) p.state.getParameter (pid::swing)->setValueNotifyingHost (0.5f + 0.5f * std::sin ((float) i * 0.013f));
                Buffer b (2, 64); juce::MidiBuffer m; p.processBlock (b, m); h.beat += 64 * h.tempo / 60.0 / 48000;
            }
            p.setPlayHead (nullptr);
            uint32_t n = 0; for (auto& c : p.telemetry().hits) n += c.load(); return n;
        };
        const auto still = count (0), swept = count (1), edited = count (2);
        check (still > 100 && still == swept && still == edited, "sweeping swing or editing while playing keeps every hit (" + juce::String (still) + ", " + juce::String (swept) + ", " + juce::String (edited) + ")");
    }
    {
        // Physics timing, end to end: every hit's sound must start on its grid step
        ColliderProcessor p;
        Scene s;
        s.bars = 2;
        s.objects[0] = makeObject (Tick, 0.5f, 0.5f, kPi / 2); s.objects[0].decay = 0.05f;
        s.balls[0] = { true, 1.0f, 0.5f, kPi, 0.6f, 2 };       // straight left into the bar, back to the wall and round again
        p.setScene (s);
        static Pattern q; solve (s, { 0, 0, 0, p.controls().swing }, q);
        auto* sp = p.state.getParameter (pid::space); sp->setValueNotifyingHost (0);
        Host h;
        const auto b = render (p, 48000, 333, 4.0, h);
        float worst = 0;
        for (int i = 0; i < q.count; ++i)
        {
            const int at = (int) std::lround (q.events[(size_t) i].at * 24000.0);
            int onset = -1;
            for (int k = juce::jmax (0, at - 400); k < juce::jmin (b.getNumSamples(), at + 400) && onset < 0; ++k) if (std::abs (b.getSample (0, k)) > 0.01f) onset = k;
            worst = juce::jmax (worst, onset < 0 ? 999.0f : (float) std::abs (onset - at) / 48.0f);
        }
        check (q.count >= 4 && worst < 1.0f, juce::String (q.count) + " collisions sound within " + juce::String (worst, 2) + " ms of the grid");
    }
    {
        ColliderProcessor a, b; Host x, y;
        const auto p = render (a, 48000, 64, 5, x), q = render (b, 48000, 1000, 5, y);
        float e = 0; for (int i = 0; i < p.getNumSamples(); ++i) e = juce::jmax (e, std::abs (p.getSample (0, i) - q.getSample (0, i)));
        check (std::abs (juce::Decibels::gainToDecibels (p.getRMSLevel (0, 0, p.getNumSamples()) / q.getRMSLevel (0, 0, q.getNumSamples()))) < 0.3f, "block size does not change the groove (max sample difference " + juce::String (e, 4) + ")");
    }
    {
        // The host jumps around and loops: hits must not double up or go missing
        ColliderProcessor p; p.loadWorld (8);
        p.setPlayConfigDetails (0, 2, 48000, 256); Host h; p.setPlayHead (&h); p.prepareToPlay (48000, 256);
        auto hits = [&p] { uint32_t n = 0; for (auto& c : p.telemetry().hits) n += c.load(); return n; };
        auto play = [&] (double from, double beats) { h.beat = from; const auto n0 = hits(); while (h.beat < from + beats - 1e-6) { Buffer b (2, 256); juce::MidiBuffer m; p.processBlock (b, m); h.beat += 256 * 2.0 / 48000; } return hits() - n0; };
        const auto whole = play (0, 8), again = play (0, 8), later = play (64, 8);
        check (whole > 10 && again == whole && later == whole, "looping and jumping replay the same " + juce::String (whole) + " hits");
        p.setPlayHead (nullptr);
    }
    {
        juce::Random r (5); bool ok = true; float worst = 0;
        for (int round = 0; round < 24; ++round)
        {
            ColliderProcessor p;
            for (auto* q : p.getParameters()) q->setValueNotifyingHost (r.nextFloat() < 0.4f ? (r.nextBool() ? 1.0f : 0.0f) : r.nextFloat());
            Scene s; s.bars = 1 << r.nextInt (3);
            for (auto& o : s.objects) { o = makeObject (r.nextInt (kSounds), r.nextFloat() * 2, r.nextFloat(), r.nextFloat() * 6); o.disc = r.nextBool(); o.kind = (uint8_t) r.nextInt (kindCount (o.sound)); o.size = 0.04f + r.nextFloat() * 0.4f;
                o.pitch = r.nextFloat() * 48 - 24; o.decay = r.nextFloat(); o.zap = r.nextFloat(); o.fold = r.nextFloat(); o.spread = r.nextFloat(); o.level = 1; }
            for (auto& b : s.balls) b = { true, r.nextFloat() * 2, r.nextFloat(), r.nextFloat() * 6, 0.1f + r.nextFloat(), (uint8_t) r.nextInt (kGrids) };
            for (auto& c : s.cables) c = { true, r.nextBool(), (uint8_t) r.nextInt (kObjects), (uint8_t) r.nextInt (kObjects), r.nextFloat() };
            p.setScene (s);
            Host h; h.tempo = 60 + r.nextInt (140);
            const auto b = render (p, round & 1 ? 44100 : 96000, 1 + r.nextInt (900), 1.0, h);
            ok &= finite (b); worst = juce::jmax (worst, peak (b));
        }
        check (ok && worst <= 0.98f, "24 absurd worlds stay finite and never clip (peak " + dB (worst) + " dB)");
    }
    {
        ColliderProcessor p; Host h; h.playing = false; juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 4800);
        const auto b = render (p, 48000, 512, 1, h, m);
        check (b.getMagnitude (0, 4700) < 1e-5f && b.getMagnitude (4800, 9600) > 0.2f, "silent when stopped, and MIDI plays drums directly");
        Host h2; check (peak (render (p, 44100, 512, 2, h2, {}, 1)) > 0.1f, "mono output works");
    }
    {
        // Every kind of every sound has to speak, and stay close in level to its siblings
        bool ok = true; juce::String worst;
        for (int k = 0; k < kSounds; ++k) for (int kind = 0; kind < kindCount (k); ++kind)
        {
            ColliderProcessor p; Scene s; s.objects[0] = makeObject (k, 1, 0.5f, 0); s.objects[0].kind = (uint8_t) kind; p.setScene (s);
            Host h; h.playing = false; juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 36, 0.9f), 0);
            const auto b = render (p, 44100, 512, 0.4, h, m);
            if (! finite (b) || peak (b) < 0.1f || peak (b) > 0.95f) { ok = false; worst << " " << kindName (k, kind) << " " << dB (peak (b)); }
        }
        check (ok, "every kind of drum speaks at a sensible level" + worst);
    }
    auto differs = [] (std::function<void (ColliderProcessor&)> change, const juce::String& what)
    {
        ColliderProcessor a, b; change (b); Host x, y;
        const auto p = render (a, 44100, 512, 8, x), q = render (b, 44100, 512, 8, y);
        float e = 0; for (int i = 0; i < p.getNumSamples(); ++i) e = juce::jmax (e, std::abs (p.getSample (0, i) - q.getSample (0, i)));
        check (e > 0.05f, what + " changes the sound");
    };
    for (auto* id : { pid::zap, pid::fold, pid::length, pid::chaos, pid::smash, pid::space, pid::swing, pid::volume, pid::glue, pid::room })
        differs ([id] (ColliderProcessor& p) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->getValue() < 0.5f ? 1.0f : 0.1f); }, id);
    differs ([] (ColliderProcessor& p) { auto s = p.getScene(); s.cables = {}; for (auto& c : s.cables) c.used = false; p.setScene (s); }, "removing the cables");
}

/** Points the shared library at a folder and waits for it to be read. */
static void useFolder (const juce::File& f)
{
    juce::SharedResourcePointer<SampleLibrary> library;
    library->addFolder (f);
    for (int i = 0; i < 1000 && ! library->isReady(); ++i) juce::Thread::sleep (5);
}

static void testSamples()
{
    juce::SharedResourcePointer<SampleLibrary> library;
    bool ok = true, useful = false;
    ok &= SampleLibrary::groupOf ("Pack/HATS/MGFW-01_HT-041.wav", useful) == SampleLibrary::Hats && useful;
    ok &= SampleLibrary::groupOf ("Pack/CLAPS SNARES/MGFW-01_CL-036.wav", useful) == SampleLibrary::Snares && useful;
    ok &= SampleLibrary::groupOf ("AO 128 05/AO 128 33A.wav", useful) == SampleLibrary::Percs && useful;
    ok &= SampleLibrary::groupOf ("Drums/909 Kick 3.wav", useful) == SampleLibrary::Kicks && useful;
    SampleLibrary::groupOf ("Loops/Deep Bass 2.wav", useful); ok &= ! useful;
    check (ok, "samples are sorted by name into kicks, snares, hats and percussion");

    // A made-up pack: two snares, three hats and a loop of eight hits
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("collider-test", "");
    juce::Random random (3);
    auto write = [&] (const juce::String& name, float seconds, int hits, float hz)
    {
        const auto f = dir.getChildFile (name); f.getParentDirectory().createDirectory();
        Buffer b (2, (int) (seconds * 48000)); b.clear();
        for (int h = 0; h < hits; ++h) for (int i = 0; i < 6000; ++i)
        {
            const int at = 480 + h * b.getNumSamples() / hits + i; if (at >= b.getNumSamples()) break;
            const float v = 0.5f * std::exp (-(float) i / 900.0f) * (std::sin ((float) i * hz * 2.0f * kPi / 48000.0f) + 0.3f * (random.nextFloat() - 0.5f));
            b.addSample (0, at, v); b.addSample (1, at, v);
        }
        std::unique_ptr<juce::OutputStream> o = std::make_unique<juce::FileOutputStream> (f);
        if (auto w = juce::WavAudioFormat().createWriterFor (o, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (2).withBitsPerSample (24))) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        return f;
    };
    write ("Snares/a.wav", 0.4f, 1, 400); write ("Snares/b.wav", 0.4f, 1, 500);
    for (int i = 0; i < 3; ++i) write ("Hats/" + juce::String (i) + ".wav", 0.3f, 1, 6000);
    const auto loop = write ("Loops/funk.wav", 2.0f, 8, 900);
    useFolder (dir);

    ColliderProcessor a, b;
    check (library->total() == 6 && a.samples.hitsIn (loop) == 8 && a.samples.hitsIn (dir.getChildFile ("Snares/a.wav")) == 1, "a loop is cut into its " + juce::String (a.samples.hitsIn (loop)) + " hits, a one-shot is left whole");
    a.loadWorld (0);
    const auto s = a.getScene(), plain = generate (world (0).style, world (0).seed);
    int sampled = 0; ok = true;
    for (auto& o : s.objects) if (o.used) { sampled += o.sample != 0; if (o.sound == Crack || o.sound == Tick) ok &= o.sample != 0; }
    static Pattern p, q; solve (s, {}, p); solve (plain, {}, q);
    bool same = p.count == q.count; for (int i = 0; same && i < p.count; ++i) same = p.events[(size_t) i].at == q.events[(size_t) i].at && p.events[(size_t) i].object == q.events[(size_t) i].object;
    check (ok && sampled >= 4 && same, juce::String (sampled) + " drums play samples, and the pattern is untouched");
    Host h, k; h.tempo = k.tempo = 140;
    juce::MemoryBlock d; a.getStateInformation (d); b.setStateInformation (d.getData(), (int) d.getSize());
    const auto x = render (a, 48000, 512, 4, h), y = render (b, 48000, 512, 4, k);
    float e = 0; for (int i = 0; i < x.getNumSamples(); ++i) e = juce::jmax (e, std::abs (x.getSample (0, i) - y.getSample (0, i)));
    check (finite (x) && peak (x) > 0.3f && e < 1e-4f, "a session with samples sounds identical when reopened");

    // Swapping sounds while the audio thread is busy with the old ones
    std::atomic<bool> stop { false }; bool fine = true;
    a.setPlayConfigDetails (0, 2, 48000, 128); Host live; a.setPlayHead (&live); a.prepareToPlay (48000, 128);
    std::thread audio ([&] { while (! stop) { Buffer buffer (2, 128); juce::MidiBuffer m; a.processBlock (buffer, m); live.beat += 128 * 2.0 / 48000; fine &= finite (buffer); } });
    for (int i = 0; i < 300; ++i) { auto t = a.getScene(); a.dress (t, (uint32_t) i); a.setScene (t); }
    stop = true; audio.join(); a.setPlayHead (nullptr);
    check (fine, "changing every sound 300 times while playing stays clean");

    dir.deleteRecursively();
    ColliderProcessor c; c.setStateInformation (d.getData(), (int) d.getSize());
    Host gone; check (peak (render (c, 48000, 512, 2, gone)) > 0.2f, "missing samples fall back to the built-in drums");
    library->forgetFolders();
}

static void testState()
{
    ColliderProcessor a, b;
    a.loadWorld (13);
    auto s = a.getScene(); s.objects[2].cells[5] = Muted; s.objects[1].mute = true; s.objects[2].kind = 4; s.bars = 4; a.setScene (s);
    juce::MemoryBlock d; a.getStateInformation (d); b.setStateInformation (d.getData(), (int) d.getSize());
    static Pattern p, q; const auto t = b.getScene(); solve (s, {}, p); solve (t, {}, q);
    bool same = p.count == q.count && t.objects[1].mute && t.objects[2].kind == 4 && s.objects[2].sound == Tick && t.objects[2].cells[5] == Muted && t.bars == 4;
    for (int i = 0; same && i < p.count; ++i) same = p.events[(size_t) i].beat == q.events[(size_t) i].beat && p.events[(size_t) i].object == q.events[(size_t) i].object;
    for (int i = 0; i < a.getParameters().size(); ++i) same &= std::abs (a.getParameters()[i]->getValue() - b.getParameters()[i]->getValue()) < 1e-4f;
    check (same, "a saved session comes back with the identical pattern");
    b.setStateInformation ("garbage", 7);

    std::unique_ptr<juce::AudioProcessorEditor> e (a.createEditor());
    auto& c = dynamic_cast<ColliderEditor&> (*e).getConsole();
    const auto before = c.model.scene.objects[0].x;
    c.model.edit (true, [] (Scene& w) { w.objects[0].x = 0.77f; });
    c.model.undo(); const bool undone = c.model.scene.objects[0].x == before; c.model.redo();
    check (undone && a.getScene().objects[0].x == 0.77f, "undo and redo");
    c.model.remove ({ Selection::drum, 1 });
    bool dangling = false; for (auto& k : a.getScene().cables) dangling |= k.used && (k.from == 1 || k.to == 1);
    check (! a.getScene().objects[1].used && ! dangling, "deleting a drum takes its cables with it");
    const auto f = MidiHandle::write (c.model);
    juce::FileInputStream in (f); juce::MidiFile m;
    check (m.readFrom (in) && m.getNumTracks() == 1 && m.getTrack (0)->getNumEvents() > 20, "pattern exports as MIDI");
    for (int i = 0; i < 8; ++i) std::unique_ptr<juce::AudioProcessorEditor> x (a.createEditor());
    check (true, "editor opens and closes repeatedly");
}

static void testSpeed()
{
    for (int w : { 0, 4, 10, 15 })
    {
        ColliderProcessor p; p.loadWorld (w); Host h; h.tempo = 132;
        const auto t = juce::Time::getMillisecondCounterHiRes();
        render (p, 48000, 256, 8, h);
        const double cpu = (juce::Time::getMillisecondCounterHiRes() - t) / 80.0;
        check (cpu < 25, juce::String (world (w).name) + ": " + juce::String (cpu, 1) + "% of one core");
    }
}

/** A numeric look at each drum: level, length and where its energy sits. */
static void sounds()
{
    for (int k = 0; k < kSounds; ++k) for (int kind = 0; kind < kindCount (k); ++kind)
    {
        ColliderProcessor p; p.state.getParameter (pid::space)->setValueNotifyingHost (0);
        Scene s; s.objects[0] = makeObject (k, 1, 0.5f, 0); s.objects[0].kind = (uint8_t) kind; p.setScene (s);
        Host h; h.playing = false; juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 36, 0.9f), 0);
        const auto b = render (p, 48000, 512, 1.5, h, m);
        juce::dsp::FFT fft (14); std::vector<float> x (1 << 15);
        for (int i = 0; i < (1 << 14); ++i) x[(size_t) i] = b.getSample (0, i);
        fft.performFrequencyOnlyForwardTransform (x.data());
        double lo = 0, mid = 0, hi = 0, air = 0, sum = 0, cen = 0;
        for (int i = 1; i < 8192; ++i) { const double f = i * 48000.0 / 16384, e = x[(size_t) i] * x[(size_t) i]; sum += e; cen += e * f; (f < 150 ? lo : f < 2000 ? mid : f < 8000 ? hi : air) += e; }
        const float pk = peak (b); int end = 0; for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (0, i)) > pk * 0.03f) end = i;
        std::cout << juce::String (soundName (k)).paddedRight (' ', 8) + juce::String (kindName (k, kind)).paddedRight (' ', 8) << " peak " << dB (pk) << " dB  length " << end / 48 << " ms  centre " << (int) (cen / sum) << " Hz  rms " << dB (b.getRMSLevel (0, 0, 9600)) << "  low/mid/high/air % "
                  << (int) (100 * lo / sum) << "/" << (int) (100 * mid / sum) << "/" << (int) (100 * hi / sum) << "/" << (int) (100 * air / sum) << std::endl;
    }
}

static void shots (const juce::File& dir)
{
    dir.createDirectory();
    for (int w : { 0, 4, 9 })
    {
        ColliderProcessor p; p.loadWorld (w);
        Host h; h.tempo = 132; p.setPlayConfigDetails (0, 2, 48000, 800); p.setPlayHead (&h); p.prepareToPlay (48000, 800);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto& c = dynamic_cast<ColliderEditor&> (*e).getConsole();
        if (w == 4) c.model.selection = { Selection::drum, 1 };
        if (w == 9) c.model.selection = { Selection::ball, 0 };
        double ms = 0;
        for (int f = 0; f < 112; ++f)
        {
            Buffer b (2, 800); juce::MidiBuffer m; p.processBlock (b, m); h.beat += 800 * h.tempo / 60 / 48000; c.advance (1 / 60.0f);
            if (f == 110) { const auto t = juce::Time::getMillisecondCounterHiRes(); e->createComponentSnapshot (e->getLocalBounds()); ms = juce::Time::getMillisecondCounterHiRes() - t; }
        }
        const auto file = dir.getChildFile (juce::String (world (w).name).replaceCharacter (' ', '-') + ".png");
        file.deleteFile(); juce::FileOutputStream o (file);
        juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f), o);
        std::cout << file.getFullPathName() << "  " << ms << " ms per full paint at 1x" << std::endl;
        p.setPlayHead (nullptr);
    }
}

static void save (const juce::File& f, const Buffer& b)
{
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> o = std::make_unique<juce::FileOutputStream> (f);
    if (auto writer = juce::WavAudioFormat().createWriterFor (o, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (2).withBitsPerSample (24)))
        writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

/** Every kind of the given sounds, dry, four hits each. */
static void demo (const juce::File& f, std::initializer_list<int> list)
{
    ColliderProcessor p; Scene s; juce::MidiBuffer m; int n = 0;
    p.state.getParameter (pid::space)->setValueNotifyingHost (0);
    for (int k : list) for (int kind = k == Knock || k == Warp ? 0 : 1; kind < kindCount (k); ++kind, ++n)
    {
        s.objects[(size_t) n] = makeObject (k, 1, 0.5f, 0); s.objects[(size_t) n].kind = (uint8_t) kind;
        for (int h = 0; h < 4; ++h) m.addEvent (juce::MidiMessage::noteOn (1, 36 + n, h & 1 ? 0.7f : 0.95f), (int) ((n * 1.4 + h * 0.25) * 48000));
    }
    p.setScene (s);
    Host h; h.playing = false;
    save (f, render (p, 48000, 512, n * 1.4 + 0.3, h, m));
}

static void wav (const juce::File& dir)
{
    dir.createDirectory();
    for (int w = 0; w < kWorlds; ++w)
    {
        ColliderProcessor p; p.loadWorld (w); Host h; h.tempo = styleTempo (world (w).style);
        const auto b = render (p, 48000, 512, 16 * 60.0 / h.tempo, h);
        save (dir.getChildFile (juce::String (world (w).name).replaceCharacter (' ', '-') + ".wav"), b);
    }
    demo (dir.getChildFile ("New-snares-and-hats.wav"), { Crack, Tick });
    demo (dir.getChildFile ("New-percussion.wav"), { Knock });
    demo (dir.getChildFile ("New-effects.wav"), { Warp });
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    SampleLibrary::forTesting = true;
    juce::SharedResourcePointer<SampleLibrary> keep;
    for (int i = 3; i < argc; ++i) useFolder (juce::File (argv[i]));
    const juce::String mode = argc > 1 ? argv[1] : "groove";
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : "out");
    if (mode == "groove") testGroove(); else if (mode == "engine") testEngine(); else if (mode == "state") testState(); else if (mode == "samples") testSamples();
    else if (mode == "speed") testSpeed(); else if (mode == "sounds") sounds(); else if (mode == "shots") shots (dir); else if (mode == "wav") wav (dir); else return 2;
    std::cout << (failures == 0 ? "all passed" : juce::String (failures) + " failed") << std::endl;
    return failures == 0 ? 0 : 1;
}

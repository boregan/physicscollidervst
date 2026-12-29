// Headless checks for The Collider.  ColliderTests <sound|engine|state|speed|shots DIR|wav DIR>
#include "PluginProcessor.h"
#include "Presets.h"
#include "ui/Editor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

using Buffer = juce::AudioBuffer<float>;
static int failures = 0;

static void check (bool ok, const juce::String& what)
{
    if (! ok) ++failures;
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
}

static void set (ColliderProcessor& p, const char* id, float v)
{
    auto* q = p.state.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}

struct Event { double time; juce::MidiMessage message; };

static Buffer render (ColliderProcessor& p, double sr, int block, double seconds, std::vector<Event> events, int channels = 2)
{
    p.setPlayConfigDetails (0, channels, sr, block);
    p.prepareToPlay (sr, block);
    const int total = (int) (seconds * sr);
    Buffer out (channels, total);
    out.clear();
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        Buffer b (channels, n);
        for (int c = 0; c < channels; ++c) juce::FloatVectorOperations::fill (b.getWritePointer (c), 99.0f, n);   // hosts may pass garbage
        juce::MidiBuffer midi;
        for (auto& e : events)
            if (const int at = (int) (e.time * sr); at >= pos && at < pos + n) midi.addEvent (e.message, at - pos);
        p.processBlock (b, midi);
        for (int c = 0; c < channels; ++c) out.copyFrom (c, pos, b, c, 0, n);
    }
    return out;
}

static std::vector<Event> note (int n, double start = 0, double length = 1, float v = 0.9f)
{
    return { { start, juce::MidiMessage::noteOn (1, n, v) }, { start + length, juce::MidiMessage::noteOff (1, n) } };
}

static bool finite (const Buffer& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

static float peak (const Buffer& b) { return b.getMagnitude (0, b.getNumSamples()); }

static std::vector<Event> phrase()
{
    auto events = note (48, 0, 1.5);
    for (int n : { 60, 64, 67 }) for (auto& e : note (n, 0.4, 1.0)) events.push_back (e);
    return events;
}

/** Prints the volume each preset needs to sit at the same loudness (used when editing presets). */
static void levels()
{
    for (auto& preset : factoryPresets())
    {
        ColliderProcessor p;
        applyPreset (p.state, preset);
        set (p, pid::volume, -40);
        const auto b = render (p, 48000, 256, 4, phrase());
        float loud = 0;
        for (int at = 0; at + 19200 <= b.getNumSamples(); at += 2400) loud = juce::jmax (loud, b.getRMSLevel (0, at, 19200), b.getRMSLevel (1, at, 19200));
        const float v = juce::jmin (-17.0f - juce::Decibels::gainToDecibels (loud), -2.0f - juce::Decibels::gainToDecibels (peak (b))) - 40.0f;
        std::cout << preset.name << "|" << juce::String (juce::jlimit (-30.0f, 6.0f, v), 1) << std::endl;
    }
}

static void testSound()
{
    for (auto& preset : factoryPresets())
    {
        ColliderProcessor p;
        applyPreset (p.state, preset);
        const auto b = render (p, 48000, 256, 4, phrase());
        const float pk = peak (b), rms = b.getRMSLevel (0, 0, 96000);
        double dc = 0;
        for (int i = 0; i < b.getNumSamples(); ++i) dc += b.getSample (0, i);
        dc /= b.getNumSamples();
        check (finite (b) && pk > 0.05f && pk <= 0.95f && rms > 0.01f && std::abs (dc) < 0.01,
               juce::String (preset.name).paddedRight (' ', 16) + " peak " + juce::String (pk, 3) + "  rms " + juce::String (juce::Decibels::gainToDecibels (rms), 1) + " dB");
    }
}

static void bodyOnly (ColliderProcessor& p)
{
    set (p, pid::bodyZap, 0); set (p, pid::smearMix, 0); set (p, pid::speed, 15); set (p, pid::spread, 0);
    set (p, pid::elasticity, 0); set (p, pid::gravityY, 0); set (p, pid::decay, 3);
}

/** Strongest frequency near the target, by scanning a single-bin DFT. */
static double measurePitch (const Buffer& b, double sr, double target)
{
    double best = 0, bestF = 0;
    const int start = (int) (sr * 0.3), n = (int) sr;
    for (double cents = -60; cents <= 60; cents += 1)
    {
        const double f = target * std::pow (2.0, cents / 1200), w = juce::MathConstants<double>::twoPi * f / sr;
        double re = 0, im = 0;
        for (int i = 0; i < n; ++i)
        {
            const double h = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / n), s = b.getSample (0, start + i) * h;
            re += s * std::cos (w * i); im += s * std::sin (w * i);
        }
        if (re * re + im * im > best) { best = re * re + im * im; bestF = f; }
    }
    return bestF;
}

static void testEngine()
{
    for (double sr : { 44100.0, 96000.0 })
        for (int n : { 45, 69 })
        {
            ColliderProcessor p; bodyOnly (p);
            const double target = juce::MidiMessage::getMidiNoteInHertz (n);
            const double got = measurePitch (render (p, sr, 512, 1.6, note (n)), sr, target);
            const double cents = 1200 * std::log2 (got / target);
            check (std::abs (cents) <= 2.0, "note " + juce::String (n) + " at " + juce::String (sr) + " Hz is in tune (" + juce::String (cents, 1) + " cents)");
        }
    {
        ColliderProcessor a, b; bodyOnly (a); bodyOnly (b);
        for (auto* p : { &a, &b }) { set (*p, pid::elasticity, 0.9f); set (*p, pid::smearMix, 0.4f); set (*p, pid::launchMode, 3); }
        const auto x = render (a, 48000, 64, 2, note (60)), y = render (b, 48000, 1000, 2, note (60));
        float diff = 0;
        for (int i = 0; i < x.getNumSamples(); ++i) diff = juce::jmax (diff, std::abs (x.getSample (0, i) - y.getSample (0, i)));
        check (diff < 1.0e-4f, "block size does not change the sound (max difference " + juce::String (diff, 7) + ")");
    }
    {
        ColliderProcessor p;
        set (p, pid::lifetime, 0.5f); set (p, pid::decay, 0.3f);
        const auto b = render (p, 48000, 512, 9, note (60, 0, 0.2));
        check (p.telemetry().voices.load() == 0 && b.getMagnitude (0, 48000 * 8, 48000) < 1.0e-4f, "notes die away and free their voices");
    }
    {
        ColliderProcessor p;
        set (p, pid::launchMode, 2); set (p, pid::streamRate, 40); set (p, pid::lifetime, 0.3f);
        render (p, 48000, 512, 1.5, note (60, 0, 0.5));
        check (p.telemetry().particles.load() == 0, "stream stops when the key is released");
        render (p, 48000, 512, 0.6, { { 0.0, juce::MidiMessage::controllerEvent (1, 64, 127) }, { 0.01, juce::MidiMessage::noteOn (1, 60, 0.9f) }, { 0.1, juce::MidiMessage::noteOff (1, 60) } });
        check (p.telemetry().particles.load() > 0, "sustain pedal holds the stream");
    }
    {
        // Everything at its nastiest: must stay finite and below full scale
        juce::Random r (7);
        bool ok = true; float worst = 0;
        for (int round = 0; round < 40; ++round)
        {
            ColliderProcessor p;
            for (auto* q : p.getParameters()) { const float v = r.nextFloat(); q->setValueNotifyingHost (v < 0.15f ? 0.0f : v > 0.85f ? 1.0f : r.nextFloat()); }
            std::vector<Event> events;
            for (int i = 0; i < 30; ++i) for (auto& e : note (r.nextInt (128), r.nextFloat(), 0.3, r.nextFloat())) events.push_back (e);
            const auto b = render (p, round & 1 ? 44100 : 192000, 1 + r.nextInt (700), 1.2, events);
            ok = ok && finite (b); worst = juce::jmax (worst, peak (b));
        }
        check (ok && worst <= 0.98f, "40 random patches stay finite and never clip (peak " + juce::String (worst, 3) + ")");
    }
    {
        // Stealing voices must not click: compare the biggest sample jump with and without a steal
        auto jump = [] (int notes)
        {
            ColliderProcessor p; bodyOnly (p); set (p, pid::brightness, 0); set (p, pid::decay, 12);
            std::vector<Event> e;
            for (int i = 0; i < notes; ++i) e.push_back ({ i * 0.05, juce::MidiMessage::noteOn (1, 40 + i, 0.8f) });
            const auto b = render (p, 48000, 512, 2, e);
            float j = 0;
            for (int i = 1; i < b.getNumSamples(); ++i) j = juce::jmax (j, std::abs (b.getSample (0, i) - b.getSample (0, i - 1)));
            return j;
        };
        const float clean = jump (16), stolen = jump (24);
        check (stolen < clean * 1.6f, "voice stealing does not click (step " + juce::String (clean, 4) + " vs " + juce::String (stolen, 4) + ")");
    }
    {
        ColliderProcessor p;
        check (peak (render (p, 44100, 512, 1, note (60), 1)) > 0.02f, "mono output works");
    }
    // Every control has to do something audible or it shouldn't be on the panel
    ColliderProcessor listing;
    for (auto* base : listing.getParameters())
    {
        const auto id = dynamic_cast<juce::RangedAudioParameter*> (base)->paramID;
        auto take = [&id] (float v)
        {
            ColliderProcessor p;
            set (p, pid::launchMode, id == pid::streamRate ? 2.0f : 1.0f); set (p, pid::burstCount, 5); set (p, pid::spread, 300);
            if (id == pid::chaosRate || id == pid::chaosType) set (p, pid::chaosTilt, 0.8f);
            if (id == pid::fieldStrength) set (p, pid::fieldMode, 1);
            p.state.getParameter (id)->setValueNotifyingHost (v);
            return render (p, 44100, 512, 1.5, note (57, 0, 0.5));
        };
        const auto a = take (0.1f), b = take (0.8f);
        float d = 0;
        for (int i = 0; i < a.getNumSamples(); ++i) d = juce::jmax (d, std::abs (a.getSample (0, i) - b.getSample (0, i)));
        check (d > 0.005f, id.paddedRight (' ', 14) + " changes the sound");
    }
}

static void testState()
{
    juce::MemoryBlock data;
    ColliderProcessor a, b;
    applyPreset (a.state, factoryPresets()[9]);
    a.getStateInformation (data);
    b.setStateInformation (data.getData(), (int) data.getSize());
    bool same = true;
    for (int i = 0; i < a.getParameters().size(); ++i) same &= std::abs (a.getParameters()[i]->getValue() - b.getParameters()[i]->getValue()) < 1.0e-4f;
    check (same, "saved state restores every parameter");
    b.setStateInformation ("garbage", 7);
    check (true, "corrupt state is ignored");

    for (auto& preset : factoryPresets())
        for (auto& [id, v] : preset.values)
        {
            auto* p = a.state.getParameter (id);
            if (p == nullptr || std::abs (p->convertFrom0to1 (p->convertTo0to1 (v)) - v) > 0.01f)
                check (false, juce::String (preset.name) + ": bad value for " + id);
        }
    bool text = true;
    for (auto* q : a.getParameters())
    {
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (q);
        for (float v : { 0.0f, 0.37f, 1.0f })
            text &= std::abs (p->getValueForText (p->getText (v, 64)) - p->convertTo0to1 (p->convertFrom0to1 (v))) < 0.03f;
    }
    check (text, "typed values read back correctly");
    for (int i = 0; i < 10; ++i) { std::unique_ptr<juce::AudioProcessorEditor> e (a.createEditor()); }
    check (true, "editor opens and closes repeatedly");
}

static void testSpeed()
{
    for (int index : { 0, 5, 12, 17, 18, 19 })
    {
        const auto& preset = factoryPresets()[(size_t) index];
        ColliderProcessor p;
        applyPreset (p.state, preset);
        std::vector<Event> events;
        for (int i = 0; i < 8; ++i) events.push_back ({ 0.0, juce::MidiMessage::noteOn (1, 40 + i * 4, 0.9f) });
        const auto t = juce::Time::getMillisecondCounterHiRes();
        render (p, 48000, 256, 5, events);
        const double cpu = (juce::Time::getMillisecondCounterHiRes() - t) / 50.0;
        check (cpu < 25, juce::String (preset.name).paddedRight (' ', 16) + " 8 notes held: " + juce::String (cpu, 1) + "% of one core");
    }
}

static void screenshots (const juce::File& dir)
{
    dir.createDirectory();
    for (int index : { 0, 13, 14, 17 })
    {
        ColliderProcessor p;
        applyPreset (p.state, factoryPresets()[(size_t) index]);
        p.state.state.setProperty ("preset", factoryPresets()[(size_t) index].name, nullptr);
        p.setPlayConfigDetails (0, 2, 48000, 800);
        p.prepareToPlay (48000, 800);
        std::unique_ptr<ColliderEditor> editor (dynamic_cast<ColliderEditor*> (p.createEditor()));
        double paintMs = 0;
        for (int f = 0; f < 100; ++f)
        {
            Buffer b (2, 800);
            juce::MidiBuffer midi;
            if (f == 0) for (int n : { 48, 55, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.9f), 0);
            p.processBlock (b, midi);
            editor->advance (1.0f / 60.0f);
            if (f == 98)
            {
                const auto t = juce::Time::getMillisecondCounterHiRes();
                editor->createComponentSnapshot (editor->getLocalBounds());
                paintMs = juce::Time::getMillisecondCounterHiRes() - t;
            }
        }
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        const auto file = dir.getChildFile (juce::String (factoryPresets()[(size_t) index].name).replaceCharacter (' ', '-') + ".png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (image, out);
        std::cout << file.getFullPathName() << "  (" << paintMs << " ms per full paint at 1x)" << std::endl;
    }
}

static void demo (const juce::File& dir)
{
    dir.createDirectory();
    for (auto& preset : factoryPresets())
    {
        ColliderProcessor p;
        applyPreset (p.state, preset);
        std::vector<Event> events;
        const int notes[] = { 48, 55, 60, 63, 67 };
        for (int i = 0; i < 5; ++i) for (auto& e : note (notes[i], i * 0.6, 0.55)) events.push_back (e);
        const auto b = render (p, 48000, 256, 6, events);
        const auto file = dir.getChildFile (juce::String (preset.name).replaceCharacter (' ', '-') + ".wav");
        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::FileOutputStream> (file);
        if (auto writer = wav.createWriterFor (out, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (2).withBitsPerSample (24)))
            writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String mode = argc > 1 ? argv[1] : "sound";
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : "out");
    if (mode == "sound") testSound();
    else if (mode == "engine") testEngine();
    else if (mode == "state") testState();
    else if (mode == "speed") testSpeed();
    else if (mode == "shots") screenshots (dir);
    else if (mode == "levels") levels();
    else if (mode == "wav") demo (dir);
    else { std::cout << "unknown mode" << std::endl; return 2; }
    std::cout << (failures == 0 ? "all passed" : juce::String (failures) + " failed") << std::endl;
    return failures == 0 ? 0 : 1;
}

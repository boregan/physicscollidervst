#include "Samples.h"

using namespace juce;
using namespace collider;

static const char* wildcard = "*.wav;*.aif;*.aiff;*.flac;*.mp3";

//==============================================================================
SampleLibrary::SampleLibrary() : Thread ("Collider sample folders")
{
    if (forTesting) return;
    folders.addLines (settings().loadFileAsString());
    folders.removeEmptyStrings();
    if (! folders.isEmpty()) rescan();
}

File SampleLibrary::settings() const
{
    auto base = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("The Collider/Sample folders.txt");
}

void SampleLibrary::addFolder (const File& f)
{
    {
        const ScopedLock sl (lock);
        folders.addIfNotAlreadyThere (f.getFullPathName());
        if (! forTesting) { settings().getParentDirectory().createDirectory(); settings().replaceWithText (folders.joinIntoString ("\n")); }
    }
    rescan();
}

void SampleLibrary::forgetFolders()
{
    stopThread (5000);
    const ScopedLock sl (lock);
    folders.clear();
    for (auto& g : files) g.clear();
    if (! forTesting) settings().deleteFile();
    ready = true;
}

void SampleLibrary::rescan()
{
    stopThread (5000);
    ready = false;
    startThread();
}

SampleLibrary::Group SampleLibrary::groupOf (const String& path, bool& useful)
{
    const auto p = path.toUpperCase();
    // The file's own name says more than the folder it is in, so look there first
    StringArray places { p.fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false), p.upToLastOccurrenceOf ("/", false, false) };
    useful = true;
    for (auto& place : places)
    {
        StringArray words;
        words.addTokens (place, " _-./()0123456789", "");
        auto any = [&] (std::initializer_list<const char*> longer, std::initializer_list<const char*> shorter)
        {
            for (auto* s : longer) if (place.contains (s)) return true;
            for (auto* s : shorter) if (words.contains (s)) return true;
            return false;
        };
        if (any ({ "BASS LOOP", "SYNTH", "CHORD", "MELOD", "VOCAL", "VOICE", "PIANO", "STRING", "ACAPELLA", "AMBIEN" }, { "BASS", "SUB", "PAD", "PADS", "LEAD", "VOX", "KEYS", "ARP", "DRONE" })) { useful = false; return Percs; }
        if (any ({ "HIHAT", "HI-HAT", "HI HAT", "CYMBAL" }, { "HAT", "HATS", "HH", "HT", "CH", "OH", "RIDE", "RIDES" })) return Hats;
        if (any ({ "SNARE", "CLAP" }, { "SN", "SD", "CL", "CP", "SNR" })) return Snares;
        if (any ({ "KICK", "BASS DRUM", "BASSDRUM" }, { "KD", "BD", "KK" })) return Kicks;
        if (any ({ "PERC", "CONGA", "BONGO", "SHAKER", "TABLA", "TAMB" }, { "TOM", "TOMS", "RIM", "FX", "PC" })) return Percs;
    }
    return Percs;
}

void SampleLibrary::run()
{
    StringArray roots;
    { const ScopedLock sl (lock); roots = folders; }
    std::array<Array<File>, kGroups> found;
    int count = 0;
    for (auto& r : roots)
        for (const auto& e : RangedDirectoryIterator (File (r), true, wildcard, File::findFiles | File::ignoreHiddenFiles))
        {
            if (threadShouldExit() || ++count > 40000) break;
            const auto f = e.getFile();
            if (e.getFileSize() > 40 * 1024 * 1024) continue;
            bool useful = false;
            const auto g = groupOf (File (r).getFileName() + "/" + f.getRelativePathFrom (File (r)).replaceCharacter ('\\', '/'), useful);
            if (useful) found[(size_t) g].add (f);
        }
    if (threadShouldExit()) return;
    for (auto& g : found) std::sort (g.begin(), g.end(), [] (const File& a, const File& b) { return a.getFullPathName() < b.getFullPathName(); });
    const ScopedLock sl (lock);
    files = std::move (found);
    ready = true;
}

int SampleLibrary::size (Group g) const { const ScopedLock sl (lock); return files[(size_t) g].size(); }
int SampleLibrary::total() const { const ScopedLock sl (lock); int n = 0; for (auto& g : files) n += g.size(); return n; }
File SampleLibrary::pick (Group g, int i) const { const ScopedLock sl (lock); const auto& a = files[(size_t) g]; return a.isEmpty() ? File() : a[((i % a.size()) + a.size()) % a.size()]; }
File SampleLibrary::find (const String& name) const
{
    const ScopedLock sl (lock);
    for (auto& g : files) for (auto& f : g) if (f.getFileName() == name) return f;
    return {};
}

//==============================================================================
uint32_t SampleBank::idOf (const String& reference)
{
    if (reference.isEmpty()) return 0;
    const ScopedLock sl (lock);
    for (size_t i = 0; i < entries.size(); ++i) if (entries[i].reference == reference) return (uint32_t) i + 1;
    entries.push_back ({ reference, {}, false });
    return (uint32_t) entries.size();
}

String SampleBank::referenceOf (uint32_t id) const
{
    const ScopedLock sl (lock);
    return id > 0 && id <= entries.size() ? entries[id - 1].reference : String();
}

String SampleBank::nameOf (uint32_t id) const
{
    const auto r = referenceOf (id);
    const auto slice = r.fromLastOccurrenceOf ("|", false, false).getIntValue();
    const auto name = r.upToLastOccurrenceOf ("|", false, false).replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false);
    return slice > 0 ? name + " #" + String (slice) : name;
}

const SampleBank::Raw* SampleBank::open (const File& f)
{
    for (auto& r : recent) if (r->file == f) return r.get();
    std::unique_ptr<AudioFormatReader> reader (f.existsAsFile() ? formats.createReaderFor (f) : nullptr);
    if (reader == nullptr || reader->sampleRate < 8000 || reader->lengthInSamples < 32) return nullptr;
    const int n = (int) jmin ((int64) (reader->sampleRate * 20.0), reader->lengthInSamples), channels = (int) jlimit (1u, 2u, reader->numChannels);
    AudioBuffer<float> b (channels, n);
    if (! reader->read (&b, 0, n, 0, true, channels > 1)) return nullptr;
    auto raw = std::make_unique<Raw>();
    raw->file = f; raw->rate = (float) reader->sampleRate;
    raw->data.resize ((size_t) n);
    float peak = 0;
    for (int i = 0; i < n; ++i)
    {
        float v = 0;
        for (int c = 0; c < channels; ++c) v += b.getSample (c, i);
        v /= (float) channels;
        if (! std::isfinite (v)) v = 0;
        raw->data[(size_t) i] = v; peak = jmax (peak, std::abs (v));
    }
    if (peak < 1.0e-4f) return nullptr;

    // Find the hits: places where the energy, or the energy up high, jumps well above what came just before
    const int hop = jmax (16, (int) (raw->rate * 0.004f)), frames = n / hop;
    std::vector<float> flux ((size_t) jmax (1, frames), 0.0f);
    float slow = 0, slowHigh = 0, last = 0;
    for (int k = 0; k < frames; ++k)
    {
        float e = 0, h = 0;
        for (int i = k * hop; i < (k + 1) * hop; ++i) { const float v = raw->data[(size_t) i]; e += v * v; h += (v - last) * (v - last); last = v; }
        e = std::sqrt (e / (float) hop) / peak; h = std::sqrt (h / (float) hop) / peak;
        flux[(size_t) k] = jmax (0.0f, e - slow * 1.35f) + jmax (0.0f, h - slowHigh * 1.35f);
        slow = jmax (e, slow * 0.86f); slowHigh = jmax (h, slowHigh * 0.86f);
    }
    const float most = *std::max_element (flux.begin(), flux.end());
    int previous = -1000;
    for (int k = 0; k < frames; ++k)
    {
        if (flux[(size_t) k] < most * 0.16f || k - previous < 16) continue;
        previous = k;
        int at = jmax (0, (k - 1) * hop);
        // Creep up to the attack itself so every slice starts tight
        float top = 0;
        for (int i = at; i < jmin (n, at + hop * 4); ++i) top = jmax (top, std::abs (raw->data[(size_t) i]));
        while (at < jmin (n - 1, (k + 2) * hop) && std::abs (raw->data[(size_t) at]) < top * 0.12f) ++at;
        raw->starts.push_back (jmax (0, at - (int) (raw->rate * 0.0005f)));
    }
    if (raw->starts.empty()) raw->starts.push_back (0);
    if (recent.size() >= 12) recent.erase (recent.begin());
    recent.push_back (std::move (raw));
    return recent.back().get();
}

int SampleBank::hitsIn (const File& f)
{
    const ScopedLock sl (lock);
    const auto* r = open (f);
    // A clap has several attacks too, but they are over quickly. A loop keeps going.
    return r == nullptr ? 0 : r->starts.size() >= 4 && (float) (r->starts.back() - r->starts.front()) > 0.7f * r->rate ? (int) r->starts.size() : 1;
}

SamplePtr SampleBank::get (uint32_t id)
{
    const ScopedLock sl (lock);
    if (id == 0 || id > entries.size()) return {};
    if (entries[id - 1].audio != nullptr) return entries[id - 1].audio;
    if (entries[id - 1].tried && ! library->isReady()) return {};
    entries[id - 1].tried = true;

    const auto reference = entries[id - 1].reference, path = reference.upToLastOccurrenceOf ("|", false, false);
    const int slice = reference.fromLastOccurrenceOf ("|", false, false).getIntValue();
    if (! File::isAbsolutePath (path)) return {};
    const auto* r = open (File (path));
    if (r == nullptr) r = open (library->find (File (path).getFileName()));
    if (r == nullptr) return {};

    const int n = (int) r->data.size();
    int from = r->starts.front(), to = n;
    if (slice > 0)
    {
        const auto i = (size_t) jmin (slice, (int) r->starts.size()) - 1;
        from = r->starts[i];
        if (i + 1 < r->starts.size()) to = r->starts[i + 1] - (int) (r->rate * 0.003f);
    }
    to = jlimit (from + 16, n, jmin (to, from + (int) (r->rate * 4.0f)));
    if (from + 16 > n) return {};
    float peak = 0;
    for (int i = from; i < to; ++i) peak = jmax (peak, std::abs (r->data[(size_t) i]));
    if (peak < 1.0e-4f) return {};
    while (to > from + 64 && std::abs (r->data[(size_t) to - 1]) < peak * 0.002f) --to;

    // Level by the loudest 20 ms as well as the peak, so a dense hat doesn't tower over a spiky one
    const int window = jmin (to - from, (int) (r->rate * 0.02f));
    double sum = 0, loudest = 0;
    for (int i = from; i < to; ++i)
    {
        sum += square ((double) r->data[(size_t) i]);
        if (i - from >= window) sum -= square ((double) r->data[(size_t) (i - window)]);
        loudest = jmax (loudest, sum);
    }
    const float gain = jmin (1.0f / peak, 0.36f / (float) std::sqrt (loudest / window));

    auto s = std::make_shared<Sample>();
    s->rate = r->rate;
    s->data.assign (r->data.begin() + from, r->data.begin() + to);
    for (auto& v : s->data) v *= gain;
    const int fade = jmin ((int) s->data.size() / 4, (int) (r->rate * 0.006f));
    for (int i = 0; i < fade; ++i) s->data[s->data.size() - 1 - (size_t) i] *= (float) i / (float) fade;
    purge();
    entries[id - 1].audio = s;
    return s;
}

/** Frees audio nobody holds any more. The audio thread only ever copies from a holder, so a count of one is final. */
void SampleBank::purge()
{
    int held = 0;
    for (auto& e : entries) held += e.audio != nullptr;
    if (held < 80) return;
    for (auto& e : entries) if (e.audio.use_count() == 1) e.audio.reset();
}

void SampleBank::dress (Scene& s, uint32_t seed)
{
    if (! library->isReady() || library->total() == 0) return;
    Rng rng (seed * 131u + 17u);
    StringArray taken;
    int percs = 0;
    for (auto& o : s.objects)
    {
        if (! o.used) continue;
        o.sample = 0; o.blend = 0;
        const bool perc = o.sound == Knock || o.sound == Warp;
        if (perc && (percs++ % 3) == 2) continue;                     // every third one stays synthetic: that is the ear candy
        if (o.sound != Crack && o.sound != Tick && ! perc) continue;
        const auto group = o.sound == Crack ? SampleLibrary::Snares : o.sound == Tick ? SampleLibrary::Hats : SampleLibrary::Percs;
        if (library->size (group) == 0) continue;
        for (int tries = 0; tries < 10; ++tries)
        {
            const auto f = library->pick (group, rng.below (library->size (group)));
            const int hits = hitsIn (f);
            if (hits == 0) continue;
            const auto reference = f.getFullPathName() + "|" + String (hits > 1 ? 1 + rng.below (hits) : 0);
            if (taken.contains (reference)) continue;
            const auto id = idOf (reference);
            const auto a = get (id);
            if (a == nullptr) continue;
            const float seconds = (float) a->data.size() / a->rate;
            // Crossings say roughly how bright it is. Percussion slices that are really hats, or mostly kick, are left out.
            int crossings = 0;
            for (size_t i = 1; i < a->data.size(); ++i) crossings += (a->data[i] > 0) != (a->data[i - 1] > 0);
            const float bright = (float) crossings / seconds * 0.5f;
            if (tries < 8 && (seconds < 0.045f || seconds > (o.sound == Tick ? 0.6f : 1.0f) || (perc && (bright > 5500.0f || bright < 170.0f)))) continue;
            taken.add (reference);
            o.sample = id;
            o.decay = 0.5f; o.zap = 0.5f; o.fold = 0; o.pitch = 0;
            break;
        }
    }
}

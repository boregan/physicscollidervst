#pragma once
#include "engine/Groove.h"
#include <juce_audio_formats/juce_audio_formats.h>

/** The user's own sample folders, shared by every copy of the plugin. Only names are read here, in the background. */
class SampleLibrary : private juce::Thread
{
public:
    enum Group { Kicks, Snares, Hats, Percs, kGroups };

    SampleLibrary();
    ~SampleLibrary() override { stopThread (5000); }

    void addFolder (const juce::File&);
    void forgetFolders();
    bool isReady() const { return ready.load(); }
    int total() const;
    int size (Group) const;
    juce::File pick (Group, int index) const;
    /** Where a file has got to, if a session came from another place. */
    juce::File find (const juce::String& fileName) const;
    static Group groupOf (const juce::String& pathInsideFolder, bool& useful);

    static inline bool forTesting = false;       // neither reads nor writes the user's settings
private:
    void run() override;
    void rescan();
    juce::File settings() const;
    juce::CriticalSection lock;
    juce::StringArray folders;
    std::array<juce::Array<juce::File>, kGroups> files;
    std::atomic<bool> ready { true };
};

/** Turns references like "/path/loop.wav|3" (the third hit of a loop) into audio, once each. Not for the audio thread. */
class SampleBank
{
public:
    SampleBank() { formats.registerBasicFormats(); }

    uint32_t idOf (const juce::String& reference);           // 0 for an empty one
    juce::String referenceOf (uint32_t id) const;
    juce::String nameOf (uint32_t id) const;
    collider::SamplePtr get (uint32_t id);                   // null if it can't be read
    /** How many separate hits a file holds: 1 for a one-shot. */
    int hitsIn (const juce::File&);

    /** Puts the user's samples on the drums of a freshly made world. */
    void dress (collider::Scene&, uint32_t seed);

    juce::SharedResourcePointer<SampleLibrary> library;

private:
    struct Entry { juce::String reference; collider::SamplePtr audio; bool tried = false; };
    struct Raw { juce::File file; std::vector<float> data; float rate = 0; std::vector<int> starts; };
    const Raw* open (const juce::File&);
    void purge();
    juce::CriticalSection lock;
    juce::AudioFormatManager formats;
    std::vector<Entry> entries;                              // never shrinks, so an id stays good for undo
    std::vector<std::unique_ptr<Raw>> recent;                // whole files, kept briefly because loops are read slice by slice
};

#pragma once

#include <juce_core/juce_core.h>
#include "engine/ChordEngine.h"

namespace khord::presets
{
struct Preset
{
    juce::String name { "Init" };
    Settings settings;
};

struct State
{
    Preset preset;
    juce::String id;
    bool dirty = false;
};

struct Preferences
{
    HistoryOptions history;
    int scale = 100;
    bool suggestions = true;
};

struct Record
{
    juce::String id;
    Preset preset;
};

bool validName(const juce::String&);
bool validId(const juce::String&);
bool sameSettings(const Settings&, const Settings&) noexcept;
juce::String encode(const Preset&);
juce::String encodeState(const State&);
juce::Result decode(const juce::String&, Preset&);
juce::Result decodeState(const void*, int, State&);
juce::Result readPreset(const juce::File&, Preset&);
juce::Result writePreset(const juce::File&, const Preset&);
juce::File userDirectory();
Preferences readPreferences(const juce::File&);
juce::Result writePreferences(const juce::File&, const Preferences&);

class Library
{
public:
    explicit Library(juce::File directory = userDirectory().getChildFile("Presets"));
    std::vector<Record> list() const;
    juce::Result save(const Record&, bool creating);
    juce::Result remove(const juce::String& id);

private:
    juce::File directory;
};
}

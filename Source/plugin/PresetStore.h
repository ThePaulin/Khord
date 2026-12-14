#pragma once

#include <juce_core/juce_core.h>
#include "engine/ChordEngine.h"

#include <functional>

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

struct PerformanceSections
{
    bool harmony = true;
    bool readout = true;
    bool playControls = true;
    bool suggestions = true;
    bool history = false;
    bool keyswitchLabels = true;
};

struct EditorSize
{
    static constexpr int minWidth = 840, minHeight = 680;
    static constexpr int maxWidth = 2200, maxHeight = 1440;
    int width = 1100;
    int height = 700;

    EditorSize constrained() const noexcept
    {
        return {juce::jlimit(minWidth, maxWidth, width), juce::jlimit(minHeight, maxHeight, height)};
    }
};

struct Preferences
{
    HistoryOptions history;
    int scale = 100;
    bool suggestions = true;
    PerformanceSections sections;
    EditorSize editorSize;
    KeyboardMode keyboardMode = KeyboardMode::full;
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
juce::String encodeState(const State&, const juce::var& palette = {});
juce::Result decode(const juce::String&, Preset&);
juce::Result decodeState(const void*, int, State&, juce::var* palette = nullptr);
juce::Result readPreset(const juce::File&, Preset&);
juce::Result writePreset(const juce::File&, const Preset&);
juce::File userDirectory();
Preferences readPreferences(const juce::File&);
juce::Result updatePreferences(const juce::File&, const std::function<void(Preferences&)>&);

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

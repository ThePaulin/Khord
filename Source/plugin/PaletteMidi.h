#pragma once

#include "engine/MelodyPalette.h"
#include "OrchestrationMidi.h"

namespace khord::palette
{
inline constexpr int maxMidiBytes = 1024 * 1024;
inline constexpr int maxStateBytes = (maxMidiBytes + 2) / 3 * 4 + 4096;

struct Source
{
    juce::String name;
    juce::MemoryBlock midi;
    orchestration::Sketch sketch;
    int tonic = 0;
};

struct State
{
    std::shared_ptr<const Source> source;
    Options options;
    bool pageOpen = false;
};

class DragDirectory
{
public:
    ~DragDirectory() { file.deleteRecursively(); }
    const juce::File file = juce::File::createTempFile("khord-palette-drag");
};

juce::Result loadSource(const juce::File&, std::shared_ptr<const Source>&);
juce::var encode(const State&);
juce::Result decode(const juce::var&, State&);
State readWorkspace(const juce::File&);
juce::Result writeWorkspace(const juce::File&, const State&);
bool writeClip(juce::OutputStream&, const Source&, const Clip&, Variation, int tonic);
}

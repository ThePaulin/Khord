#pragma once

#include "engine/MelodyPalette.h"
#include "OrchestrationMidi.h"

namespace khord::palette
{
inline constexpr int maxMidiBytes = 1024 * 1024;
inline constexpr int layerSlots = 12; // Four transforms and four harmonizations with two layers each.
inline constexpr int noteBytes = 10;
inline constexpr int layerStateBytes = ((static_cast<int>(maxEditedNotes) * noteBytes + 2) / 3) * 4;
inline constexpr int maxStateBytes = (maxMidiBytes + 2) / 3 * 4 + layerSlots * layerStateBytes + 8192;
using LayerEdits = std::array<NoteEdit, layerSlots>;
constexpr std::size_t layerSlot(std::size_t card, int layer) { return card < 4 ? card : 4 + (card - 4) * 2 + layer; }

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
    LayerEdits edits;
    preview::Routing routing;
    std::array<int, layerSlots> clipChannels {};
    int channel(std::size_t card, int layer) const
    {
        const auto override = clipChannels[layerSlot(card, layer)];
        return routing.perVoice && override > 0 ? override : routing.channel(static_cast<std::size_t>(layer));
    }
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

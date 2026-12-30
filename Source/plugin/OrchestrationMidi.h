#pragma once

#include "engine/History.h"
#include "engine/Runs.h"
#include "MidiLane.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <optional>

namespace khord::orchestration
{
struct Sketch
{
    int ticksPerQuarter = 480;
    std::vector<Note> notes;
    juce::MidiMessageSequence conductor;
    int endTick = 0;
};

struct ChordPlan
{
    Sketch sketch;
    std::optional<Note> pedal;
};

juce::Result prepareChordPlan(const juce::String& rows, Harmony, int bpm, int pedalPitch, ChordPlan&);
bool writeChordPlan(juce::OutputStream&, const ChordPlan&);
Sketch fromRun(const Run&, int notesPerQuarter);
bool writeRun(juce::OutputStream&, const Sketch&);

class DragExports;
using PartEdits = std::array<NoteEdit, 15>;
std::size_t partSlot(const std::vector<Part>&, std::size_t index);
juce::String partName(const Part&);

// Message-thread state shared by successive editors of one plug-in instance.
struct Session
{
    Sketch sketch;
    std::vector<Part> parts;
    Options options;
    PartEdits edits;
    static constexpr int plannerBankCount = 2 * static_cast<int>(moodNames.size());
    static constexpr int playerBankStart = 3 + plannerBankCount;
    static constexpr int editBanks = playerBankStart + plannerBankCount;
    std::array<PartEdits, editBanks> sectionEdits;
    int generationMode = 0;
    int displayedBank = -1;
    bool generating = false;
    preview::Routing routing;
    preview::Routing playerRouting {true};
    preview::Routing& activeRouting() { return displayedBank >= playerBankStart ? playerRouting : routing; }
    int selected = -1;
    juce::String sourceName, sourceStem, status;
    juce::String chordPlanRows = "Cm 2\nAb 2\nFm 2\nG7 2";
    juce::String chordPlanBpm = "100";
    int chordPlanPedal = -1;
    std::optional<RunOptions> runOptions;
    int runNotesPerQuarter = 4;
    std::shared_ptr<DragExports> dragExports;
    bool statusIsError = false;
    bool pageOpen = false;
    bool plannerCounter = false;
    bool otherCounter = false;
};

juce::Result readSketch(juce::InputStream&, Sketch&);
Sketch fromHistory(const HistorySnapshot&);
std::vector<Note> soundingNotes(const Part&, const NoteEdit& = {});
std::vector<Note> noteIntervals(const std::vector<Note>&);
bool writeScore(juce::OutputStream&, const Sketch&, const std::vector<Part>&, int selectedPart = -1, const PartEdits& edits = {});
}

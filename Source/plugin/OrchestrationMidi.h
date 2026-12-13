#pragma once

#include "engine/History.h"
#include "engine/Orchestration.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace khord::orchestration
{
struct Sketch
{
    int ticksPerQuarter = 480;
    std::vector<Note> notes;
    juce::MidiMessageSequence conductor;
};

class DragExports;

// Message-thread state shared by successive editors of one plug-in instance.
struct Session
{
    Sketch sketch;
    std::vector<Part> parts;
    Options options;
    juce::String sourceName, sourceStem, status;
    std::shared_ptr<DragExports> dragExports;
    bool statusIsError = false;
    bool pageOpen = false;
};

juce::Result readSketch(juce::InputStream&, Sketch&);
Sketch fromHistory(const HistorySnapshot&);
bool writeScore(juce::OutputStream&, const Sketch&, const std::vector<Part>&, int selectedPart = -1);
}

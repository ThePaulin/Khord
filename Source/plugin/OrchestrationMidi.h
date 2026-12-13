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

juce::Result readSketch(juce::InputStream&, Sketch&);
Sketch fromHistory(const HistorySnapshot&);
bool writeScore(juce::OutputStream&, const Sketch&, const std::vector<Part>&, int selectedPart = -1);
}

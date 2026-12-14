#pragma once

#include "Orchestration.h"

namespace khord::palette
{
using orchestration::Note;

enum class Variation { retrograde, inversion, augmented, diminished, heroic, sinister, major, minor };
inline constexpr std::array variations {Variation::retrograde, Variation::inversion, Variation::augmented,
    Variation::diminished, Variation::heroic, Variation::sinister, Variation::major, Variation::minor};
inline constexpr std::array names {"Retrograde", "Inversion", "Augmented", "Diminished",
                                   "Heroic", "Sinister", "Major", "Minor"};

struct Options
{
    int tonic = -1; // Auto resolves the source key signature or estimates the tonic from the notes.
    int chordBeats = 2; // Quarter notes per harmony slot.
    bool centreInversion = false;
};

struct Clip
{
    int ticksPerQuarter;
    std::vector<Note> melody, harmony;
};

int estimateTonic(const std::vector<Note>&, int ticksPerQuarter);
Clip generate(const std::vector<Note>&, int ticksPerQuarter, Variation, Options);
}

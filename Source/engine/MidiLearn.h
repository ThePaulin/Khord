#pragma once

#include "Performance.h"
#include "Suggestions.h"

namespace khord
{
struct Settings;

enum class MidiTarget
{
    harmonyMode, tonic, scale, quality, inversion, spread, smooth, bass, sustain, divisi,
    keyboard, playStyle, interval, gate, velocity, humanTime, humanVelocity, mood, bassRegister,
    outputChannel, progression, ending, length, resetProgression, count
};

struct MidiControl
{
    const char* name;
    int first;
    int last;
};

inline constexpr auto midiTargetCount = static_cast<std::size_t>(MidiTarget::count);
inline constexpr std::array<MidiControl, midiTargetCount> midiControls {{
    {"Harmony mode", 0, static_cast<int>(modeNames.size()) - 1},
    {"Key", 0, static_cast<int>(pitchNames.size()) - 1},
    {"Scale", 0, static_cast<int>(Scale::count) - 1},
    {"Chord quality", 0, static_cast<int>(Quality::count) - 1},
    {"Inversion", 0, 6},
    {"Spread", 0, 1}, {"Voice leading", 0, 1}, {"Auto bass", 0, 1},
    {"Sustain", 0, 1}, {"Divisi", 0, 1}, {"Keyboard", 0, 1},
    {"Play style", 0, static_cast<int>(PerformanceMode::count) - 1},
    {"Step time", 5, 1000}, {"Arp gate", 10, 100}, {"Velocity", 1, 150},
    {"Timing variation", 0, 50}, {"Velocity variation", 0, 30},
    {"Mood", 0, static_cast<int>(Mood::count) - 1},
    {"Bass register", 0, 9}, {"MIDI output", 1, 16},
    {"Progression", 0, 1}, {"Ending", 0, static_cast<int>(Cadence::count) - 1},
    {"Chords", 1, Progression::maxLength}, {"Reset count", 0, 0}
}};

enum class MidiSourceType { none, note, controller };
struct MidiSource
{
    MidiSourceType type = MidiSourceType::none;
    int channel = 0;
    int number = 0;

    bool operator==(const MidiSource& other) const noexcept
    {
        return type == other.type && channel == other.channel && number == other.number;
    }
};

using MidiBindings = std::array<MidiSource, midiTargetCount>;

inline bool valid(MidiTarget target) noexcept { return target >= MidiTarget::harmonyMode && target < MidiTarget::count; }
bool valid(const MidiSource&) noexcept;
bool valid(const MidiBindings&) noexcept;
int midiValue(const Settings&, MidiTarget) noexcept;
void setMidiValue(Settings&, MidiTarget, int) noexcept;
int mappedMidiValue(MidiTarget, int oldValue, bool note, int velocity) noexcept;
}

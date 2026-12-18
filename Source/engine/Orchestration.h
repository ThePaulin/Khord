#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace khord::orchestration
{
inline constexpr int maxTick = 0x0fffffff; // Largest standard MIDI delta time.
inline constexpr std::size_t maxNotes = 20000;

struct Note
{
    int start, end, pitch, velocity;
};

enum class Mood { full, thin, dark, bright, warm, airy, chamber, expansive, jazz };
inline constexpr std::array moodNames {"Full", "Thin", "Dark", "Bright", "Warm", "Airy",
                                       "Chamber (close)", "Expansive (open)", "Jazz"};
inline constexpr std::array moodDescriptions {
    "Layered strings, winds and brass with octave and unison doubling.",
    "A small ensemble with one inner voice and no default doubling.",
    "Low strings, horn and bassoon with a restrained English horn answer.",
    "High winds, strings and trumpet with a nimble oboe answer.",
    "Oboe and strings with a softer horn doubling.",
    "Flute and light strings with an upper octave and space between phrases.",
    "Close upper strings with a quiet clarinet shadow.",
    "Open strings over a broad bass with flute and horn.",
    "Trumpet and reeds favor thirds and sevenths over bass."
};

struct Instrument
{
    const char* name;
    int program, low, high; // Zero-based GM program. All pitches are sounding pitches.
};

inline constexpr std::array instruments {
    Instrument{"Violin I", 40, 55, 103},
    Instrument{"Violin II", 40, 55, 91},
    Instrument{"Viola", 41, 48, 84},
    Instrument{"Cello", 42, 36, 76},
    Instrument{"Double bass", 43, 28, 60},
    Instrument{"Harp", 46, 36, 96},
    Instrument{"Trumpet", 56, 55, 82},
    Instrument{"French horn", 60, 41, 77},
    Instrument{"Oboe", 68, 58, 91},
    Instrument{"English horn", 69, 52, 81},
    Instrument{"Bassoon", 70, 34, 72},
    Instrument{"Clarinet", 71, 50, 91},
    Instrument{"Flute", 73, 60, 96},
    Instrument{"Piccolo", 72, 74, 103}
};

enum class Voice { melody, upper, lower, bass, counter };

struct Part
{
    Voice voice;
    std::size_t instrument;
    int octave, velocityOffset;
    bool doubling;
    std::vector<Note> notes;
};

struct Options
{
    Mood mood = Mood::full;
    bool doubling = true;
    bool counter = true;
};

std::vector<Part> arrange(const std::vector<Note>& notes, int ticksPerQuarter, Options);
int voicedPitch(const Part&, int pitch) noexcept;
const char* roleName(const Part&) noexcept;
}

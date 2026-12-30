#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace khord
{
enum class Mode { free, guided, diatonic };
enum class Scale { ionian, dorian, phrygian, lydian, mixolydian, aeolian, locrian, harmonicMinor, octatonicHalfWhole, octatonicWholeHalf, count };
enum class Mood { off, calm, bright, melancholy, tense, wonder, suspense, heroic, bittersweet, intimate, uncanny, count };
enum class Quality
{
    major, minor, diminished, augmented, sus2, sus4, sixth, minor6,
    major7, minor7, dominant7, halfDiminished, diminished7,
    major9, minor9, dominant9, major11, minor11, dominant11,
    major13, minor13, dominant13, count
};

inline constexpr std::array<const char*, 3> modeNames { "Free", "Guided", "Diatonic" };
inline constexpr std::array scaleNames
    { "Major", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Natural minor", "Locrian", "Harmonic minor",
      "Octatonic (half-whole)", "Octatonic (whole-half)" };
static_assert(scaleNames.size() == static_cast<std::size_t>(Scale::count));
inline constexpr std::array moodNames
    { "Off", "Calm", "Bright", "Melancholy", "Tense", "Wonder", "Suspense", "Heroic", "Bittersweet", "Intimate", "Uncanny" };
static_assert(moodNames.size() == static_cast<std::size_t>(Mood::count));
inline constexpr std::array<const char*, 22> qualityNames
    { "Major", "Minor", "Diminished", "Augmented", "Sus2", "Sus4", "6", "Minor 6",
      "Major 7", "Minor 7", "Dominant 7", "Half-diminished", "Diminished 7",
      "Major 9", "Minor 9", "Dominant 9", "Major 11", "Minor 11", "Dominant 11",
      "Major 13", "Minor 13", "Dominant 13" };
inline constexpr std::array<const char*, 12> pitchNames
    { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

struct Pitches
{
    std::array<std::uint8_t, 8> notes {};
    std::size_t size = 0;
};

struct Harmony
{
    int tonic = 0;
    Scale scale = Scale::ionian;
    Mode mode = Mode::free;
    Quality quality = Quality::major;
    Mood mood = Mood::off;
};

struct Voicing
{
    int inversion = 0;
    bool spread = false;
    bool smooth = false;
    bool autoBass = false;
    int bassOctave = 36;
};

struct Chord
{
    int root = -1;
    Pitches intervals;
    int pedalPitchClass = -1;
};

struct VoicedChord
{
    Pitches pitches;
    Pitches harmony;
};

bool valid(const Harmony&) noexcept;
bool valid(const Voicing&) noexcept;
Pitches formula(Quality) noexcept;
Pitches scaleIntervals(Scale) noexcept;
bool inScale(int note, const Harmony&) noexcept;
Chord makeChord(int note, const Harmony&) noexcept;
VoicedChord voice(const Chord&, const Voicing&, const Pitches& previous = {}) noexcept;
}

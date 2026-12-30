#include "Harmony.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace khord
{
namespace
{
constexpr std::array<Pitches, static_cast<std::size_t>(Quality::count)> formulas {{
    {{0, 4, 7}, 3}, {{0, 3, 7}, 3}, {{0, 3, 6}, 3}, {{0, 4, 8}, 3},
    {{0, 2, 7}, 3}, {{0, 5, 7}, 3}, {{0, 4, 7, 9}, 4}, {{0, 3, 7, 9}, 4},
    {{0, 4, 7, 11}, 4}, {{0, 3, 7, 10}, 4}, {{0, 4, 7, 10}, 4},
    {{0, 3, 6, 10}, 4}, {{0, 3, 6, 9}, 4},
    {{0, 4, 7, 11, 14}, 5}, {{0, 3, 7, 10, 14}, 5}, {{0, 4, 7, 10, 14}, 5},
    {{0, 4, 7, 11, 14, 17}, 6}, {{0, 3, 7, 10, 14, 17}, 6}, {{0, 4, 7, 10, 14, 17}, 6},
    {{0, 4, 7, 11, 14, 17, 21}, 7}, {{0, 3, 7, 10, 14, 17, 21}, 7},
    {{0, 4, 7, 10, 14, 17, 21}, 7}
}};
constexpr std::array<Pitches, static_cast<std::size_t>(Scale::count)> scales {{
    {{0, 2, 4, 5, 7, 9, 11}, 7}, {{0, 2, 3, 5, 7, 9, 10}, 7}, {{0, 1, 3, 5, 7, 8, 10}, 7},
    {{0, 2, 4, 6, 7, 9, 11}, 7}, {{0, 2, 4, 5, 7, 9, 10}, 7}, {{0, 2, 3, 5, 7, 8, 10}, 7},
    {{0, 1, 3, 5, 6, 8, 10}, 7}, {{0, 2, 3, 5, 7, 8, 11}, 7},
    {{0, 1, 3, 4, 6, 7, 9, 10}, 8}, {{0, 2, 3, 5, 6, 8, 9, 11}, 8}
}};

int degreeOf(int note, const Harmony& h) noexcept
{
    const auto& scale = scales[static_cast<std::size_t>(h.scale)];
    const auto pitch = (note + 12 - h.tonic) % 12;
    const auto end = scale.notes.begin() + scale.size;
    const auto found = std::find(scale.notes.begin(), end, pitch);
    return found == end ? -1 : static_cast<int>(found - scale.notes.begin());
}

using Layout = std::array<int, 7>;

Layout shape(const Chord& chord, const Voicing& options) noexcept
{
    Layout notes {};
    const auto count = chord.intervals.size;
    const auto inversion = static_cast<std::size_t>(options.inversion) % count;
    for (std::size_t i = 0; i < count; ++i)
    {
        int pitch = chord.root + chord.intervals.notes[(i + inversion) % count];
        while (i != 0 && pitch <= notes[i - 1]) pitch += 12;
        notes[i] = pitch;
    }
    if (options.spread)
    {
        for (std::size_t i = 1; i < count; i += 2) notes[i] += 12;
        std::sort(notes.begin(), notes.begin() + count);
    }
    return notes;
}

Pitches fit(const Layout& layout, std::size_t count, int floor) noexcept
{
    int shift = 0;
    while (layout[count - 1] + shift > 127) shift -= 12;
    while (layout[0] + shift < floor) shift += 12;
    if (layout[count - 1] + shift > 127) return {};

    Pitches result;
    result.size = count;
    for (std::size_t i = 0; i < count; ++i)
        result.notes[i] = static_cast<std::uint8_t>(layout[i] + shift);
    return result;
}

Pitches lead(const Layout& layout, std::size_t count, int floor, const Pitches& previous) noexcept
{
    constexpr int impossible = std::numeric_limits<int>::max();
    // The path minimizes ordered voice movement, then distance from the input
    // register. For unequal counts, voices correspond by their relative ranks.
    constexpr int movementWeight = 2048;
    std::array<std::array<std::int16_t, 128>, 7> parent {};
    std::array<int, 128> before, after;
    before.fill(impossible);
    for (std::size_t i = 0; i < count; ++i)
    {
        after.fill(impossible);
        const int gap = i == 0 ? 0 : std::max(1, layout[i] - layout[i - 1] - 11);
        const auto rank = (i * (previous.size - 1) + (count - 1) / 2) / (count - 1);
        const int target = previous.notes[rank];
        int bestPitch = -1;
        int candidate = 0;
        for (int pitch = floor; pitch < 128; ++pitch)
        {
            if (i != 0)
            {
                while (candidate <= pitch - gap)
                {
                    if (before[candidate] != impossible
                        && (bestPitch < 0 || before[candidate] < before[bestPitch]))
                        bestPitch = candidate;
                    ++candidate;
                }
                if (bestPitch < 0) continue;
            }
            if ((pitch - layout[i]) % 12 != 0) continue;
            after[pitch] = std::abs(pitch - target) * movementWeight + std::abs(pitch - layout[i]);
            if (i != 0) after[pitch] += before[bestPitch];
            parent[i][pitch] = static_cast<std::int16_t>(bestPitch);
        }
        before = after;
    }
    const auto best = std::min_element(before.begin(), before.end());
    if (*best == impossible) return {};

    Pitches result;
    result.size = count;
    int pitch = static_cast<int>(best - before.begin());
    for (auto i = count; i > 0; --i)
    {
        result.notes[i - 1] = static_cast<std::uint8_t>(pitch);
        pitch = parent[i - 1][pitch];
    }
    return result;
}
}

bool valid(const Harmony& h) noexcept
{
    return h.tonic >= 0 && h.tonic < 12 && h.scale >= Scale::ionian && h.scale < Scale::count
        && h.mode >= Mode::free && h.mode <= Mode::diatonic
        && h.quality >= Quality::major && h.quality < Quality::count
        && h.mood >= Mood::off && h.mood < Mood::count;
}

bool valid(const Voicing& v) noexcept
{
    return v.inversion >= 0 && v.inversion <= 6
        && v.bassOctave >= 0 && v.bassOctave <= 108 && v.bassOctave % 12 == 0;
}

Pitches formula(Quality q) noexcept
{
    return q >= Quality::major && q < Quality::count ? formulas[static_cast<std::size_t>(q)] : Pitches {};
}

Pitches scaleIntervals(Scale scale) noexcept
{
    return scale >= Scale::ionian && scale < Scale::count ? scales[static_cast<std::size_t>(scale)] : Pitches {};
}

bool inScale(int note, const Harmony& h) noexcept
{
    return note >= 0 && note <= 127 && valid(h) && degreeOf(note, h) >= 0;
}

Chord makeChord(int note, const Harmony& h) noexcept
{
    if (note < 0 || note > 127 || !valid(h)) return {};
    Chord chord { note, formula(h.quality) };
    if (h.mode != Mode::diatonic) return chord;
    const int degree = degreeOf(note, h);
    if (degree < 0) return {};
    const auto& scale = scales[static_cast<std::size_t>(h.scale)];
    const auto sixth = h.quality == Quality::sixth || h.quality == Quality::minor6;
    for (std::size_t i = 1; i < chord.intervals.size; ++i)
    {
        const auto step = static_cast<std::size_t>(degree) + (sixth && i == 3 ? 5 : 2 * i);
        chord.intervals.notes[i] = static_cast<std::uint8_t>(scale.notes[step % scale.size] + 12 * (step / scale.size)
                                                              - scale.notes[static_cast<std::size_t>(degree)]);
    }
    return chord;
}

VoicedChord voice(const Chord& chord, const Voicing& options, const Pitches& previous) noexcept
{
    const auto count = chord.intervals.size;
    if (chord.root < 0 || chord.root > 127 || count < 3 || count > 7
        || chord.pedalPitchClass < -1 || chord.pedalPitchClass > 11 || !valid(options)) return {};

    const bool hasPedal = chord.pedalPitchClass >= 0;
    const bool hasBass = hasPedal || options.autoBass;
    const int bass = hasBass ? options.bassOctave + (hasPedal ? chord.pedalPitchClass : chord.root % 12) : 0;
    const auto layout = shape(chord, options);
    VoicedChord result;
    result.harmony = options.smooth && previous.size > 0 && previous.size <= 7
        ? lead(layout, count, bass, previous) : fit(layout, count, bass);
    if (result.harmony.size == 0) return {};
    if (hasBass && bass != result.harmony.notes[0])
        result.pitches.notes[result.pitches.size++] = static_cast<std::uint8_t>(bass);
    for (std::size_t i = 0; i < count; ++i)
        result.pitches.notes[result.pitches.size++] = result.harmony.notes[i];
    return result;
}
}

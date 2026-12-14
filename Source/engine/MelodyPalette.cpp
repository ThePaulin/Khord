#include "MelodyPalette.h"
#include "Harmony.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace khord::palette
{
namespace
{
int below(int pitchClass, int ceiling)
{
    return ceiling - (ceiling - pitchClass + 132) % 12;
}

struct Choice
{
    int degree;
    Quality quality;
    int bias;
};

// Bias sets the harmonic vocabulary. Melody fit and the previous chord guide the choice.
constexpr Choice major[] {
    {0, Quality::major, 5}, {5, Quality::major, 2}, {7, Quality::major, 3},
    {9, Quality::minor, 0}, {2, Quality::minor, 0}, {4, Quality::minor, -1}, {11, Quality::diminished, -2}
};
constexpr Choice minor[] {
    {0, Quality::minor, 5}, {5, Quality::minor, 2}, {7, Quality::major, 3},
    {8, Quality::major, 0}, {3, Quality::major, 0}, {2, Quality::diminished, -1}, {11, Quality::diminished, -2}
};
constexpr Choice heroic[] {
    {0, Quality::major, 7}, {10, Quality::major, 6}, {5, Quality::major, 4}, {7, Quality::major, 5},
    {2, Quality::minor, 0}, {9, Quality::minor, 0}
};
constexpr Choice sinister[] {
    {0, Quality::minor, 2}, {1, Quality::major, 7}, {6, Quality::minor, 5}, {11, Quality::diminished7, 7},
    {2, Quality::halfDiminished, 4}, {7, Quality::dominant7, 2}
};

std::vector<Note> harmonize(const std::vector<Note>& melody, int quarter, int tonic, int beats, Variation variation)
{
    const bool wide = variation == Variation::heroic;
    const bool dark = variation == Variation::sinister;
    const Choice* choices = major;
    std::size_t choiceCount = std::size(major);
    if (variation == Variation::minor) { choices = minor; choiceCount = std::size(minor); }
    if (wide) { choices = heroic; choiceCount = std::size(heroic); }
    if (dark) { choices = sinister; choiceCount = std::size(sinister); }

    const int stride = quarter * beats;
    const int origin = melody.front().start;
    std::vector<Note> harmony;
    int previousRoot = -1, previousInner = -1, sustainedEnd = 0;
    std::array<int, 5> previousNotes {};
    previousNotes.fill(-1);
    for (std::size_t index = 0; index < melody.size();)
    {
        const int start = melody[index].start;
        const int boundary = origin + ((start - origin) / stride + 1) * stride;
        int low = 127;
        double weight = 0.0, velocity = 0.0;
        std::array<double, 12> emphasis {};
        auto next = index;
        while (next < melody.size() && melody[next].start < boundary)
        {
            const auto& note = melody[next++];
            const double duration = std::min(note.end, boundary) - note.start;
            const double value = duration * (note.start == start ? 1.5 : 1.0);
            emphasis[static_cast<std::size_t>(note.pitch % 12)] += value;
            weight += value;
            velocity += value * note.velocity;
            low = std::min(low, note.pitch);
            sustainedEnd = std::max(sustainedEnd, note.end);
        }

        const Choice* best = choices;
        double bestScore = -std::numeric_limits<double>::infinity();
        for (std::size_t c = 0; c < choiceCount; ++c)
        {
            const auto& choice = choices[c];
            const auto tones = formula(choice.quality);
            double score = choice.bias;
            const int root = (tonic + choice.degree) % 12;
            for (std::size_t i = 0; i < tones.size; ++i)
                score += 28.0 * emphasis[static_cast<std::size_t>((root + tones.notes[i]) % 12)] / weight;
            if (previousRoot == root) score -= wide || dark ? 5 : 3;
            if (choice.degree == 0 && !dark)
            {
                if (index == 0 || next == melody.size()) score += 8;
                if (previousRoot == (tonic + 7) % 12 || (wide && previousRoot == (tonic + 10) % 12)) score += 5;
            }
            if (score > bestScore) { best = &choice; bestScore = score; }
        }

        const auto tones = formula(best->quality);
        const int root = (tonic + best->degree) % 12;
        const int ceiling = std::clamp(low - 3, 42, 72);
        const int bass = below(dark ? tonic : root, std::clamp(ceiling - (wide ? 20 : 14), 24, 52));
        const int end = next < melody.size() ? std::min(sustainedEnd, melody[next].start) : sustainedEnd;
        const int loudness = std::clamp(static_cast<int>(std::lround(velocity / weight * (wide ? 0.78 : 0.65))), 1, 127);
        std::array<int, 5> pitches {};
        std::size_t count = 0;
        pitches[count++] = bass;
        for (std::size_t i = dark ? 0 : 1; i < tones.size; ++i)
        {
            const int pitchClass = (root + tones.notes[i]) % 12;
            const int top = below(pitchClass, ceiling);
            const int target = previousInner >= 0 ? previousInner : ceiling - 5;
            const int pitch = wide && i == 2 ? bass + 7
                : (top - 12 > bass && std::abs(top - 12 - target) < std::abs(top - target) ? top - 12 : top);
            if (std::find(pitches.begin(), pitches.begin() + count, pitch) == pitches.begin() + count)
                pitches[count++] = pitch;
        }
        // Hold common tones through the change, including Sinister's tonic pedal.
        std::array<int, 5> added {};
        added.fill(-1);
        for (std::size_t i = 0; i < count; ++i)
        {
            for (const int old : previousNotes)
                if (old >= 0 && harmony[static_cast<std::size_t>(old)].pitch == pitches[i]
                    && harmony[static_cast<std::size_t>(old)].end == start)
                {
                    harmony[static_cast<std::size_t>(old)].end = end;
                    added[i] = old;
                    break;
                }
            if (added[i] < 0)
            {
                added[i] = static_cast<int>(harmony.size());
                harmony.push_back({start, end, pitches[i], loudness});
            }
        }
        previousNotes = added;
        previousRoot = root;
        previousInner = *std::max_element(pitches.begin(), pitches.begin() + count);
        index = next;
    }
    return harmony;
}
}

int estimateTonic(const std::vector<Note>& notes, int quarter)
{
    if (notes.empty()) return 0;
    // Duration-weighted pitch classes. Either mode can establish the shared tonic.
    constexpr std::array majorProfile {6, -6, 1, -6, 4, 1, -6, 5, -6, 1, -6, 1};
    constexpr std::array minorProfile {6, -6, 1, 4, -6, 1, -6, 5, 1, -6, 1, 1};
    std::array<double, 12> weights {};
    for (const auto& note : notes)
        weights[static_cast<std::size_t>(note.pitch % 12)] += std::min(2.0, (note.end - note.start) / double(quarter));
    weights[static_cast<std::size_t>(notes.front().pitch % 12)] += 0.5;
    weights[static_cast<std::size_t>(notes.back().pitch % 12)] += 1.0;
    double best = -std::numeric_limits<double>::infinity();
    int tonic = 0;
    for (int root = 0; root < 12; ++root)
        for (const auto& profile : {majorProfile, minorProfile})
        {
            double score = 0.0;
            for (int i = 0; i < 12; ++i)
                score += weights[static_cast<std::size_t>((root + i) % 12)] * profile[static_cast<std::size_t>(i)];
            if (score > best) { best = score; tonic = root; }
        }
    return tonic;
}

Clip generate(const std::vector<Note>& notes, int quarter, Variation variation, Options options)
{
    Clip result {quarter, notes, {}};
    if (notes.empty()) return result;
    switch (variation)
    {
        case Variation::retrograde:
        {
            const int start = notes.front().start;
            const int end = std::max_element(notes.begin(), notes.end(),
                [](const Note& a, const Note& b) { return a.end < b.end; })->end;
            for (auto& note : result.melody)
            {
                const int reflectedStart = start + end - note.end;
                note.end = start + end - note.start;
                note.start = reflectedStart;
            }
            std::stable_sort(result.melody.begin(), result.melody.end(),
                [](const Note& a, const Note& b) { return a.start < b.start; });
            break;
        }
        case Variation::inversion:
        {
            const auto extremes = std::minmax_element(notes.begin(), notes.end(),
                [](const Note& a, const Note& b) { return a.pitch < b.pitch; });
            const int low = extremes.first->pitch;
            const int high = extremes.second->pitch;
            int mirror = options.centreInversion ? low + high : 2 * notes.front().pitch;
            while (mirror < high) mirror += 12;
            while (mirror > 127 + low) mirror -= 12;
            if (mirror < high) mirror = low + high;
            for (auto& note : result.melody) note.pitch = mirror - note.pitch;
            break;
        }
        case Variation::augmented:
            for (auto& note : result.melody) { note.start *= 2; note.end *= 2; }
            break;
        case Variation::diminished:
            // Double the MIDI resolution to preserve half ticks exactly whenever the header can hold it.
            if (quarter <= 16383) result.ticksPerQuarter *= 2;
            else
                for (auto& note : result.melody)
                {
                    note.start /= 2;
                    note.end = std::max(note.end / 2, note.start + 1);
                }
            break;
        default:
            result.harmony = harmonize(notes, quarter, options.tonic >= 0 ? options.tonic : estimateTonic(notes, quarter),
                                       options.chordBeats, variation);
            break;
    }
    return result;
}
}

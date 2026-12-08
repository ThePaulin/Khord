#include "Suggestions.h"

#include <algorithm>
#include <cstdlib>

namespace khord
{
std::array<Suggestion, 4> suggest(const Harmony& harmony, const Voicing& voicing,
                                  int currentRoot, const Pitches& previous) noexcept
{
    struct Ranked { Suggestion chord; int score; };
    std::array<Ranked, 12> candidates {};
    std::size_t count = 0;
    if (!valid(harmony)) return {};
    const int octave = (currentRoot >= 0 ? currentRoot / 12 : 5) * 12;
    for (int step = 0; step < 12; ++step)
    {
        int note = octave + (harmony.tonic + step) % 12;
        if (note > 127) note -= 12;
        if (currentRoot >= 0 && currentRoot % 12 == note % 12) continue;
        const bool scaleTone = inScale(note, harmony);
        const bool borrowed = !scaleTone && (step == 3 || step == 8 || step == 10);
        if ((!scaleTone && !borrowed) || (borrowed && harmony.mode == Mode::diatonic)) continue;

        auto derivation = harmony;
        derivation.quality = Quality::major;
        derivation.mode = Mode::diatonic;
        const auto triad = makeChord(note, derivation);
        auto quality = Quality::major;
        if (triad.intervals.size == 3)
        {
            if (triad.intervals.notes[2] == 6) quality = Quality::diminished;
            else if (triad.intervals.notes[2] == 8) quality = Quality::augmented;
            else if (triad.intervals.notes[1] == 3) quality = Quality::minor;
        }
        if (harmony.mode != Mode::diatonic)
        {
            derivation.mode = Mode::free;
            derivation.quality = quality;
        }
        else derivation.quality = harmony.quality;
        const auto notes = voice(makeChord(note, derivation), voicing, previous).harmony;
        if (notes.size == 0) continue;

        const int source = currentRoot >= 0 ? (currentRoot + 12 - harmony.tonic) % 12 : 0;
        int function = step == 0 ? 8 : step == 7 ? 7 : step == 5 ? 5 : 2;
        if (source == 7 && step == 0) function += 7;
        if ((source == 2 || source == 5) && step == 7) function += 5;
        if (borrowed) function += 2;

        int movement = 0;
        if (previous.size > 0 && previous.size <= previous.notes.size())
            for (std::size_t i = 0; i < notes.size; ++i)
            {
                const auto rank = i * (previous.size - 1) / (notes.size - 1);
                movement += std::abs(int(notes.notes[i]) - previous.notes[rank]);
            }
        candidates[count++] = {{note, quality, borrowed}, function * 3 - movement};
    }
    std::sort(candidates.begin(), candidates.begin() + count, [](const auto& a, const auto& b)
    {
        return a.score != b.score ? a.score > b.score : a.chord.root < b.chord.root;
    });
    std::array<Suggestion, 4> result {};
    for (std::size_t i = 0; i < result.size() && i < count; ++i) result[i] = candidates[i].chord;
    return result;
}
}

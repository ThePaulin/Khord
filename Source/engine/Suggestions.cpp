#include "Suggestions.h"

#include <algorithm>
#include <cstdlib>

namespace khord
{
namespace
{
struct Ranked { Suggestion chord; int score; };

int rootForStep(int octave, int tonic, int step) noexcept
{
    const auto note = octave + (tonic + step) % 12;
    return note > 127 ? note - 12 : note;
}

Quality triadQuality(const Chord& chord) noexcept
{
    if (chord.intervals.size < 3) return Quality::major;
    if (chord.intervals.notes[2] == 6) return Quality::diminished;
    if (chord.intervals.notes[2] == 8) return Quality::augmented;
    return chord.intervals.notes[1] == 3 ? Quality::minor : Quality::major;
}

int movementFrom(const Pitches& notes, const Pitches& previous) noexcept
{
    int movement = 0;
    if (previous.size > 0 && previous.size <= previous.notes.size())
        for (std::size_t i = 0; i < notes.size; ++i)
        {
            const auto rank = i * (previous.size - 1) / (notes.size - 1);
            movement += std::abs(int(notes.notes[i]) - previous.notes[rank]);
        }
    return movement;
}

int harmonicFunction(int step, int source) noexcept
{
    int function = step == 0 ? 8 : step == 7 ? 7 : step == 5 ? 5 : 2;
    if (source == 7 && step == 0) function += 7;
    if ((source == 2 || source == 5) && step == 7) function += 5;
    return function;
}

void rank(std::array<Ranked, 12>& candidates, std::size_t count) noexcept
{
    std::sort(candidates.begin(), candidates.begin() + count, [](const auto& a, const auto& b)
    {
        return a.score != b.score ? a.score > b.score : a.chord.root < b.chord.root;
    });
}

std::array<Suggestion, 4> suggestStandard(const Harmony& harmony, const Voicing& voicing,
                                         int currentRoot, const Pitches& previous) noexcept
{
    std::array<Ranked, 12> candidates {};
    std::size_t count = 0;
    const int octave = (currentRoot >= 0 ? currentRoot / 12 : 5) * 12;
    const int source = currentRoot >= 0 ? (currentRoot + 12 - harmony.tonic) % 12 : 0;
    for (int step = 0; step < 12; ++step)
    {
        const int note = rootForStep(octave, harmony.tonic, step);
        if (currentRoot >= 0 && currentRoot % 12 == note % 12) continue;
        const bool scaleTone = inScale(note, harmony);
        const bool borrowed = !scaleTone && (step == 3 || step == 8 || step == 10);
        if ((!scaleTone && !borrowed) || (borrowed && harmony.mode == Mode::diatonic)) continue;

        auto derivation = harmony;
        derivation.quality = Quality::major;
        derivation.mode = Mode::diatonic;
        const auto quality = triadQuality(makeChord(note, derivation));
        if (harmony.mode != Mode::diatonic)
        {
            derivation.mode = Mode::free;
            derivation.quality = quality;
        }
        else derivation.quality = harmony.quality;
        const auto notes = voice(makeChord(note, derivation), voicing, previous).harmony;
        if (notes.size == 0) continue;

        const auto kind = borrowed ? SuggestionKind::standardBorrowed : SuggestionKind::standard;
        const auto function = harmonicFunction(step, source) + (borrowed ? 2 : 0);
        candidates[count++] = {{note, quality, kind}, function * 3 - movementFrom(notes, previous)};
    }
    rank(candidates, count);
    std::array<Suggestion, 4> result {};
    for (std::size_t i = 0; i < result.size() && i < count; ++i) result[i] = candidates[i].chord;
    return result;
}

struct MoodProfile
{
    Quality color;
    std::array<int, 12> rootPreference;
    bool borrow;
    bool tonicizeDominant;
};

// Root preferences are indexed by semitones above the selected tonic.
constexpr std::array<MoodProfile, 4> profiles {{
    {Quality::major7, {4, -5, 1, 2, 2, 7, -5, -2, 2, 6, 0, -5}, false, false},
    {Quality::major, {5, -4, 2, -2, 5, 4, 0, 6, -3, 4, -1, 0}, false, false},
    {Quality::minor7, {2, 2, 1, 6, -4, 3, -2, -2, 7, 4, 6, -2}, true, false},
    {Quality::dominant7, {-2, 7, 5, 0, 2, 1, 8, 7, 3, -1, 4, 8}, true, true}
}};

bool outsideScale(const Chord& chord, const Harmony& home) noexcept
{
    const auto& intervals = chord.intervals;
    return std::any_of(intervals.notes.begin(), intervals.notes.begin() + intervals.size, [&](int interval)
    {
        return !inScale((chord.root + interval) % 12, home);
    });
}

Suggestion excursion(const Harmony& home, const Voicing& voicing, int octave, int currentRoot,
                     const Pitches& previous, const MoodProfile& profile) noexcept
{
    auto parallel = home;
    parallel.mode = Mode::diatonic;
    parallel.quality = Quality::major;
    const int dominant = rootForStep(octave, home.tonic, 7);
    const auto dominantTriad = makeChord(dominant, parallel);
    parallel.scale = inScale((home.tonic + 4) % 12, home) ? Scale::aeolian : Scale::ionian;
    const auto canPlay = [&](const Chord& chord)
    {
        return outsideScale(chord, home) && voice(chord, voicing, previous).harmony.size > 0;
    };

    if (profile.tonicizeDominant && dominantTriad.intervals.size == 3 && dominantTriad.intervals.notes[2] == 7)
    {
        const int root = rootForStep(octave, home.tonic, 2);
        const Suggestion secondary {root, Quality::dominant7, SuggestionKind::secondaryDominant};
        if (root != currentRoot && canPlay(suggestionChord(home, secondary))) return secondary;
    }

    Ranked best {{}, -10000};
    for (int step = 0; step < 12; ++step)
    {
        const int root = rootForStep(octave, home.tonic, step);
        if (root == currentRoot) continue;
        const auto chord = makeChord(root, parallel);
        if (!outsideScale(chord, home)) continue;
        const auto notes = voice(chord, voicing, previous).harmony;
        if (notes.size == 0) continue;
        const int score = 4 * profile.rootPreference[step] - movementFrom(notes, previous);
        if (score > best.score) best = {{root, triadQuality(chord), SuggestionKind::borrowed}, score};
    }
    return best.chord;
}
}

Chord suggestionChord(const Harmony& harmony, const Suggestion& suggestion) noexcept
{
    auto derivation = harmony;
    switch (suggestion.kind)
    {
        case SuggestionKind::standard:
        case SuggestionKind::standardBorrowed:
            if (derivation.mode != Mode::diatonic) derivation.quality = suggestion.quality;
            break;
        case SuggestionKind::inKey:
        case SuggestionKind::home:
            derivation.mode = Mode::diatonic;
            derivation.quality = suggestion.quality;
            break;
        case SuggestionKind::borrowed:
            if (harmony.mood != Mood::melancholy && harmony.mood != Mood::tense) return {};
            derivation.mode = Mode::free;
            derivation.quality = suggestion.quality;
            break;
        case SuggestionKind::secondaryDominant:
            if (harmony.mood != Mood::tense) return {};
            derivation.mode = Mode::free;
            derivation.quality = suggestion.quality;
            break;
        default: return {};
    }
    return makeChord(suggestion.root, derivation);
}

std::array<Suggestion, 4> suggest(const Harmony& harmony, const Voicing& voicing, int currentRoot,
                                  const Pitches& previous, SuggestionKind departure) noexcept
{
    if (!valid(harmony) || !valid(voicing) || currentRoot > 127) return {};
    if (harmony.mood == Mood::off) return suggestStandard(harmony, voicing, currentRoot, previous);
    const auto& profile = profiles[static_cast<std::size_t>(harmony.mood) - 1];
    const int octave = (currentRoot >= 0 ? currentRoot / 12 : 5) * 12;
    const int source = currentRoot >= 0 ? (currentRoot + 12 - harmony.tonic) % 12 : 0;
    const auto quality = harmony.mode == Mode::diatonic ? harmony.quality : profile.color;
    const bool returning = leavesHome(departure);
    const int tonic = rootForStep(octave, harmony.tonic, 0);
    const Suggestion homeTriad {tonic, Quality::major, SuggestionKind::home};
    const auto outside = profile.borrow && !returning && voice(suggestionChord(harmony, homeTriad), voicing, previous).harmony.size > 0
        ? excursion(harmony, voicing, octave, currentRoot, previous, profile) : Suggestion {};
    std::array<Ranked, 12> candidates {};
    std::size_t count = 0;
    for (int step = 0; step < 12; ++step)
    {
        const int root = rootForStep(octave, harmony.tonic, step);
        const bool home = returning && step == 0;
        if ((!home && root == currentRoot) || !inScale(root, harmony)) continue;
        Suggestion next {root, quality, home ? SuggestionKind::home : SuggestionKind::inKey};
        auto notes = voice(suggestionChord(harmony, next), voicing, previous).harmony;
        // A high bass register can make extended voicings unplayable. Keep a playable tonic when possible.
        if (home && notes.size == 0)
        {
            next.quality = Quality::major;
            notes = voice(suggestionChord(harmony, next), voicing, previous).harmony;
        }
        if (notes.size == 0) continue;
        const int resolution = home ? 2000 : departure == SuggestionKind::secondaryDominant && step == 7 ? 1000 : 0;
        const int function = harmonicFunction(step, source) + profile.rootPreference[step];
        candidates[count++] = {next, resolution + function * 4 - movementFrom(notes, previous)};
    }
    rank(candidates, count);
    std::array<Suggestion, 4> result {};
    std::size_t filled = 0;
    const auto inKeySlots = result.size() - (outside.root >= 0 ? 1 : 0);
    for (std::size_t i = 0; i < count && filled < inKeySlots; ++i)
        if (candidates[i].chord.root != outside.root) result[filled++] = candidates[i].chord;
    if (outside.root >= 0) result[filled] = outside;
    return result;
}
}

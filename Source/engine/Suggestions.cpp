#include "Suggestions.h"

#include <algorithm>
#include <cstdlib>

namespace khord
{
namespace
{
struct Ranked { Suggestion chord; int score; };

struct ProgressionPosition
{
    int required = -1;
    int preferred = -1;
    int excluded = -1;
};

ProgressionPosition progressionPosition(const Harmony& harmony, Progression progression, int chordsPlayed) noexcept
{
    if (!progression.enabled || !valid(progression) || chordsPlayed < 0 || chordsPlayed >= progression.length)
        return {};

    const auto degree = [&](int index)
    {
        for (int step = 0; step < 12; ++step)
        {
            const int pitch = (harmony.tonic + step) % 12;
            if (inScale(pitch, harmony) && index-- == 0) return pitch;
        }
        return harmony.tonic;
    };
    const int remaining = progression.length - chordsPlayed;
    if (remaining == 1)
    {
        switch (progression.ending)
        {
            case Cadence::authentic:
            case Cadence::plagal: return {degree(0)};
            case Cadence::half: return {degree(4)};
            case Cadence::deceptive: return {degree(5)};
            default: break;
        }
    }
    if (remaining == 2)
    {
        switch (progression.ending)
        {
            case Cadence::authentic:
            case Cadence::deceptive: return {degree(4)};
            case Cadence::plagal: return {degree(3)};
            case Cadence::half: return {-1, chordsPlayed == 0 ? harmony.tonic : -1, degree(4)};
            default: break;
        }
    }
    return {-1, chordsPlayed == 0 ? harmony.tonic : -1};
}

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
                                         int currentRoot, const Pitches& previous, ProgressionPosition position) noexcept
{
    std::array<Ranked, 12> candidates {};
    std::size_t count = 0;
    const int octave = (currentRoot >= 0 ? currentRoot / 12 : 5) * 12;
    const int source = currentRoot >= 0 ? (currentRoot + 12 - harmony.tonic) % 12 : 0;
    for (int step = 0; step < 12; ++step)
    {
        const int note = rootForStep(octave, harmony.tonic, step);
        const int pitch = note % 12;
        if ((position.required >= 0 && pitch != position.required) || pitch == position.excluded) continue;
        if (currentRoot >= 0 && currentRoot % 12 == pitch && pitch != position.required && pitch != position.preferred)
            continue;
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
        const int opening = pitch == position.preferred ? 1500 : 0;
        candidates[count++] = {{note, quality, kind}, opening + function * 3 - movementFrom(notes, previous)};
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
constexpr std::array<MoodProfile, static_cast<std::size_t>(Mood::count) - 1> profiles {{
    {Quality::major7, {4, -5, 1, 2, 2, 7, -5, -2, 2, 6, 0, -5}, false, false},
    {Quality::major, {5, -4, 2, -2, 5, 4, 0, 6, -3, 4, -1, 0}, false, false},
    {Quality::minor7, {2, 2, 1, 6, -4, 3, -2, -2, 7, 4, 6, -2}, true, false},
    {Quality::dominant7, {-2, 7, 5, 0, 2, 1, 8, 7, 3, -1, 4, 8}, true, true},
    {Quality::major7, {14, -4, 18, -4, 4, 1, 3, 2, -4, 7, -3, 3}, false, false}, // Wonder
    {Quality::major, {-9, 12, 8, 1, -2, 7, 11, -5, 15, 1, 5, 2}, false, false}, // Suspense
    {Quality::major, {13, -5, 2, 1, 1, 8, -4, 12, 10, 2, 11, -5}, false, false}, // Heroic
    {Quality::major7, {10, -4, 5, 1, 6, 14, -4, -4, 2, 10, 1, -4}, false, false}, // Bittersweet
    {Quality::major7, {8, -5, 7, 2, 6, 10, -5, -4, 0, 12, 1, -4}, false, false}, // Intimate
    {Quality::major, {5, 7, 0, 8, 7, -2, 11, -8, 8, 0, 2, 4}, false, false}, // Uncanny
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

Suggestion cinematicExcursion(const Harmony& home, const Voicing& voicing, int octave, int currentRoot,
                              int source, const Pitches& previous) noexcept
{
    const auto offer = [&](int step, Quality quality, bool allowSameRoot = false) -> Suggestion
    {
        const Suggestion choice {rootForStep(octave, home.tonic, step), quality, SuggestionKind::cinematicDeparture};
        const auto chord = suggestionChord(home, choice);
        if ((!allowSameRoot && choice.root == currentRoot) || voice(chord, voicing, previous).harmony.size == 0)
            return {};
        return choice;
    };
    const bool majorThird = inScale((home.tonic + 4) % 12, home);
    switch (home.mood)
    {
        case Mood::wonder:
            return offer(2, Quality::major);
        case Mood::suspense:
        {
            const auto flatSecond = offer(1, Quality::major);
            if (flatSecond.root >= 0) return flatSecond;
            const auto tritone = offer(6, Quality::diminished);
            if (tritone.root >= 0) return tritone;
            return offer(8, Quality::major);
        }
        case Mood::heroic:
            return !majorThird && (source == 7 || source == 10) ? offer(0, Quality::major) : Suggestion {};
        case Mood::bittersweet:
            return source == 5 ? offer(5, majorThird ? Quality::minor : Quality::major, true) : Suggestion {};
        case Mood::uncanny:
            return majorThird ? offer(8, Quality::minor) : offer(4, Quality::major);
        default:
            return {};
    }
}

int commonTones(const Pitches& notes, const Pitches& previous) noexcept
{
    int shared = 0;
    for (std::size_t i = 0; i < notes.size; ++i)
        for (std::size_t j = 0; j < previous.size && j < previous.notes.size(); ++j)
            if (notes.notes[i] % 12 == previous.notes[j] % 12)
            {
                ++shared;
                break;
            }
    return shared;
}
}

Chord suggestionChord(const Harmony& harmony, const Suggestion& suggestion) noexcept
{
    if (!valid(harmony)) return {};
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
        case SuggestionKind::addedNinth:
        {
            if (harmony.mood != Mood::intimate || harmony.mode == Mode::diatonic) return {};
            derivation.mode = Mode::diatonic;
            derivation.quality = Quality::major9;
            auto chord = makeChord(suggestion.root, derivation);
            if (chord.intervals.size == 5)
            {
                chord.intervals.notes[3] = chord.intervals.notes[4];
                chord.intervals.notes[4] = 0;
                chord.intervals.size = 4;
            }
            return chord;
        }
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
        case SuggestionKind::cinematicDeparture:
            if (harmony.mood < Mood::wonder || harmony.mood == Mood::intimate) return {};
            derivation.mode = Mode::free;
            derivation.quality = suggestion.quality;
            break;
        default: return {};
    }
    auto chord = makeChord(suggestion.root, derivation);
    if (suggestion.kind == SuggestionKind::cinematicDeparture && !outsideScale(chord, harmony)) return {};
    if (suggestion.kind == SuggestionKind::inKey || suggestion.kind == SuggestionKind::cinematicDeparture)
    {
        const bool lydianSecond = harmony.mood == Mood::wonder && (suggestion.root + 12 - harmony.tonic) % 12 == 2
            && chord.intervals.size >= 3 && chord.intervals.notes[1] == 4;
        if (harmony.mood == Mood::suspense || lydianSecond) chord.pedalPitchClass = harmony.tonic;
    }
    return chord;
}

std::array<Suggestion, 4> suggest(const Harmony& harmony, const Voicing& voicing, int currentRoot,
                                  const Pitches& previous, SuggestionKind departure,
                                  Progression progression, int chordsPlayed) noexcept
{
    if (!valid(harmony) || !valid(voicing) || currentRoot > 127) return {};
    const auto position = progressionPosition(harmony, progression, chordsPlayed);
    if (harmony.mood == Mood::off) return suggestStandard(harmony, voicing, currentRoot, previous, position);
    const auto& profile = profiles[static_cast<std::size_t>(harmony.mood) - 1];
    const int octave = (currentRoot >= 0 ? currentRoot / 12 : 5) * 12;
    const int source = currentRoot >= 0 ? (currentRoot + 12 - harmony.tonic) % 12 : 0;
    const auto quality = harmony.mode == Mode::diatonic ? harmony.quality : profile.color;
    const bool returning = leavesHome(departure);
    const int tonic = rootForStep(octave, harmony.tonic, 0);
    const Suggestion homeTriad {tonic, Quality::major, SuggestionKind::home};
    Suggestion outside;
    if (position.required < 0 && (!returning || harmony.mood == Mood::suspense)
        && (profile.borrow || harmony.mood >= Mood::wonder)
        && voice(suggestionChord(harmony, homeTriad), voicing, previous).harmony.size > 0)
    {
        outside = profile.borrow ? excursion(harmony, voicing, octave, currentRoot, previous, profile)
                                 : cinematicExcursion(harmony, voicing, octave, currentRoot, source, previous);
        if (outside.root >= 0 && (outside.root % 12 == position.preferred || outside.root % 12 == position.excluded))
            outside = {};
    }
    std::array<Ranked, 12> candidates {};
    std::size_t count = 0;
    for (int step = 0; step < 12; ++step)
    {
        const int root = rootForStep(octave, harmony.tonic, step);
        const int pitch = root % 12;
        if ((position.required >= 0 && pitch != position.required) || pitch == position.excluded) continue;
        const bool home = returning && step == 0;
        if ((!home && root == currentRoot && pitch != position.required && pitch != position.preferred)
            || !inScale(root, harmony)) continue;
        Suggestion next {root, quality, home ? SuggestionKind::home : SuggestionKind::inKey};
        if (harmony.mood == Mood::intimate && !home && step == 0 && harmony.mode != Mode::diatonic)
        {
            next.kind = SuggestionKind::addedNinth;
            next.quality = Quality::major9;
        }
        auto notes = voice(suggestionChord(harmony, next), voicing, previous).harmony;
        // A high bass register can make extended voicings unplayable. Keep a playable tonic when possible.
        if (home && notes.size == 0)
        {
            next.quality = Quality::major;
            notes = voice(suggestionChord(harmony, next), voicing, previous).harmony;
        }
        if (notes.size == 0) continue;
        const int resolution = home ? 2000 : departure == SuggestionKind::secondaryDominant && step == 7 ? 1000 : 0;
        const int function = harmony.mood == Mood::suspense ? 0 : harmonicFunction(step, source);
        const int opening = pitch == position.preferred ? 1500 : 0;
        int score = resolution + opening + (function + profile.rootPreference[step]) * 4 - movementFrom(notes, previous);
        if (harmony.mood == Mood::intimate) score += 12 * commonTones(notes, previous);
        if (harmony.mood == Mood::heroic && ((source == 8 && step == 10) || (source == 10 && step == 0)))
            score += 70;
        candidates[count++] = {next, score};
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

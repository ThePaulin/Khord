#pragma once

#include "Harmony.h"

namespace khord
{
enum class Cadence { open, authentic, plagal, half, deceptive, count };
inline constexpr std::array cadenceNames { "Open", "Authentic (5 to 1)", "Plagal (4 to 1)",
                                          "Half (ends on 5)", "Deceptive (5 to 6)" };
static_assert(cadenceNames.size() == static_cast<std::size_t>(Cadence::count));

struct Progression
{
    static constexpr int maxLength = 10;
    bool enabled = false;
    Cadence ending = Cadence::authentic;
    int length = 4;
    bool operator==(const Progression& other) const noexcept
    {
        return enabled == other.enabled && ending == other.ending && length == other.length;
    }
};

inline bool valid(const Progression& p) noexcept
{
    return p.ending >= Cadence::open && p.ending < Cadence::count
        && p.length >= 1 && p.length <= Progression::maxLength;
}

enum class SuggestionKind
{
    standard, standardBorrowed, inKey, borrowed, secondaryDominant, home, cinematicDeparture, addedNinth
};

inline bool sameSuggestionHome(const Harmony& a, const Harmony& b) noexcept
{
    return a.tonic == b.tonic && a.scale == b.scale && a.mode == b.mode && a.mood == b.mood;
}

inline bool leavesHome(SuggestionKind kind) noexcept
{
    return kind == SuggestionKind::borrowed || kind == SuggestionKind::secondaryDominant
        || kind == SuggestionKind::cinematicDeparture;
}

inline bool scaleDerived(SuggestionKind kind) noexcept
{
    return kind == SuggestionKind::inKey || kind == SuggestionKind::home || kind == SuggestionKind::addedNinth;
}

struct Suggestion
{
    int root = -1;
    Quality quality = Quality::major;
    SuggestionKind kind = SuggestionKind::standard;

    std::uint32_t commandArgument() const noexcept
    {
        return static_cast<std::uint32_t>(quality) | (static_cast<std::uint32_t>(kind) << 8);
    }
};

Chord suggestionChord(const Harmony&, const Suggestion&) noexcept;
std::array<Suggestion, 4> suggest(const Harmony&, const Voicing&, int currentRoot, const Pitches&,
                                  SuggestionKind departure = SuggestionKind::standard,
                                  Progression progression = {}, int chordsPlayed = 0) noexcept;
}

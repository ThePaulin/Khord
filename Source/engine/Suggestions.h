#pragma once

#include "Harmony.h"

namespace khord
{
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
                                  SuggestionKind departure = SuggestionKind::standard) noexcept;
}

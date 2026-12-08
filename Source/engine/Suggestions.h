#pragma once

#include "Harmony.h"

namespace khord
{
struct Suggestion
{
    int root = -1;
    Quality quality = Quality::major;
    bool borrowed = false;
};

std::array<Suggestion, 4> suggest(const Harmony&, const Voicing&, int currentRoot, const Pitches&) noexcept;
}

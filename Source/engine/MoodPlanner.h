#pragma once

#include "Orchestration.h"
#include <functional>

namespace khord::orchestration
{
bool supportsPlannerMood(Mood) noexcept;
std::vector<Part> planMood(const std::vector<Note>&, int quarter, Options, bool chords, int* omitted = nullptr);
using PlacePlannerNote = std::function<bool(int desk, Note, bool layer)>;
std::vector<Part> realizePlan(const std::vector<Note>&, int quarter, Options, bool light,
                              const std::function<void(const PlacePlannerNote&)>&);
}

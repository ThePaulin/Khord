#pragma once

#include "Orchestration.h"

namespace khord::orchestration
{
bool supportsPlannerMood(Mood) noexcept;
std::vector<Part> planMood(const std::vector<Note>&, int quarter, Options, bool chords);
struct PlannedNote { int desk; bool layer; Note note; };
std::vector<Part> realizePlan(const std::vector<Note>&, int quarter, Options, bool light,
                              const std::vector<PlannedNote>&);
}

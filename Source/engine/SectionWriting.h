#pragma once
#include "Orchestration.h"

namespace khord::orchestration
{
// Called by arrange after validating the size and tick resolution.
std::vector<Part> arrangeSections(const std::vector<Note>&, int quarter, Options);
}

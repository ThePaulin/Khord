#pragma once

#include "Harmony.h"
#include <vector>

namespace khord
{
enum class RunDirection { up, down, upAndDown };

struct RunOptions
{
    int tonic = 0;
    Scale scale = Scale::ionian;
    int start = 60, end = 72, turn = 84, count = 8;
    RunDirection direction = RunDirection::up;
};

enum class RunError { none, scale, endpoint, turningNote, direction, count };

struct Run
{
    std::vector<int> pitches;
    RunError error = RunError::none;
    int minimum = 0, maximum = 0;
};

Run buildRun(const RunOptions&);
}

#include "Runs.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace khord
{
Run buildRun(const RunOptions& options)
{
    const Harmony harmony {options.tonic, options.scale};
    if (!valid(harmony)) return {{}, RunError::scale};
    const bool arched = options.direction == RunDirection::upAndDown;
    if (!inScale(options.start, harmony) || !inScale(options.end, harmony)) return {{}, RunError::endpoint};
    if (arched && (!inScale(options.turn, harmony) || options.turn <= std::max(options.start, options.end)))
        return {{}, RunError::turningNote};
    if ((!arched && options.direction != RunDirection::up && options.direction != RunDirection::down)
        || (options.direction == RunDirection::up && options.start > options.end)
        || (options.direction == RunDirection::down && options.start < options.end))
        return {{}, RunError::direction};

    std::array<int, 128> scalePitches {}, degree {};
    int size = 0;
    for (int pitch = 0; pitch < 128; ++pitch)
        if (inScale(pitch, harmony))
        {
            degree[pitch] = size;
            scalePitches[size++] = pitch;
        }

    const int start = degree[options.start], end = degree[options.end];
    const int turn = arched ? degree[options.turn] : end;
    const int firstLength = std::abs(turn - start);
    const int secondLength = arched ? turn - end : 0;
    const int maximum = 1 + firstLength + secondLength;
    const int minimum = arched ? 3 : firstLength == 0 ? 1 : 2;
    if (options.count < minimum || options.count > maximum)
        return {{}, RunError::count, minimum, maximum};

    Run result;
    result.minimum = minimum;
    result.maximum = maximum;
    result.pitches.reserve(static_cast<std::size_t>(options.count));
    result.pitches.push_back(options.start);
    const auto addLeg = [&](int from, int to, int steps)
    {
        const int length = std::abs(to - from);
        const int sign = to > from ? 1 : -1;
        for (int i = 1; i <= steps; ++i)
        {
            const int offset = (length * i + steps / 2) / steps;
            result.pitches.push_back(scalePitches[from + sign * offset]);
        }
    };

    const int steps = options.count - 1;
    if (arched)
    {
        const int totalLength = firstLength + secondLength;
        const int firstSteps = std::clamp((steps * firstLength + totalLength / 2) / totalLength,
                                          std::max(1, steps - secondLength), std::min(firstLength, steps - 1));
        addLeg(start, turn, firstSteps);
        addLeg(turn, end, steps - firstSteps);
    }
    else addLeg(start, end, steps);
    return result;
}
}

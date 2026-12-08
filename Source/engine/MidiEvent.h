#pragma once
#include <cstdint>

namespace khord
{
struct Event
{
    int sample = 0;
    std::uint8_t status = 0, note = 0, velocity = 0;
    bool fromUi = false;
    std::uint32_t argument = 0;
};
}

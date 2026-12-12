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

    bool isController() const noexcept { return (status & 0xf0) == 0xb0; }
    bool isPanicController() const noexcept { return isController() && (note == 120 || note == 123); }
};
}

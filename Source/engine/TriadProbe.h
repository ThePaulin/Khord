#pragma once

#include <array>
#include <cstddef>
#include "MidiEvent.h"

namespace khord
{
// Routing probe only. Musical features and configurable policy belong to M2+.
class TriadProbe
{
public:
    static constexpr std::size_t maxInputEvents = 32;
    static constexpr std::size_t maxOutputEvents = maxInputEvents * 6 + 3;
    struct Output
    {
        std::array<Event, maxOutputEvents> events {};
        std::size_t size = 0;
    };

    // Input must contain count events in nondecreasing, nonnegative sample order
    // when count <= maxInputEvents; nullptr is valid for count == 0 or overflow.
    // Overflow is fail-closed: release owned notes, clear held state, drop block.
    void process(const Event* input, std::size_t count, Output& output,
                 bool panicRequested = false) noexcept;

private:
    struct Held { std::uint16_t id = 0; std::uint8_t velocity = 0; };
    std::array<Held, 16 * 128> held {};
    std::size_t heldCount = 0;
    std::array<std::uint8_t, 3> sounding {};
    bool soundingActive = false;

    void stop(int sample, Output&) noexcept;
    void start(int note, int velocity, int sample, Output&) noexcept;
    void panic(int sample, Output&) noexcept;
};
}

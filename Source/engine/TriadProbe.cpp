#include "TriadProbe.h"

namespace khord
{
void TriadProbe::stop(int sample, Output& out) noexcept
{
    if (!soundingActive) return;
    for (auto note : sounding)
        out.events[out.size++] = { sample, 0x80, note, 0 };
    soundingActive = false;
}

void TriadProbe::start(int note, int velocity, int sample, Output& out) noexcept
{
    while (note + 7 > 127) note -= 12;
    sounding = { static_cast<std::uint8_t>(note),
                 static_cast<std::uint8_t>(note + 4),
                 static_cast<std::uint8_t>(note + 7) };
    for (auto pitch : sounding)
        out.events[out.size++] = { sample, 0x90, pitch, static_cast<std::uint8_t>(velocity) };
    soundingActive = true;
}

void TriadProbe::panic(int sample, Output& out) noexcept
{
    stop(sample, out);
    heldCount = 0;
}

void TriadProbe::process(const Event* input, std::size_t count, Output& out,
                         bool panicRequested) noexcept
{
    out.size = 0;
    if (panicRequested) panic(0, out);
    if (count > maxInputEvents)
    {
        panic(0, out);
        return;
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto& e = input[i];
        const auto type = e.status & 0xf0;
        if (type == 0xb0 && (e.note == 120 || e.note == 123))
        {
            panic(e.sample, out);
            continue;
        }
        if ((type != 0x80 && type != 0x90) || e.note > 127 || e.velocity > 127)
            continue;
        const auto id = static_cast<std::uint16_t>((e.status & 0x0f) * 128 + e.note);
        std::size_t index = 0;
        while (index < heldCount && held[index].id != id) ++index;
        const bool wasCurrent = index < heldCount && index + 1 == heldCount;
        if (index < heldCount)
        {
            for (auto j = index + 1; j < heldCount; ++j) held[j - 1] = held[j];
            --heldCount;
        }
        if (type == 0x90 && e.velocity != 0)
        {
            held[heldCount++] = { id, e.velocity };
            stop(e.sample, out);
            start(e.note, e.velocity, e.sample, out);
        }
        else if (wasCurrent)
        {
            stop(e.sample, out);
            if (heldCount != 0)
            {
                const auto previous = held[heldCount - 1];
                start(previous.id % 128, previous.velocity, e.sample, out);
            }
        }
    }
}
}

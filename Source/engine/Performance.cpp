#include "Performance.h"

#include <algorithm>

namespace khord
{
void PerformanceScheduler::sampleRate(double newRate) noexcept
{
    if (newRate >= 1000 && newRate <= 768000) rate = newRate;
}

PerformanceScheduler::Clock PerformanceScheduler::samples(int ms) const noexcept
{
    return static_cast<Clock>(ms * rate / 1000.0 + 0.5);
}

int PerformanceScheduler::milliseconds(Clock time) const noexcept
{
    return static_cast<int>(std::min(time * 1000.0 / rate + 0.5, 30000.0));
}

int PerformanceScheduler::jitter(int maximum) noexcept
{
    if (maximum == 0) return 0;
    random ^= random << 13;
    random ^= random >> 17;
    random ^= random << 5;
    return static_cast<int>(random % (2 * maximum + 1)) - maximum;
}

std::uint8_t PerformanceScheduler::velocity() noexcept
{
    const int value = (baseVelocity * performance.velocityPercent + 50) / 100
        + jitter(performance.humanVelocity);
    return static_cast<std::uint8_t>(std::clamp(value, 1, 127));
}

void PerformanceScheduler::noteOn(std::uint8_t pitch, std::uint8_t value, int offset, EventOutput& out) noexcept
{
    owned.notes[owned.size++] = pitch;
    out.events[out.size++] = {offset, static_cast<std::uint8_t>(0x90 | channelIndex(pitch)), pitch, value};
}

int PerformanceScheduler::channelIndex(std::uint8_t pitch) const noexcept
{
    if (!splitVoicing) return outputChannel - 1;
    // Rank the whole voicing, independent of the playback order.
    return static_cast<int>(std::count_if(plan.notes.begin(), plan.notes.begin() + plan.size,
                                         [pitch](auto note) { return note > pitch; }));
}

void PerformanceScheduler::stop(int offset, EventOutput& out) noexcept
{
    for (std::size_t i = 0; i < owned.size; ++i)
        out.events[out.size++] = {offset, static_cast<std::uint8_t>(0x80 | channelIndex(owned.notes[i])), owned.notes[i], 0};
    owned.size = index = count = 0;
    nextPulse = endPulse = never;
}

void PerformanceScheduler::start(const Pitches& notes, int value, int channel, bool divisi, const Performance& options,
                                 Clock now, int offset, EventOutput& out) noexcept
{
    stop(offset, out);
    performance = options;
    plan = notes;
    baseVelocity = value;
    outputChannel = channel;
    splitVoicing = divisi;
    pulse = 0;
    if (notes.size == 0) return;
    if (options.mode == PerformanceMode::arpDown || options.mode == PerformanceMode::strumDown)
        std::reverse(plan.notes.begin(), plan.notes.begin() + plan.size);
    if (options.mode == PerformanceMode::arpUp || options.mode == PerformanceMode::arpDown)
    {
        noteOn(plan.notes[pulse++], velocity(), offset, out);
        nextPulse = now + samples(options.intervalMs);
        endPulse = now + std::max<Clock>(1, samples(options.intervalMs) * options.gatePercent / 100);
        return;
    }

    const int interval = options.mode == PerformanceMode::block ? 0 : options.intervalMs;
    auto lastOnset = now;
    for (std::size_t i = 0; i < plan.size; ++i)
    {
        const int delay = static_cast<int>(i) * interval + jitter(options.humanTimeMs);
        const auto valueForNote = velocity();
        const auto when = std::max(lastOnset, now + samples(std::max(0, delay)));
        lastOnset = when;
        if (when == now) noteOn(plan.notes[i], valueForNote, offset, out);
        else pending[count++] = {when, plan.notes[i], valueForNote};
    }
}

PerformanceScheduler::Clock PerformanceScheduler::due() const noexcept
{
    return index < count ? pending[index].time : std::min(endPulse, nextPulse);
}

std::size_t PerformanceScheduler::emitNext(Clock time, int offset, EventOutput& out) noexcept
{
    if (index < count)
    {
        const auto event = pending[index++];
        noteOn(event.pitch, event.velocity, offset, out);
    }
    else if (endPulse <= nextPulse)
    {
        out.events[out.size++] = {offset, static_cast<std::uint8_t>(0x80 | channelIndex(owned.notes[0])), owned.notes[0], 0};
        owned.size = 0;
        endPulse = never;
    }
    else
    {
        noteOn(plan.notes[pulse % plan.size], velocity(), offset, out);
        pulse = (pulse + 1) % plan.size;
        const int interval = performance.intervalMs;
        const int shifted = interval + jitter(std::min(performance.humanTimeMs, interval / 2));
        nextPulse = time + samples(shifted);
        endPulse = time + std::max<Clock>(1, samples(shifted) * performance.gatePercent / 100);
    }
    return 1;
}
}

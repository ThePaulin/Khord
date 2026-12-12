#pragma once

#include "Harmony.h"
#include "MidiEvent.h"

namespace khord
{
enum class PerformanceMode { block, strumUp, strumDown, arpUp, arpDown, freePlay, count };
inline constexpr std::array<const char*, 6> performanceNames
    { "Chord", "Strum up", "Strum down", "Arp up", "Arp down", "Free Play" };

struct Performance
{
    PerformanceMode mode = PerformanceMode::block;
    int intervalMs = 80;
    int gatePercent = 65;
    int velocityPercent = 100;
    int humanTimeMs = 0;
    int humanVelocity = 0;
};

inline bool valid(const Performance& p) noexcept
{
    return p.mode >= PerformanceMode::block && p.mode < PerformanceMode::count
        && p.intervalMs >= 5 && p.intervalMs <= 1000
        && p.gatePercent >= 10 && p.gatePercent <= 100
        && p.velocityPercent >= 1 && p.velocityPercent <= 150
        && p.humanTimeMs >= 0 && p.humanTimeMs <= 50
        && p.humanVelocity >= 0 && p.humanVelocity <= 30;
}

inline constexpr std::size_t maxInputEvents = 12;
inline constexpr std::size_t maxManualInputEvents = 128;
inline constexpr std::size_t maxMidiInputEvents = 2048;
inline constexpr std::size_t maxBlockInputEvents = maxMidiInputEvents + maxManualInputEvents;
inline constexpr std::size_t timedEventBudget = 24;
inline constexpr int midiChannels = 16;
inline constexpr int midiNoteAddresses = midiChannels * 128;

struct EventOutput
{
    static constexpr std::size_t chordCapacity = 16 * maxInputEvents + 8 + timedEventBudget;
    static constexpr std::size_t noteCapacity = midiNoteAddresses + 2 * maxManualInputEvents + chordCapacity;
    static constexpr std::size_t capacity = noteCapacity + maxBlockInputEvents;
    std::array<Event, capacity> events {};
    std::size_t size = 0;
};

class PerformanceScheduler
{
public:
    using Clock = std::uint64_t;
    static constexpr auto never = ~Clock{0};

    void sampleRate(double rate) noexcept;
    void seed(std::uint32_t value) noexcept { random = value ? value : 1; }
    Clock samples(int milliseconds) const noexcept;
    int milliseconds(Clock time) const noexcept;
    void start(const Pitches&, int velocity, int channel, bool divisi, const Performance&,
               Clock now, int offset, EventOutput&) noexcept;
    void stop(int offset, EventOutput&) noexcept;
    Clock due() const noexcept;
    std::size_t emitNext(Clock time, int offset, EventOutput&) noexcept;
    const Pitches& sounding() const noexcept { return owned; }

private:
    struct Onset
    {
        Clock time = never;
        std::uint8_t pitch = 0;
        std::uint8_t velocity = 0;
    };

    void noteOn(std::uint8_t pitch, std::uint8_t velocity, int offset, EventOutput&) noexcept;
    int channelIndex(std::uint8_t pitch) const noexcept;
    std::uint8_t velocity() noexcept;
    int jitter(int maximum) noexcept;

    Pitches owned, plan;
    std::array<Onset, 8> pending {};
    std::size_t index = 0, count = 0, pulse = 0;
    Clock nextPulse = never, endPulse = never;
    Performance performance;
    int baseVelocity = 0, outputChannel = 1;
    bool splitVoicing = false;
    double rate = 48000;
    std::uint32_t random = 0x4b686f72;
};
}

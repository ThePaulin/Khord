#pragma once

#include "Harmony.h"

namespace khord
{
constexpr int historyFallbackMs = 380;

struct HistoryOptions
{
    bool enabled = true;
    bool timing = false;
    int capacity = 32;
};

struct HistoryEntry
{
    Pitches notes;
    int root = 0;
    Quality quality = Quality::major;
    bool diatonic = false;
    int velocity = 0;
    bool timed = false;
    int delayMs = 0;
    int heldMs = 0;
    std::uint32_t id = 0;
};

struct HistorySnapshot
{
    static constexpr std::size_t limits = 64;
    std::array<HistoryEntry, limits> entries {};
    std::size_t count = 0;
    std::uint32_t revision = 0;
};

class History
{
public:
    void configure(HistoryOptions) noexcept;
    void add(HistoryEntry, std::uint64_t now, int delayMs) noexcept;
    void finish(int milliseconds) noexcept;
    void clear() noexcept;
    HistorySnapshot snapshot() const noexcept;
    std::uint32_t generation() const noexcept { return revision; }
    std::uint64_t lastOnset() const noexcept { return onset; }

private:
    HistoryOptions options;
    std::array<HistoryEntry, HistorySnapshot::limits> entries {};
    std::size_t begin = 0, count = 0;
    std::uint64_t onset = 0;
    std::uint32_t revision = 0, id = 0;
    bool open = false;
};
}

#include "History.h"

#include <algorithm>

namespace khord
{
void History::configure(HistoryOptions next) noexcept
{
    next.capacity = std::clamp(next.capacity, 1, static_cast<int>(entries.size()));
    options = next;
    const auto capacity = static_cast<std::size_t>(options.capacity);
    if (count > capacity)
    {
        begin = (begin + count - capacity) % entries.size();
        count = capacity;
        ++revision;
    }
}

void History::add(HistoryEntry entry, std::uint64_t now, int delayMs) noexcept
{
    if (!options.enabled) return;
    if (count == static_cast<std::size_t>(options.capacity))
    {
        begin = (begin + 1) % entries.size();
        --count;
    }
    entry.timed = options.timing;
    entry.delayMs = entry.timed && count != 0 ? delayMs : 0;
    entry.id = ++id;
    entries[(begin + count++) % entries.size()] = entry;
    open = true;
    onset = now;
    ++revision;
}

void History::finish(int milliseconds) noexcept
{
    if (!open || count == 0) return;
    open = false;
    auto& entry = entries[(begin + count - 1) % entries.size()];
    if (entry.timed)
    {
        entry.heldMs = std::max(1, milliseconds);
        ++revision;
    }
}

void History::clear() noexcept
{
    open = false;
    count = begin = 0;
    ++revision;
}

HistorySnapshot History::snapshot() const noexcept
{
    HistorySnapshot result;
    result.count = count;
    result.revision = revision;
    for (std::size_t i = 0; i < count; ++i) result.entries[i] = entries[(begin + i) % entries.size()];
    return result;
}
}

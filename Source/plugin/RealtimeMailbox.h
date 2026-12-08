#pragma once

#include <array>
#include <atomic>

// Single publisher and single reader. Each side owns a slot, and exchange
// transfers the third slot. Intermediate snapshots may be superseded.
template <typename Value>
class RealtimeMailbox
{
public:
    void publish(const Value& value) noexcept
    {
        slots[writeSlot] = value;
        writeSlot = state.exchange(writeSlot | changed, std::memory_order_acq_rel) & slotMask;
    }

    bool take(Value& value) noexcept
    {
        if (!(state.load(std::memory_order_acquire) & changed)) return false;
        readSlot = state.exchange(readSlot, std::memory_order_acq_rel) & slotMask;
        value = slots[readSlot];
        return true;
    }

private:
    static constexpr unsigned slotMask = 3, changed = 4;
    std::array<Value, 3> slots {};
    std::atomic<unsigned> state { 1 };
    unsigned writeSlot = 0, readSlot = 2;
    static_assert(std::atomic<unsigned>::is_always_lock_free);
};

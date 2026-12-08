#include "engine/TriadProbe.h"
#include "TestSupport.h"
#include <initializer_list>
#include <new>

// Detect accidental C++ heap use on the engine path. Fixed arrays contain all state.
static bool forbidAllocation = false;
void* operator new(std::size_t n)
{
    if (forbidAllocation) std::abort();
    if (auto* p = std::malloc(n == 0 ? 1 : n)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

using khord::Event;
using khord::TriadProbe;
static TriadProbe::Output output;
static void send(TriadProbe& engine, std::initializer_list<Event> events, bool panic = false)
{
    forbidAllocation = true;
    engine.process(events.begin(), events.size(), output, panic);
    forbidAllocation = false;
}
static void expect(std::initializer_list<Event> expected)
{
    CHECK(output.size == expected.size());
    std::size_t i = 0;
    for (auto e : expected)
    {
        const auto a = output.events[i++];
        CHECK(a.sample == e.sample && a.status == e.status
              && a.note == e.note && a.velocity == e.velocity);
    }
}

int main()
{
    TriadProbe engine;
    send(engine, {{17, 0x90, 60, 99}});
    expect({{17, 0x90, 60, 99}, {17, 0x90, 64, 99}, {17, 0x90, 67, 99}});
    send(engine, {{31, 0x90, 60, 0}});
    expect({{31, 0x80, 60, 0}, {31, 0x80, 64, 0}, {31, 0x80, 67, 0}});
    send(engine, {{0, 0x91, 60, 80}, {1, 0x92, 62, 70}});
    CHECK(output.size == 9 && output.events[3].status == 0x80);
    send(engine, {{7, 0x82, 62, 0}});
    expect({{7, 0x80, 62, 0}, {7, 0x80, 66, 0}, {7, 0x80, 69, 0},
            {7, 0x90, 60, 80}, {7, 0x90, 64, 80}, {7, 0x90, 67, 80}});
    send(engine, {{8, 0x81, 60, 0}});
    CHECK(output.size == 3);

    // Repeated trigger is replaced; one release retires its channel/note identity.
    send(engine, {{0, 0x90, 60, 80}, {0, 0x90, 60, 90}, {1, 0x80, 60, 0}});
    CHECK(output.size == 12);
    send(engine, {{0, 0x80, 60, 0}});
    CHECK(output.size == 0);
    send(engine, {{0, 0x90, 60, 80}, {1, 0x90, 64, 90}, {2, 0x80, 60, 0}});
    CHECK(output.size == 9); // Releasing inactive trigger does not stop current chord.
    send(engine, {{3, 0xb8, 123, 0}});
    CHECK(output.size == 3);
    send(engine, {{4, 0x80, 64, 0}});
    CHECK(output.size == 0);

    for (int pitch = 0; pitch < 128; ++pitch)
    {
        send(engine, {{0, 0x9f, static_cast<std::uint8_t>(pitch), 127}});
        CHECK(output.size == 3);
        for (std::size_t i = 0; i < output.size; ++i)
            CHECK(output.events[i].note <= 127 && output.events[i].status == 0x90);
        const int root = pitch > 120 ? pitch - 12 : pitch;
        CHECK(output.events[0].note == root && output.events[2].note == root + 7);
        send(engine, {{0, 0x8f, static_cast<std::uint8_t>(pitch), 1}});
        CHECK(output.size == 3);
    }
    send(engine, {{0, 0xb0, 64, 127}, {1, 0xe0, 0, 64}, {2, 0x90, 200, 100}});
    CHECK(output.size == 0);
    send(engine, {{0, 0x90, 60, 90}});
    engine.process(nullptr, TriadProbe::maxInputEvents + 1, output);
    CHECK(output.size == 3);
    send(engine, {}, true);
    CHECK(output.size == 0);

    // Fill all 2048 channel/note identities, including repeated replacement at capacity.
    forbidAllocation = true;
    for (int id = 0; id < 2048; ++id)
    {
        const Event e {0, static_cast<std::uint8_t>(0x90 | (id / 128)),
                       static_cast<std::uint8_t>(id % 128), 100};
        engine.process(&e, 1, output);
    }
    forbidAllocation = false;
    send(engine, {{0, 0x90, 0, 100}});
    CHECK(output.size == 6);
    send(engine, {}, true);
    CHECK(output.size == 3);

    // Dense expansion with an initial panic stays within the reserved bound.
    send(engine, {{0, 0x90, 60, 90}});
    std::array<Event, TriadProbe::maxInputEvents> dense;
    for (std::size_t i = 0; i < dense.size(); ++i)
        dense[i] = {static_cast<int>(i), 0x90, static_cast<std::uint8_t>(i), 100};
    // Panic contributes 3, first trigger 3, remaining triggers 6 each = 192.
    engine.process(dense.data(), dense.size(), output, true);
    CHECK(output.size == 192 && output.size <= TriadProbe::maxOutputEvents);
    send(engine, {}, true);

    // Deterministic stress: every owned note-on must have exactly one note-off.
    std::array<int, 128> balance {};
    std::uint32_t seed = 0x12345678;
    auto account = [&] {
        CHECK(output.size <= TriadProbe::maxOutputEvents);
        for (std::size_t i = 0; i < output.size; ++i)
        {
            const auto e = output.events[i];
            balance[e.note] += e.status == 0x90 ? 1 : -1;
            CHECK(balance[e.note] >= 0 && balance[e.note] <= 1);
        }
    };
    forbidAllocation = true;
    for (int i = 0; i < 50000; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        const Event e {i % 257,
            static_cast<std::uint8_t>(((seed & 1) ? 0x90 : 0x80) | ((seed >> 8) & 15)),
            static_cast<std::uint8_t>((seed >> 16) & 127),
            static_cast<std::uint8_t>((seed >> 24) & 127)};
        engine.process(&e, 1, output, i % 997 == 0);
        account();
    }
    engine.process(nullptr, 0, output, true);
    account();
    forbidAllocation = false;
    for (auto count : balance) CHECK(count == 0);
    std::cout << "Engine: triads, offsets, priority, channels, retriggers, boundaries, panic, "
                 "overflow, full capacity and 50000-event allocation-guarded ownership stress passed\n";
}

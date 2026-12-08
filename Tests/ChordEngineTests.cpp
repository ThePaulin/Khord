#include "engine/ChordEngine.h"
#include "TestSupport.h"
#include <initializer_list>
#include <new>

static bool forbidAllocation = false;
void* operator new(std::size_t size)
{
    if (forbidAllocation) std::abort();
    if (auto* memory = std::malloc(size == 0 ? 1 : size)) return memory;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

using namespace khord;

int main()
{
    ChordEngine engine;
    ChordEngine::Output out;
    Settings config;
    config.mappings.count = 3;
    config.mappings.entries[0] = { 24, SwitchTarget::quality, int(Quality::minor), SwitchMode::latch };
    config.mappings.entries[1] = { 25, SwitchTarget::quality, int(Quality::sus4), SwitchMode::momentary };
    config.mappings.entries[2] = { 26, SwitchTarget::quality, int(Quality::augmented), SwitchMode::inherit };
    auto invalid = config;
    invalid.mappings.entries[1].note = 24;
    CHECK(!valid(invalid) && !engine.configure(invalid));
    CHECK(engine.configure(config));
    auto run = [&](std::initializer_list<Event> events, bool panic = false)
    {
        forbidAllocation = true;
        engine.process(events.begin(), events.size(), out, panic);
        forbidAllocation = false;
    };
    auto expect = [&](int status, std::initializer_list<int> notes)
    {
        CHECK(out.size == notes.size());
        std::size_t index = 0;
        for (auto note : notes)
        {
            CHECK(out.events[index].status == status && out.events[index].note == note);
            ++index;
        }
    };
    run({{0, 0x90, 24, 100}, {1, 0x80, 24, 0}});
    CHECK(out.size == 0);
    run({{5, 0x93, 60, 81}});
    expect(0x90, {60, 63, 67});
    CHECK(out.events[0].sample == 5 && out.events[0].velocity == 81);
    run({{0, 0x93, 60, 0}});
    expect(0x80, {60, 63, 67});

    run({{0, 0x90, 25, 100}, {1, 0x90, 26, 100}, {2, 0x91, 25, 100}, {3, 0x80, 25, 0}});
    CHECK(engine.effective().harmony.quality == Quality::sus4);
    run({{0, 0x81, 25, 0}});
    CHECK(engine.effective().harmony.quality == Quality::augmented);
    run({{0, 0x80, 26, 0}});
    CHECK(engine.effective().harmony.quality == Quality::minor);
    run({{0, 0x90, 25, 100}, {1, 0x90, 26, 100}, {2, 0x80, 25, 0}});
    CHECK(engine.effective().harmony.quality == Quality::augmented);
    run({{0, 0x80, 26, 0}});
    CHECK(engine.effective().harmony.quality == Quality::minor);

    config.sustain = true;
    config.voicing.autoBass = true;
    config.outputChannel = 12;
    CHECK(engine.configure(config));
    run({{0, 0x90, 60, 99}});
    expect(0x9b, {36, 60, 63, 67});
    run({{0, 0x90, 60, 0}, {1, 0xb0, 64, 0}});
    CHECK(out.size == 0);
    config.sustain = false;
    CHECK(engine.configure(config));
    run({});
    expect(0x8b, {36, 60, 63, 67});

    config.sustain = true;
    CHECK(engine.configure(config));
    run({{0, 0x90, 60, 99, true}, {1, 0x80, 60, 0, true}});
    expect(0x9b, {36, 60, 63, 67});
    run({{0, ChordEngine::releaseEditor, 0, 0, true}});
    expect(0x8b, {36, 60, 63, 67});
    config.sustain = false;
    config.voicing.autoBass = false;
    config.harmony.mode = Mode::diatonic;
    CHECK(engine.configure(config));
    run({{0, 0x90, 60, 100}});
    expect(0x9b, {60, 64, 67});
    run({{0, 0x90, 61, 100}});
    CHECK(out.size == 0 && engine.snapshot().rejected == 61);
    run({{2, 0x94, 62, 80}});
    CHECK(out.size == 6 && out.events[3].note == 62 && out.events[4].note == 65);
    run({{4, 0x84, 62, 0}});
    CHECK(out.size == 6 && out.events[3].note == 60);
    run({}, true);
    expect(0x8b, {60, 64, 67});
    run({{0, 0x80, 60, 0}});
    CHECK(out.size == 0);

    config = {};
    config.harmony.quality = Quality::dominant13;
    config.voicing.autoBass = true;
    config.voicing.smooth = true;
    CHECK(engine.configure(config));
    std::array<int, 128> balance {};
    auto account = [&]
    {
        for (std::size_t i = 0; i < out.size; ++i)
        {
            const auto e = out.events[i];
            CHECK(e.note < 128);
            if (i != 0) CHECK(e.sample >= out.events[i - 1].sample);
            balance[e.note] += e.status == 0x90 ? 1 : -1;
            CHECK(balance[e.note] >= 0 && balance[e.note] <= 1);
        }
    };
    for (int index = 0; index < 2048; ++index)
    {
        const auto channel = index / 128;
        const auto note = static_cast<std::uint8_t>(index % 128);
        run({{0, static_cast<std::uint8_t>(0x90 | channel), note, 100}});
        account();
    }
    run({{0, 0x90, 32, 110}, {0, 0x80, 32, 0}});
    account();
    engine.process(nullptr, ChordEngine::maxInputEvents + 1, out);
    account();
    for (auto count : balance) CHECK(count == 0);
    CHECK(engine.snapshot().trigger == -1);
    CHECK(engine.snapshot().pitches.size == 0);
}

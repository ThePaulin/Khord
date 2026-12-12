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
    expect(0xbb, {64});
    CHECK(out.events[0].sample == 1 && out.events[0].velocity == 0 && engine.snapshot().sustained);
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

    config = {};
    config.keyboardMode = KeyboardMode::singleOctave;
    CHECK(config.octaveMappings.count == qualityNames.size() + 7);
    for (std::size_t i = 0; i < qualityNames.size(); ++i)
    {
        const auto& mapping = config.octaveMappings.entries[i];
        CHECK(mapping.note == 36 + static_cast<int>(i) && mapping.target == SwitchTarget::quality);
        CHECK(mapping.value == static_cast<int>(i));
    }
    for (int i = 0; i < 7; ++i)
    {
        const auto& mapping = config.octaveMappings.entries[qualityNames.size() + i];
        CHECK(mapping.note == 60 + i && mapping.target == SwitchTarget::inversion && mapping.value == i);
    }
    invalid = config;
    invalid.octaveMappings.entries[0].note = 72;
    CHECK(!valid(invalid));
    {
        Keyswitches switches;
        auto momentary = config;
        momentary.octaveMappings.entries[qualityNames.size() + 1].mode = SwitchMode::momentary;
        switches.configure(momentary);
        CHECK(switches.consume(37, 1, true)); // Latched minor quality.
        CHECK(switches.consume(61, 1, true)); // Momentary first inversion.
        CHECK(switches.indicators()[37] == 2 && switches.indicators()[61] == 2);
        CHECK(switches.effective().harmony.quality == Quality::minor && switches.effective().voicing.inversion == 1);
        CHECK(switches.consume(61, 1, false));
        CHECK(switches.indicators()[37] == 2 && switches.indicators()[61] == 1);
        CHECK(switches.effective().harmony.quality == Quality::minor && switches.effective().voicing.inversion == 0);
    }
    CHECK(engine.configure(config));
    run({{0, 0x90, 24, 100}, {2, 0x90, 37, 100}, {3, 0x80, 37, 0}, {4, 0x90, 61, 100}});
    CHECK(out.size == 0 && engine.effective().harmony.quality == Quality::minor && engine.effective().voicing.inversion == 1);
    run({{0, 0x90, 62, 100, true}, {1, 0x90, 61, 100, true}, {2, 0x90, 84, 100, true}});
    CHECK(out.size == 0 && engine.effective().voicing.inversion == 1);
    config.transposeOctaves = 1;
    CHECK(engine.configure(config));
    run({{5, 0x90, 72, 99}});
    expect(0x90, {87, 91, 96});
    CHECK(engine.snapshot().trigger == 72);
    config.transposeOctaves = -1;
    CHECK(engine.configure(config));
    run({{0, 0x80, 72, 0}});
    expect(0x80, {87, 91, 96});
    run({{0, 0x90, 72, 90, true}});
    expect(0x90, {63, 67, 72});

    config.performance.mode = PerformanceMode::freePlay;
    config.performance.velocityPercent = 25;
    config.performance.humanTimeMs = 50;
    config.voicing.autoBass = true;
    config.sustain = true;
    CHECK(engine.configure(config));
    run({{0, 0x90, 58, 100}, {2, 0x93, 72, 71}, {5, 0x94, 76, 93}, {6, 0x90, 60, 100}});
    CHECK(out.size == 5); // Old chord releases, and two transposed input notes sound.
    CHECK(out.events[3].status == 0x93 && out.events[3].note == 60 && out.events[3].velocity == 71 && out.events[3].sample == 2);
    CHECK(out.events[4].status == 0x94 && out.events[4].note == 64 && out.events[4].velocity == 93 && out.events[4].sample == 5);
    CHECK(engine.snapshot().manualInputs[72] && engine.snapshot().manualOutputs[64]);
    config.transposeOctaves = 1;
    CHECK(engine.configure(config));
    run({{3, 0x83, 72, 45}, {4, 0x94, 76, 0}});
    CHECK(out.size == 2 && out.events[0].status == 0x83 && out.events[0].note == 60 && out.events[0].velocity == 45);
    CHECK(out.events[1].status == 0x94 && out.events[1].note == 64 && out.events[1].velocity == 0);
    config.transposeOctaves = maxTransposeOctaves;
    CHECK(engine.configure(config));
    run({{0, 0x90, 83, 77}});
    expect(0x90, {119});
    run({{0, 0x80, 83, 0}});
    expect(0x80, {119});
    config.transposeOctaves = minTransposeOctaves;
    CHECK(engine.configure(config));
    run({{0, 0x90, 72, 77}});
    expect(0x90, {0});
    run({{0, 0x80, 72, 0}});
    expect(0x80, {0});

    config.keyboardMode = KeyboardMode::full;
    config.mappings.count = 1;
    config.mappings.entries[0] = {60, SwitchTarget::inversion, 0, SwitchMode::latch};
    CHECK(engine.configure(config));
    run({{1, 0x90, 60, 68}, {2, 0x90, 60, 100, true}, {3, ChordEngine::releaseEditor, 0, 0, true}});
    expect(0x90, {60});
    CHECK(out.events[0].velocity == 68 && engine.snapshot().manualInputs[60]);
    run({{4, 0x80, 60, 17}});
    expect(0x80, {60});
    CHECK(out.events[0].velocity == 17 && !engine.snapshot().manualInputs[60]);

    for (int channel = 0; channel < 16; ++channel)
    {
        std::array<Event, maxManualInputEvents> noteOns {};
        for (std::size_t i = 0; i < noteOns.size(); ++i)
            noteOns[i] = {0, static_cast<std::uint8_t>(0x90 | channel), static_cast<std::uint8_t>(i), 80};
        forbidAllocation = true;
        engine.process(noteOns.data(), noteOns.size(), out);
        forbidAllocation = false;
        CHECK(out.size == noteOns.size());
    }
    run({}, true);
    CHECK(out.size == midiNoteAddresses);
    for (std::size_t i = 0; i < out.size; ++i)
        CHECK(out.events[i].status == (0x80 | (i / 128)) && out.events[i].note == i % 128);
}

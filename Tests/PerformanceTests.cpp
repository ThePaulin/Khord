#include "engine/ChordEngine.h"
#include "engine/Suggestions.h"
#include "TestSupport.h"

using namespace khord;

int main()
{
    ChordEngine engine;
    ChordEngine::Output out;
    engine.prepare(1000);
    Settings config;
    config.performance = {PerformanceMode::strumUp, 10, 50, 50, 0, 0};
    CHECK(engine.configure(config));
    engine.configureHistory({true, true, 2});
    auto run = [&](int samples, std::initializer_list<Event> events = {}, bool panic = false)
    { engine.process(events.begin(), events.size(), out, panic, samples); };

    run(8, {{3, 0x90, 60, 100}});
    CHECK(out.size == 1 && out.events[0].sample == 3 && out.events[0].note == 60 && out.events[0].velocity == 50);
    run(7);
    CHECK(out.size == 1 && out.events[0].sample == 5 && out.events[0].note == 64);
    run(15, {{4, 0x80, 60, 0}});
    CHECK(out.size == 2 && out.events[0].sample == 4 && out.events[1].status == 0x80);
    const auto captured = engine.historySnapshot();
    CHECK(captured.count == 1 && captured.entries[0].notes.size == 3 && captured.entries[0].velocity == 50);
    CHECK(captured.entries[0].timed && captured.entries[0].heldMs == 16);

    run(30, {{2, ChordEngine::replayHistory, 0, 0, true, captured.entries[0].id}});
    CHECK(out.size == 6 && out.events[0].sample == 2 && out.events[3].sample == 18);
    CHECK(out.events[2].note == 67 && out.events[2].velocity == 50);
    CHECK(engine.historySnapshot().count == 1);

    config.performance.mode = PerformanceMode::arpDown;
    CHECK(engine.configure(config));
    run(10, {{0, 0x90, 62, 100}});
    CHECK(out.size == 2 && out.events[0].note == 69 && out.events[1].sample == 5);
    run(16, {{10, 0x80, 62, 0}});
    CHECK(out.size == 2 && out.events[0].sample == 0 && out.events[0].note == 66);
    CHECK(out.events[1].sample == 5 && out.events[1].status == 0x80);
    run(50);
    CHECK(out.size == 0);

    config.performance.mode = PerformanceMode::strumDown;
    config.performance.humanTimeMs = 8;
    config.performance.humanVelocity = 9;
    CHECK(engine.configure(config));
    auto randomized = [&]
    {
        engine.seed(77);
        run(50, {{0, 0x90, 60, 120}});
        CHECK(out.size == 3 && out.events[0].note == 67 && out.events[2].note == 60);
        for (std::size_t i = 0; i < out.size; ++i)
            CHECK(out.events[i].velocity >= 51 && out.events[i].velocity <= 69 && out.events[i].sample <= 28);
        return out;
    };
    const auto first = randomized();
    run(1, {}, true);
    CHECK(out.size == 3);
    const auto second = randomized();
    for (std::size_t i = 0; i < first.size; ++i)
        CHECK(first.events[i].sample == second.events[i].sample && first.events[i].velocity == second.events[i].velocity);
    CHECK(engine.historySnapshot().count == 2);

    engine.configureHistory({true, false, 1});
    run(8, {{0, 0x90, 64, 100}}, true);
    CHECK(engine.historySnapshot().count == 1 && !engine.historySnapshot().entries[0].timed);
    run(200, {}, true);
    CHECK(engine.snapshot().generated.size == 0);
    const auto suggestions = suggest(config.harmony, config.voicing, 60, {});
    for (const auto& suggestion : suggestions) CHECK(suggestion.root >= 0 && suggestion.root != 60);
    run(40);
    CHECK(out.size == 0);
    run(40, {{0, ChordEngine::suggestOn, static_cast<std::uint8_t>(suggestions[0].root), 100, true,
               static_cast<unsigned>(suggestions[0].quality)}});
    CHECK(out.size == 3 && engine.snapshot().trigger == suggestions[0].root);
    run(8, {{2, ChordEngine::releaseEditor, 0, 0, true}});
    CHECK(out.size == 3 && out.events[0].sample == 2);
}

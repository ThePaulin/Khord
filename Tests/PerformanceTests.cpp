#include "engine/ChordEngine.h"
#include "engine/Suggestions.h"
#include "TestSupport.h"

using namespace khord;

static void testDivisi()
{
    ChordEngine engine;
    ChordEngine::Output out;
    engine.prepare(1000);
    Settings settings;
    settings.divisi = true;
    settings.outputChannel = 11;
    settings.voicing.inversion = 1;
    settings.voicing.autoBass = true;
    const std::array pitches {36, 64, 67, 72};
    const Event press {0, 0x94, 60, 100}, release {0, 0x84, 60, 0};
    for (auto harmony : {Mode::free, Mode::guided, Mode::diatonic})
        for (auto style : {PerformanceMode::block, PerformanceMode::strumUp, PerformanceMode::strumDown,
                           PerformanceMode::arpUp, PerformanceMode::arpDown})
        {
            settings.harmony.mode = harmony;
            settings.performance = {style, 10, 50, 100, 0, 0};
            CHECK(engine.configure(settings, true));
            engine.process(&press, 1, out, false, 40);
            const bool arp = style == PerformanceMode::arpUp || style == PerformanceMode::arpDown;
            const bool down = style == PerformanceMode::arpDown || style == PerformanceMode::strumDown;
            CHECK(out.size == (arp ? 8 : 4));
            for (int i = 0; i < 4; ++i)
            {
                const auto index = down ? i : 3 - i;
                const auto pitch = pitches[3 - index];
                const auto& on = out.events[arp ? 2 * i : i];
                CHECK(on.status == (0x90 | index) && on.note == pitch && on.velocity == 100);
                CHECK(on.sample == (style == PerformanceMode::block ? 0 : i * 10));
                if (arp)
                {
                    const auto& off = out.events[2 * i + 1];
                    CHECK(off.status == (0x80 | index) && off.note == pitch && off.sample == i * 10 + 5);
                }
            }
            engine.process(&release, 1, out);
            CHECK(out.size == (arp ? 0 : 4));
            for (std::size_t i = 0; i < out.size; ++i)
            {
                const auto index = down ? i : 3 - i;
                CHECK(out.events[i].status == (0x80 | index) && out.events[i].note == pitches[3 - index]);
            }
        }

    settings.performance.mode = PerformanceMode::block;
    CHECK(engine.configure(settings));
    const Suggestion choice {60, Quality::major};
    const Event suggestion {0, ChordEngine::suggestOn, 60, 91, true, choice.commandArgument()};
    engine.process(&suggestion, 1, out);
    CHECK(out.size == 4);
    for (std::size_t i = 0; i < out.size; ++i)
        CHECK(out.events[i].note == pitches[i] && out.events[i].status == 0x93 - i);
    const auto history = engine.historySnapshot();
    CHECK(history.count != 0);
    const Event replay {0, ChordEngine::replayHistory, 0, 0, true, history.entries[history.count - 1].id};
    engine.process(&replay, 1, out);
    CHECK(out.size == 8);
    for (std::size_t i = 0; i < 4; ++i)
    {
        CHECK(out.events[i].note == pitches[i] && out.events[i].status == 0x83 - i);
        CHECK(out.events[i + 4].note == pitches[i] && out.events[i + 4].status == 0x93 - i);
    }
    engine.process(nullptr, 0, out, true);

    settings.performance.mode = PerformanceMode::freePlay;
    CHECK(engine.configure(settings));
    const auto run = [&](std::initializer_list<Event> events, std::initializer_list<Event> expected)
    {
        CHECK(engine.process(events.begin(), events.size(), out, false, 16));
        CHECK(out.size == expected.size());
        std::size_t i = 0;
        for (const auto& event : expected)
        {
            const auto& actual = out.events[i++];
            CHECK(actual.sample == event.sample && actual.status == event.status
                && actual.note == event.note && actual.velocity == event.velocity);
        }
    };
    run({{7, 0x95, 62, 90}, {7, 0x90, 64, 100, true}, {7, 0x9e, 60, 80}},
        {{7, 0x92, 60, 80}, {7, 0x91, 62, 90}, {7, 0x90, 64, 100}});
    run({{2, 0x93, 62, 55}, {3, 0x85, 62, 40}}, {});
    run({{4, ChordEngine::releaseEditor, 0, 0, true}},
        {{4, 0x82, 60, 0}, {4, 0x81, 62, 0}, {4, 0x80, 64, 0}, {4, 0x91, 60, 80}, {4, 0x90, 62, 90}});
    run({{5, 0x93, 62, 0}}, {{5, 0x81, 60, 0}, {5, 0x90, 62, 0}, {5, 0x90, 60, 80}});
    settings.divisi = false;
    CHECK(engine.configure(settings));
    run({{1, 0x9e, 61, 80}}, {{0, 0x80, 60, 0}, {1, 0x9e, 61, 80}});

    // When more than 16 pitches are held, the lowest pitches share channel 16.
    settings.divisi = true;
    CHECK(engine.configure(settings));
    std::array<Event, 17> wideChord {};
    for (std::size_t i = 0; i < wideChord.size(); ++i)
        wideChord[i] = {0, 0x90, static_cast<std::uint8_t>(60 + i), 90};
    CHECK(engine.process(wideChord.data(), wideChord.size(), out));
    CHECK(out.size == 18 && out.events[0].status == 0x8e && out.events[0].note == 61);
    CHECK(out.events[1].status == 0x9f && out.events[2].status == 0x9f && out.events[17].status == 0x90);

    // A pathological burst must end all sounding notes within the event budget.
    std::array<Event, maxManualInputEvents> burst {};
    for (std::size_t i = 0; i < burst.size(); ++i)
        burst[i] = {static_cast<int>(i), static_cast<std::uint8_t>(i % 2 ? 0x80 : 0x90), 77, 90};
    CHECK(!engine.process(burst.data(), burst.size(), out));
    CHECK(out.size <= midiNoteAddresses);
    CHECK(!engine.snapshot().manualOutputs[60]);
    run({{2, 0x9f, 64, 91}}, {{2, 0x90, 64, 91}});
}

static void testMoods()
{
    Settings settings;
    auto& harmony = settings.harmony;
    harmony.mode = Mode::diatonic;
    const auto calm = [&] { harmony.mood = Mood::calm; return suggest(harmony, settings.voicing, 60, {}); }();
    harmony.mood = Mood::bright;
    const auto bright = suggest(harmony, settings.voicing, 60, {});
    CHECK(calm.front().root != bright.front().root);

    for (auto mode : {Mode::free, Mode::guided, Mode::diatonic})
        for (int scale = 0; scale < static_cast<int>(Scale::count); ++scale)
            for (auto mood : {Mood::calm, Mood::bright, Mood::melancholy, Mood::tense})
            {
                Harmony selected {4, static_cast<Scale>(scale), mode, Quality::major9, mood};
                const auto choices = suggest(selected, settings.voicing, 64, {});
                int departures = 0;
                for (const auto& choice : choices)
                {
                    const auto chord = suggestionChord(selected, choice);
                    CHECK(chord.root >= 0);
                    bool chromatic = false;
                    for (std::size_t i = 0; i < chord.intervals.size; ++i)
                        chromatic |= !inScale((chord.root + chord.intervals.notes[i]) % 12, selected);
                    CHECK(chromatic == leavesHome(choice.kind));
                    if (chromatic)
                    {
                        ++departures;
                        const auto returns = suggest(selected, settings.voicing, choice.root, {}, choice.kind);
                        CHECK(returns.front().kind == SuggestionKind::home && returns.front().root % 12 == selected.tonic);
                        for (const auto& landing : returns) CHECK(!leavesHome(landing.kind));
                    }
                    else if (mode == Mode::diatonic) CHECK(chord.intervals.size == 5);
                }
                CHECK(departures <= 1);
                if (mood == Mood::calm || mood == Mood::bright) CHECK(departures == 0);
            }

    harmony.mood = Mood::melancholy;
    const auto melancholy = suggest(harmony, settings.voicing, 60, {});
    CHECK(melancholy.back().kind == SuggestionKind::borrowed);
    harmony.mood = Mood::tense;
    const auto tense = suggest(harmony, settings.voicing, 60, {});
    const auto secondary = tense.back();
    CHECK(secondary.kind == SuggestionKind::secondaryDominant && secondary.root == 62);

    ChordEngine engine;
    ChordEngine::Output out;
    CHECK(engine.configure(settings));
    auto play = [&](const Suggestion& choice, bool pressed)
    {
        const Event event {0, pressed ? ChordEngine::suggestOn : ChordEngine::suggestOff,
                           static_cast<std::uint8_t>(choice.root), 100, true, choice.commandArgument()};
        engine.process(&event, 1, out);
    };
    play(secondary, true);
    CHECK(out.size == 4 && out.events[0].note == 62 && out.events[1].note == 66 && out.events[3].note == 72);
    play(secondary, false);
    CHECK(out.size == 4 && out.events[1].status == 0x80 && out.events[1].note == 66);
    const auto departed = engine.snapshot();
    CHECK(departed.trigger < 0 && departed.lastPlayedRoot == 62 && departed.departure == secondary.kind);
    CHECK(sameSuggestionHome(engine.effective().harmony, harmony));

    const auto returns = suggest(harmony, settings.voicing, departed.lastPlayedRoot, departed.previousHarmony, departed.departure);
    CHECK(returns[0].kind == SuggestionKind::home && returns[0].root == 60 && returns[1].root == 67);
    play(returns[0], true);
    CHECK(out.size == 3 && out.events[0].note == 60 && out.events[1].note == 64 && out.events[2].note == 67);
    CHECK(!leavesHome(engine.snapshot().departure));
    play(returns[0], false);
    play(secondary, true);
    harmony.tonic = 4;
    CHECK(engine.configure(settings));
    CHECK(!leavesHome(engine.snapshot().departure));
    play(secondary, false);
    CHECK(out.size == 4 && engine.snapshot().trigger < 0);
}

int main()
{
    testDivisi();
    testMoods();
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

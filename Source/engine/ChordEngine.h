#pragma once

#include "Keyswitches.h"
#include "History.h"

namespace khord
{
struct ChordSnapshot
{
    Pitches pitches;
    Pitches generated;
    int trigger = -1;
    int rejected = -1;
    int velocity = 0;
    Quality quality = Quality::major;
    bool diatonic = false;
    bool sustained = false;
    std::array<std::uint8_t, 128> switches {};
};

class ChordEngine
{
public:
    static constexpr std::size_t maxInputEvents = khord::maxInputEvents;
    static constexpr std::size_t maxOutputEvents = EventOutput::capacity;
    using Output = EventOutput;
    enum UiCommand : std::uint8_t { suggestOff = 0xf0, suggestOn, replayHistory, clearHistory, releaseEditor = 0xff };

    // Owner-thread API. Pass ordered input and handle over-capacity as a panic.
    bool configure(const Settings&, bool recall = false) noexcept;
    void process(const Event*, std::size_t, Output&, bool panicRequested = false, int samples = 0) noexcept;
    void prepare(double rate) noexcept { scheduler.sampleRate(rate); }
    void seed(std::uint32_t value) noexcept { scheduler.seed(value); }
    void configureHistory(HistoryOptions options) noexcept { history.configure(options); }
    std::uint32_t historyRevision() const noexcept { return history.generation(); }
    HistorySnapshot historySnapshot() const noexcept { return history.snapshot(); }
    Settings effective() const noexcept { return switches.effective(); }
    ChordSnapshot snapshot() const noexcept;

private:
    static constexpr int midiCapacity = 16 * 128;
    static constexpr int heldCapacity = midiCapacity + 2 * 128; // Keyboard and suggestions use separate sources.
    using Clock = PerformanceScheduler::Clock;
    struct Held
    {
        VoicedChord chord;
        Quality quality = Quality::major;
        std::int16_t before = -1, after = -1;
        std::uint8_t velocity = 0;
        bool diatonic = false;
        bool fromUi = false;
    };

    void releaseUi(int sample, Output&) noexcept;
    void releaseCurrent(int sample, Output&) noexcept;
    void remove(int id) noexcept;
    void push(int id, const Held&) noexcept;
    void handle(const Event&, Output&) noexcept;
    void start(int note, const Held&, int sample, Output&, bool audition = false) noexcept;
    void advance(Clock until, std::size_t& budget, Output&) noexcept;
    void replay(std::uint32_t id, int sample, Output&) noexcept;
    void replayNext(int sample, Output&) noexcept;
    void stopReplay() noexcept { replayAt = PerformanceScheduler::never; }
    void stop(int sample, Output&) noexcept;
    void panic(int sample, Output&) noexcept;

    Settings settings;
    Keyswitches switches;
    std::array<Held, heldCapacity> held {};
    int last = -1;
    int rejected = -1;
    Pitches previous;
    ChordSnapshot active;
    PerformanceScheduler scheduler;
    History history;
    HistorySnapshot playback;
    Clock blockStart = 0, now = 0, replayAt = PerformanceScheduler::never, replayOnset = 0;
    std::size_t replayIndex = 0;
    bool replayOff = false, activeUi = false, flush = false;
};
}

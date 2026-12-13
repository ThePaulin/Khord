#pragma once

#include "Keyswitches.h"
#include "History.h"
#include "Suggestions.h"

namespace khord
{
enum class HistoryPlayback { idle, playing, paused };

struct ChordSnapshot
{
    Pitches pitches;
    Pitches generated;
    Pitches previousHarmony;
    Harmony suggestionHome;
    int trigger = -1;
    int lastPlayedRoot = -1;
    int rejected = -1;
    int velocity = 0;
    Quality quality = Quality::major;
    SuggestionKind departure = SuggestionKind::standard;
    bool diatonic = false;
    bool sustained = false;
    Progression progression;
    int progressionPlayed = 0;
    HistoryPlayback historyPlayback = HistoryPlayback::idle;
    std::array<std::uint8_t, 128> switches {};
    std::array<bool, 128> manualInputs {}, manualOutputs {};
};

class ChordEngine
{
public:
    static constexpr std::size_t maxInputEvents = khord::maxInputEvents;
    static constexpr std::size_t maxOutputEvents = EventOutput::capacity;
    using Output = EventOutput;
    enum UiCommand : std::uint8_t
    {
        suggestOff = 0xf0, suggestOn, replayHistory, clearHistory, midiControl, toggleHistoryPlayback, releaseEditor = 0xff
    };

    // Owner-thread API. Pass ordered input and handle over-capacity as a panic.
    bool configure(const Settings&, bool recall = false) noexcept;
    // Returns false if the note input budget was exceeded or the input was unreadable.
    bool process(const Event*, std::size_t, Output&, bool panicRequested = false, int samples = 0) noexcept;
    void prepare(double rate) noexcept { scheduler.sampleRate(rate); }
    void seed(std::uint32_t value) noexcept { scheduler.seed(value); }
    void configureHistory(HistoryOptions options) noexcept { history.configure(options); }
    std::uint32_t historyRevision() const noexcept { return history.generation(); }
    HistorySnapshot historySnapshot() const noexcept { return history.snapshot(); }
    void resetProgression() noexcept { progressionPlayed = 0; }
    Settings effective() const noexcept { return switches.effective(); }
    const Settings& baseSettings() const noexcept { return settings; }
    ChordSnapshot snapshot() const noexcept;

private:
    static constexpr int midiCapacity = midiNoteAddresses;
    static constexpr int manualCapacity = midiCapacity + 128;
    static constexpr int heldCapacity = midiCapacity + 2 * 128; // Keyboard and suggestions use separate sources.
    using Clock = PerformanceScheduler::Clock;
    struct Held
    {
        VoicedChord chord;
        Quality quality = Quality::major;
        SuggestionKind departure = SuggestionKind::standard;
        unsigned homeRevision = 0;
        std::int16_t before = -1, after = -1;
        std::uint8_t velocity = 0;
        bool diatonic = false;
        bool fromUi = false;
    };
    struct ManualVoice
    {
        std::uint8_t channel = 0, velocity = 0;
        std::uint8_t releaseType = 0x80, releaseVelocity = 0;
        bool retrigger = false;
    };

    void releaseUi(int sample, Output&) noexcept;
    void releaseCurrent(int sample, Output&) noexcept;
    void remove(int id) noexcept;
    void push(int id, const Held&) noexcept;
    void handle(const Event&, Output&) noexcept;
    void manualNote(const Event&, int id, int inputChannel, bool pressed, Output&) noexcept;
    void releaseManual(int id, int sample, int type, int velocity, Output&) noexcept;
    bool syncManualDivisi(int sample, std::size_t& budget, Output&) noexcept;
    void start(int note, const Held&, int sample, Output&, bool audition = false) noexcept;
    void applyMidiControl(const Event&, Output&) noexcept;
    void applySettings(const Settings&, bool recall) noexcept;
    void advance(Clock until, std::size_t& budget, Output&) noexcept;
    void replay(std::uint32_t id, int sample, Output&) noexcept;
    void toggleReplay(int sample, Output&) noexcept;
    void soundReplayChord(int sample, Output&) noexcept;
    void replayNext(int sample, Output&) noexcept;
    void stopReplay() noexcept { replayAt = replayPausedAt = PerformanceScheduler::never; }
    void stop(int sample, Output&) noexcept;
    void panic(int sample, Output&) noexcept;

    Settings settings;
    Keyswitches switches;
    // Source addresses include the editor. Manual Divisi uses shared pitch
    // ownership on channel 1 before mapping the pitches to their output channels.
    std::array<std::uint16_t, manualCapacity> manualDestinations {};
    std::array<std::uint16_t, midiCapacity> manualOwners {};
    std::array<ManualVoice, 128> manualVoices {};
    int manualActive = 0;
    bool manualDivisi = false, manualDivisiDirty = false;
    std::array<Held, heldCapacity> held {};
    int last = -1;
    int rejected = -1;
    int progressionPlayed = 0;
    int pendingKeyboard = -1, pendingStyle = -1, pendingDivisi = -1;
    unsigned homeRevision = 0;
    Pitches previous;
    ChordSnapshot active;
    PerformanceScheduler scheduler;
    History history;
    HistorySnapshot playback;
    Clock blockStart = 0, now = 0, replayAt = PerformanceScheduler::never, replayOnset = 0;
    Clock replayPausedAt = PerformanceScheduler::never;
    std::size_t replayIndex = 0;
    bool replayOff = false, activeUi = false, flush = false;
};
}

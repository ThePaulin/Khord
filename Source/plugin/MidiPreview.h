#pragma once

#include "OrchestrationMidi.h"
#include "RealtimeMailbox.h"
#include "engine/MidiEvent.h"
#include <cstdint>

namespace khord::preview
{
inline constexpr int score = 8, firstSolo = 9;

enum class Mode { stopped, playing, paused };

struct Position
{
    int source = -1;
    std::int64_t bar = 1;
    int beat = 1;
    double tick = 0;
    Mode mode = Mode::stopped;
};

struct Plan
{
    struct Tempo { double tick, seconds, secondsPerTick; };
    struct Meter { double tick, beatTicks; std::int64_t bar; int beats; };
    struct Cue { double seconds; int address; std::uint8_t velocity; };
    struct Span { double start, end; std::uint8_t velocity; };
    struct Voice { int address; std::size_t begin, end; };

    std::vector<Tempo> tempos;
    std::vector<Meter> meters;
    std::vector<Cue> cues;
    std::vector<Span> spans;
    std::vector<Voice> voices;
    unsigned generation = 0;
    double duration = 0;
    int source = -1;
    int startTick = 0;
    bool continueScore = false;

    double secondsAt(double tick) const noexcept;
    Position position(double seconds, Mode mode) const noexcept;
};

struct Lane
{
    const std::vector<orchestration::Note>& notes;
    int channel;
};

Plan prepare(const orchestration::Sketch&, int ticksPerQuarter, int endTick, int source,
             const std::vector<Lane>&);
juce::String positionText(const Position&);

class Player
{
public:
    static constexpr std::size_t addresses = 16 * 128;
    void play(Plan, bool continueScore = false, int startTick = 0, Mode startMode = Mode::playing);
    Position intent() noexcept;
    void pause() noexcept;
    void resume() noexcept;
    void stop() noexcept;
    void stopPage(bool palette) noexcept;
    Position read() noexcept;

    std::size_t render(int samples, double rate, bool cancel, Event* events, std::size_t capacity) noexcept;

private:
    void setMode(Mode) noexcept;
    void release(Event*, std::size_t&, std::size_t) noexcept;
    static Event noteEvent(int sample, int address, std::uint8_t velocity) noexcept;

    RealtimeMailbox<Plan> incoming;
    struct Snapshot { Position position; unsigned command = 0; };
    RealtimeMailbox<Snapshot> positions;
    std::atomic<unsigned> command {0}; // Upper bits identify the plan, lower bits carry Mode.
    int requestedSource = -1;
    unsigned nextId = 0, currentId = 0, cancelledId = 0;
    Plan plan;
    Snapshot lastRead;
    Mode mode = Mode::stopped;
    double elapsed = 0;
    std::size_t cursor = 0, scan = addresses;
    bool releasing = false, chasing = false;
    std::array<std::uint8_t, addresses> held {}, sounding {};
};
}

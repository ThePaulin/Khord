#include "MidiPreview.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace khord::preview
{
namespace
{
template <typename Entry, typename Key>
const Entry& entryAt(const std::vector<Entry>& entries, double value, Key key) noexcept
{
    return *std::prev(std::upper_bound(entries.begin(), entries.end(), value,
        [key](double at, const Entry& entry) { return at < key(entry); }));
}

constexpr unsigned modeMask = 3;
}

double Plan::secondsAt(double tick) const noexcept
{
    const auto& tempo = entryAt(tempos, tick, [](const Tempo& t) { return t.tick; });
    return tempo.seconds + (tick - tempo.tick) * tempo.secondsPerTick;
}

Position Plan::position(double seconds, Mode mode) const noexcept
{
    if (mode == Mode::stopped) return {};
    const auto& tempo = entryAt(tempos, seconds, [](const Tempo& t) { return t.seconds; });
    const auto tick = tempo.tick + (seconds - tempo.seconds) / tempo.secondsPerTick;
    const auto& meter = entryAt(meters, tick + 1e-7, [](const Meter& m) { return m.tick; });
    const auto beats = static_cast<std::int64_t>(std::max(0.0, (tick - meter.tick + 1e-7) / meter.beatTicks));
    return {source, meter.bar + beats / meter.beats, 1 + static_cast<int>(beats % meter.beats), tick, mode};
}

Plan prepare(const orchestration::Sketch& sketch, int quarter, int endTick, int source,
             const std::vector<Lane>& lanes)
{
    Plan plan;
    plan.source = source;
    plan.tempos.push_back({0, 0, 0.5 / quarter});
    plan.meters.push_back({0, double(quarter), 1, 4});
    for (const auto* event : sketch.conductor)
    {
        const auto& message = event->message;
        const double tick = std::round(message.getTimeStamp() * quarter / sketch.ticksPerQuarter);
        if (message.isTempoMetaEvent() && message.getMetaEventLength() == 3
            && message.getTempoSecondsPerQuarterNote() > 0)
        {
            const auto previous = plan.tempos.back();
            if (previous.tick == tick) plan.tempos.pop_back();
            plan.tempos.push_back({tick, previous.seconds + (tick - previous.tick) * previous.secondsPerTick,
                                   message.getTempoSecondsPerQuarterNote() / quarter});
        }
        if (message.isTimeSignatureMetaEvent() && message.getMetaEventLength() == 4
            && message.getMetaEventData()[1] <= 7)
        {
            int beats = 0, denominator = 0;
            message.getTimeSignatureInfo(beats, denominator);
            if (beats <= 0) continue;
            const auto previous = plan.meters.back();
            if (previous.tick == tick) plan.meters.pop_back();
            const auto bars = static_cast<std::int64_t>(std::ceil((tick - previous.tick) / (previous.beats * previous.beatTicks)));
            plan.meters.push_back({tick, quarter * 4.0 / denominator, previous.bar + bars, beats});
        }
    }

    struct Interval { int address; orchestration::Note note; };
    std::vector<Interval> intervals;
    for (const auto& lane : lanes)
        for (const auto& note : lane.notes)
            intervals.push_back({(lane.channel - 1) * 128 + note.pitch, note});
    std::stable_sort(intervals.begin(), intervals.end(), [](const Interval& a, const Interval& b)
    {
        return std::tie(a.address, a.note.start) < std::tie(b.address, b.note.start);
    });
    plan.cues.reserve(intervals.size() * 2);
    for (std::size_t i = 0; i < intervals.size();)
    {
        auto [address, note] = intervals[i++];
        // MIDI has one sounding note per channel and pitch. Merge overlaps on that address.
        while (i < intervals.size() && intervals[i].address == address && intervals[i].note.start < note.end)
            note.end = std::max(note.end, intervals[i++].note.end);
        endTick = std::max(endTick, note.end);
        const auto start = plan.secondsAt(note.start);
        const auto end = plan.secondsAt(note.end);
        const auto velocity = static_cast<std::uint8_t>(note.velocity);
        plan.cues.push_back({start, address, velocity});
        plan.cues.push_back({end, address, 0});
        if (plan.voices.empty() || plan.voices.back().address != address)
            plan.voices.push_back({address, plan.spans.size(), plan.spans.size()});
        plan.spans.push_back({start, end, velocity});
        ++plan.voices.back().end;
    }
    std::sort(plan.cues.begin(), plan.cues.end(), [](const auto& a, const auto& b)
    {
        // Release before reattacking at the same musical position.
        return std::make_tuple(a.seconds, a.velocity != 0, a.address)
             < std::make_tuple(b.seconds, b.velocity != 0, b.address);
    });
    plan.duration = plan.secondsAt(endTick);
    return plan;
}

juce::String positionText(const Position& position)
{
    return "Bar " + juce::String(static_cast<juce::int64>(position.bar)) + "  Beat " + juce::String(position.beat);
}

void Player::play(Plan next, bool continueScore, int startTick, Mode startMode)
{
    // Publish the plan before the command. The command identifies the slot's
    // intended generation even if the UI replaces it again mid-callback.
    if (continueScore)
    {
        const auto current = intent();
        if (current.source >= score && current.mode == Mode::paused) startMode = Mode::paused;
    }
    nextId = (nextId + modeMask + 1) & ~modeMask;
    if (nextId == 0) nextId = modeMask + 1;
    requestedSource = next.source;
    next.generation = nextId;
    next.continueScore = continueScore;
    next.startTick = startTick;
    incoming.publishSwap(next);
    command.store(nextId | static_cast<unsigned>(startMode), std::memory_order_release);
}

void Player::setMode(Mode next) noexcept
{
    command.store(nextId | static_cast<unsigned>(next), std::memory_order_release);
}

void Player::pause() noexcept { setMode(Mode::paused); }
void Player::resume() noexcept { setMode(Mode::playing); }
void Player::stop() noexcept { setMode(Mode::stopped); }

void Player::stopPage(bool palette) noexcept
{
    if (requestedSource >= 0 && (requestedSource < score) == palette) stop();
}

Position Player::read() noexcept
{
    positions.take(lastRead);
    return lastRead.position;
}

Position Player::intent() noexcept
{
    auto position = read();
    const auto request = command.load(std::memory_order_acquire);
    if (lastRead.command == request) return position;
    // The command can arrive before the processor publishes its next block.
    if (position.source != requestedSource) position = {};
    position.source = requestedSource;
    position.mode = static_cast<Mode>(request & modeMask);
    if (position.mode == Mode::stopped) return {};
    return position;
}

Event Player::noteEvent(int sample, int address, std::uint8_t velocity) noexcept
{
    return {sample, static_cast<std::uint8_t>((velocity ? 0x90 : 0x80) | (address / 128)),
            static_cast<std::uint8_t>(address % 128), velocity};
}

void Player::release(Event* events, std::size_t& count, std::size_t capacity) noexcept
{
    for (; scan < addresses; ++scan)
    {
        if (!sounding[scan]) continue;
        if (count == capacity) return;
        events[count++] = noteEvent(0, static_cast<int>(scan), 0);
        sounding[scan] = 0;
    }
    releasing = false;
    scan = 0;
}

std::size_t Player::render(int samples, double rate, bool cancel, Event* events, std::size_t capacity) noexcept
{
    const auto request = command.load(std::memory_order_acquire);
    const auto id = request & ~modeMask;
    const auto target = static_cast<Mode>(request & modeMask);
    bool newPlan = false, continuing = false;
    if (id != currentId)
    {
        const bool scoreActive = mode != Mode::stopped && plan.source >= score;
        if (plan.generation != id) incoming.takeSwap(plan);
        if (plan.generation == id)
        {
            currentId = id;
            newPlan = true;
            continuing = scoreActive && plan.continueScore && !cancel;
            if (!continuing) elapsed = std::clamp(plan.secondsAt(plan.startTick), 0.0, plan.duration);
            held.fill(0);
            const auto seek = elapsed - 0.5 / rate;
            cursor = static_cast<std::size_t>(std::lower_bound(plan.cues.begin(), plan.cues.end(), seek,
                [](const Plan::Cue& cue, double at) { return cue.seconds < at; }) - plan.cues.begin());
            if (continuing || plan.startTick > 0)
                for (const auto& voice : plan.voices)
                {
                    const auto first = plan.spans.begin() + static_cast<std::ptrdiff_t>(voice.begin);
                    const auto last = plan.spans.begin() + static_cast<std::ptrdiff_t>(voice.end);
                    const auto after = std::lower_bound(first, last, seek,
                        [](const Plan::Span& span, double at) { return span.start < at; });
                    if (after != first && (after - 1)->end > seek)
                        held[static_cast<std::size_t>(voice.address)] = (after - 1)->velocity;
                }
        }
    }
    if (cancel || newPlan || (mode == Mode::playing && (target != Mode::playing || id != currentId)))
    {
        if (!releasing) scan = 0;
        releasing = true;
        chasing = false;
    }
    if (cancel) cancelledId = id;
    if (id == cancelledId || target == Mode::stopped || id != currentId)
        mode = Mode::stopped;
    else if (newPlan || mode != Mode::stopped)
    {
        if (target == Mode::playing && (continuing || (newPlan ? plan.startTick > 0 : mode == Mode::paused)))
        {
            chasing = true;
            if (!releasing) scan = 0;
        }
        mode = target;
    }

    std::size_t count = 0;
    if (releasing) release(events, count, capacity);
    if (mode == Mode::playing && !releasing)
    {
        if (chasing)
        {
            for (; scan < addresses; ++scan)
            {
                if (!held[scan]) continue;
                if (count == capacity) break;
                events[count++] = noteEvent(0, static_cast<int>(scan), held[scan]);
                sounding[scan] = held[scan];
            }
            chasing = scan != addresses;
        }
        if (!chasing)
        {
            const double end = elapsed + samples / rate;
            for (; cursor < plan.cues.size(); ++cursor)
            {
                const auto& cue = plan.cues[cursor];
                const double offset = (cue.seconds - elapsed) * rate;
                if (offset >= samples - 0.5) break;
                if (!cue.velocity && !held[static_cast<std::size_t>(cue.address)]) continue;
                if (count == capacity)
                {
                    // Protect live output and release every preview note already sent.
                    cancelledId = currentId;
                    mode = Mode::stopped;
                    releasing = true;
                    scan = 0;
                    break;
                }
                events[count++] = noteEvent(static_cast<int>(std::lround(std::max(0.0, offset))),
                                            cue.address, cue.velocity);
                sounding[cue.address] = held[cue.address] = cue.velocity;
            }
            elapsed = std::min(end, plan.duration);
            if (cursor == plan.cues.size() && end >= plan.duration) mode = Mode::stopped;
        }
    }
    positions.publish({plan.position(elapsed, mode), request});
    return count;
}
}

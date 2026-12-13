#include "ChordEngine.h"

#include <algorithm>

namespace khord
{
bool ChordEngine::configure(const Settings& next, bool recall) noexcept
{
    if (!valid(next)) return false;
    applySettings(next, recall);
    return true;
}

void ChordEngine::applySettings(const Settings& next, bool recall) noexcept
{
    if (recall || settings.progression.enabled != next.progression.enabled
        || settings.progression.length != next.progression.length || settings.freePlay() != next.freePlay())
        resetProgression();
    flush = flush || recall || settings.keyboardMode != next.keyboardMode || settings.freePlay() != next.freePlay()
        || settings.divisi != next.divisi || !(settings.activeMappings() == next.activeMappings())
        || settings.inputChannel != next.inputChannel;
    if (recall || !sameSuggestionHome(settings.harmony, next.harmony))
    {
        ++homeRevision;
        active.departure = SuggestionKind::standard;
    }
    switches.configure(next);
    if (recall) switches.clear();
    settings = next;
}

void ChordEngine::applyMidiControl(const Event& event, Output& out) noexcept
{
    if (event.argument >= midiTargetCount || event.velocity > 127) return;
    const auto target = static_cast<MidiTarget>(event.argument);
    if (target == MidiTarget::resetProgression)
    {
        resetProgression();
        return;
    }

    // Mode changes that affect note ownership or whole-block routing take
    // effect at the next block. The other controls apply in event order.
    int* deferred = nullptr;
    switch (target)
    {
        case MidiTarget::keyboard: deferred = &pendingKeyboard; break;
        case MidiTarget::playStyle: deferred = &pendingStyle; break;
        case MidiTarget::divisi: deferred = &pendingDivisi; break;
        default: break;
    }
    const int current = deferred && *deferred >= 0 ? *deferred : midiValue(settings, target);
    const int next = mappedMidiValue(target, current, event.note != 0, event.velocity);
    if (deferred)
    {
        *deferred = next;
        return;
    }
    if (next == current) return;
    auto updated = settings;
    setMidiValue(updated, target, next);
    applySettings(updated, false);
    if (!settings.sustain && active.sustained) stop(event.sample, out);
}

ChordSnapshot ChordEngine::snapshot() const noexcept
{
    auto result = active;
    result.previousHarmony = previous;
    result.suggestionHome = settings.harmony;
    result.switches = switches.indicators();
    result.generated = scheduler.sounding();
    result.rejected = rejected;
    result.progression = settings.progression;
    result.progressionPlayed = progressionPlayed;
    if (replayAt != PerformanceScheduler::never)
        result.historyPlayback = replayPausedAt == PerformanceScheduler::never
            ? HistoryPlayback::playing : HistoryPlayback::paused;
    if (manualActive > 0)
        for (int id = 0; id < manualCapacity; ++id)
            if (const int destination = manualDestinations[id])
            {
                result.manualInputs[id % 128] = true;
                result.manualOutputs[(destination - 1) % 128] = true;
            }
    return result;
}

void ChordEngine::remove(int id) noexcept
{
    auto& node = held[id];
    if (node.velocity == 0) return;
    if (node.before >= 0) held[node.before].after = node.after;
    if (node.after >= 0) held[node.after].before = node.before;
    if (last == id) last = node.before;
    node.velocity = 0;
}

void ChordEngine::push(int id, const Held& data) noexcept
{
    remove(id);
    held[id] = data;
    held[id].before = static_cast<std::int16_t>(last);
    if (last >= 0) held[last].after = static_cast<std::int16_t>(id);
    last = id;
}

void ChordEngine::start(int note, const Held& data, int sample, Output& out, bool audition) noexcept
{
    stop(sample, out);
    active.pitches = data.chord.pitches;
    active.trigger = note;
    active.lastPlayedRoot = note;
    active.departure = data.homeRevision == homeRevision ? data.departure : SuggestionKind::standard;
    active.velocity = data.velocity;
    active.quality = data.quality;
    active.diatonic = data.diatonic;
    activeUi = data.fromUi;
    previous = data.chord.harmony;
    const auto performance = audition ? Performance {} : settings.performance;
    scheduler.start(active.pitches, active.velocity, settings.outputChannel, settings.divisi, performance, now, sample, out);
    if (!audition)
    {
        const int velocity = std::clamp((active.velocity * performance.velocityPercent + 50) / 100, 1, 127);
        history.add({active.pitches, note, data.quality, data.diatonic, velocity}, now,
                    scheduler.milliseconds(now - history.lastOnset()));
    }
}

void ChordEngine::stop(int sample, Output& out) noexcept
{
    scheduler.stop(sample, out);
    history.finish(scheduler.milliseconds(now - history.lastOnset()));
    active.pitches.size = 0;
    active.trigger = -1;
    active.velocity = 0;
    active.sustained = false;
    activeUi = false;
}

void ChordEngine::panic(int sample, Output& out) noexcept
{
    stop(sample, out);
    stopReplay();
    if (manualActive > 0)
        for (int id = 0; id < manualCapacity; ++id) releaseManual(id, sample, 0x80, 0, out);
    if (manualDivisi)
    {
        for (std::size_t pitch = 0; pitch < manualVoices.size(); ++pitch)
            if (const auto channel = manualVoices[pitch].channel)
                out.events[out.size++] = {sample, static_cast<std::uint8_t>(0x80 | (channel - 1)),
                                          static_cast<std::uint8_t>(pitch), 0};
        manualVoices.fill({});
        manualDivisiDirty = false;
    }
    while (last >= 0) remove(last);
    switches.clearHeld();
    previous.size = 0;
    active.lastPlayedRoot = -1;
    active.departure = SuggestionKind::standard;
    rejected = -1;
}

void ChordEngine::handle(const Event& event, Output& out) noexcept
{
    const bool suggestion = event.fromUi && (event.status == suggestOn || event.status == suggestOff);
    if (event.fromUi)
    {
        switch (event.status)
        {
            case releaseEditor: releaseUi(event.sample, out); return;
            case replayHistory:
                if (!settings.freePlay()) replay(event.argument, event.sample, out);
                return;
            case toggleHistoryPlayback:
                if (!settings.freePlay()) toggleReplay(event.sample, out);
                return;
            case clearHistory:
                if (replayAt != PerformanceScheduler::never)
                {
                    stopReplay();
                    stop(event.sample, out);
                }
                history.clear();
                return;
            case midiControl: applyMidiControl(event, out); return;
            default: break;
        }
    }
    const auto type = suggestion ? (event.status == suggestOn ? 0x90 : 0x80) : event.status & 0xf0;
    const int inputChannel = event.fromUi ? (suggestion ? 18 : 17) : (event.status & 0x0f) + 1;
    if (event.note > 127 || event.velocity > 127) return;
    const bool acceptedChannel = event.fromUi || settings.inputChannel == 0 || inputChannel == settings.inputChannel;
    if (event.isController())
    {
        const bool panicController = event.isPanicController();
        if (!acceptedChannel && !panicController) return;
        if (panicController) panic(event.sample, out);
        auto controller = event;
        if (!settings.freePlay()) controller.status = static_cast<std::uint8_t>(0xb0 | (settings.outputChannel - 1));
        out.events[out.size++] = controller;
        return;
    }

    if (!acceptedChannel || (type != 0x80 && type != 0x90)) return;

    const bool pressed = type == 0x90 && event.velocity != 0;
    if (!suggestion && (!settings.freePlay() || settings.singleOctave())
        && switches.consume(event.note, inputChannel, pressed)) return;
    if (!suggestion && settings.singleOctave() && !inPlayableOctave(event.note)) return;

    const int id = (inputChannel - 1) * 128 + event.note;
    if (settings.freePlay())
    {
        if (!suggestion) manualNote(event, id, inputChannel, pressed, out);
        return;
    }
    if (pressed)
    {
        const auto current = effective();
        const Suggestion choice {event.note, static_cast<Quality>(event.argument & 0xff),
                                 static_cast<SuggestionKind>(event.argument >> 8)};
        const bool moodSuggestion = suggestion && choice.kind >= SuggestionKind::inKey;
        if (moodSuggestion && current.harmony.mood == Mood::off) return;
        const auto chord = suggestion ? suggestionChord(current.harmony, choice) : makeChord(event.note, current.harmony);
        auto pitches = voice(chord, current.voicing, previous);
        const int shift = suggestion ? 0 : current.transpose();
        auto& notes = pitches.pitches;
        if (notes.size == 0 || notes.notes[0] + shift < 0 || notes.notes[notes.size - 1] + shift > 127)
        {
            rejected = event.note;
            return;
        }
        for (std::size_t i = 0; i < notes.size; ++i)
            notes.notes[i] = static_cast<std::uint8_t>(notes.notes[i] + shift);
        rejected = -1;
        stopReplay();
        Held data;
        data.chord = pitches;
        data.diatonic = moodSuggestion ? scaleDerived(choice.kind)
                                      : current.harmony.mode == Mode::diatonic;
        data.quality = suggestion && (!data.diatonic || moodSuggestion) ? choice.quality : current.harmony.quality;
        if (moodSuggestion && leavesHome(choice.kind)) data.departure = choice.kind;
        data.homeRevision = homeRevision;
        data.velocity = event.velocity;
        data.fromUi = event.fromUi;
        push(id, data);
        start(event.note, data, event.sample, out);
        if (settings.progression.enabled && ++progressionPlayed == settings.progression.length)
            resetProgression();
        return;
    }

    if (rejected == event.note) rejected = -1;
    const bool currentReleased = id == last;
    remove(id);
    if (currentReleased) releaseCurrent(event.sample, out);
}

void ChordEngine::manualNote(const Event& event, int id, int inputChannel, bool pressed, Output& out) noexcept
{
    if (!pressed)
    {
        releaseManual(id, event.sample, event.status & 0xf0, event.velocity, out);
        return;
    }

    releaseManual(id, event.sample, 0x80, 0, out);
    const int channel = manualDivisi ? 1 : (event.fromUi ? settings.outputChannel : inputChannel);
    const auto note = static_cast<std::uint8_t>(event.note + settings.transpose());
    const int destination = (channel - 1) * 128 + note;
    manualDestinations[id] = static_cast<std::uint16_t>(destination + 1);
    ++manualActive;
    if (++manualOwners[destination] != 1) return;
    if (manualDivisi)
    {
        auto& voice = manualVoices[note];
        voice.velocity = event.velocity;
        voice.retrigger = voice.channel != 0;
        manualDivisiDirty = true;
    }
    else out.events[out.size++] = {event.sample, static_cast<std::uint8_t>(0x90 | (channel - 1)), note, event.velocity};
}

void ChordEngine::releaseManual(int id, int sample, int type, int velocity, Output& out) noexcept
{
    const int destination = manualDestinations[id] - 1;
    if (destination < 0) return;
    manualDestinations[id] = 0;
    --manualActive;
    if (--manualOwners[destination] != 0) return;
    if (manualDivisi)
    {
        auto& voice = manualVoices[destination];
        voice.releaseType = static_cast<std::uint8_t>(type);
        voice.releaseVelocity = static_cast<std::uint8_t>(velocity);
        manualDivisiDirty = true;
    }
    else out.events[out.size++] = {sample, static_cast<std::uint8_t>(type | (destination / 128)),
                                   static_cast<std::uint8_t>(destination % 128), static_cast<std::uint8_t>(velocity)};
}

bool ChordEngine::syncManualDivisi(int sample, std::size_t& budget, Output& out) noexcept
{
    if (!manualDivisiDirty) return true;
    std::array<std::uint8_t, 128> channels {};
    std::size_t needed = 0;
    int rank = 0;
    for (int pitch = 127; pitch >= 0; --pitch)
    {
        const auto& voice = manualVoices[pitch];
        if (manualOwners[pitch] > 0)
            channels[pitch] = static_cast<std::uint8_t>(std::min(++rank, midiChannels));
        if (voice.channel == channels[pitch] && !voice.retrigger) continue;
        needed += (voice.channel != 0) + (channels[pitch] != 0);
    }
    if (needed > budget) return false;
    budget -= needed;
    // End moved and released voices before starting any replacement notes.
    for (std::size_t pitch = 0; pitch < channels.size(); ++pitch)
    {
        const auto& voice = manualVoices[pitch];
        if (voice.channel == 0 || (voice.channel == channels[pitch] && !voice.retrigger)) continue;
        const bool released = channels[pitch] == 0;
        const int type = released ? voice.releaseType : 0x80;
        const auto velocity = released ? voice.releaseVelocity : std::uint8_t{0};
        out.events[out.size++] = {sample, static_cast<std::uint8_t>(type | (voice.channel - 1)),
                                  static_cast<std::uint8_t>(pitch), velocity};
    }
    for (std::size_t pitch = 0; pitch < channels.size(); ++pitch)
    {
        auto& voice = manualVoices[pitch];
        const auto channel = channels[pitch];
        if (channel != 0 && (channel != voice.channel || voice.retrigger))
            out.events[out.size++] = {sample, static_cast<std::uint8_t>(0x90 | (channel - 1)),
                                      static_cast<std::uint8_t>(pitch), voice.velocity};
        voice.channel = channel;
        voice.retrigger = false;
    }
    manualDivisiDirty = false;
    return true;
}

void ChordEngine::releaseUi(int sample, Output& out) noexcept
{
    switches.releaseUi();
    if (settings.freePlay())
    {
        for (int id = midiCapacity; id < manualCapacity; ++id) releaseManual(id, sample, 0x80, 0, out);
        return;
    }
    if (replayAt != PerformanceScheduler::never)
    {
        stopReplay();
        stop(sample, out);
    }
    const bool currentReleased = last >= midiCapacity;
    for (int id = midiCapacity; id < heldCapacity; ++id) remove(id);
    if (currentReleased && last >= 0) start(last % 128, held[last], sample, out);
    else if (activeUi) stop(sample, out);
}

void ChordEngine::releaseCurrent(int sample, Output& out) noexcept
{
    if (last >= 0) start(last % 128, held[last], sample, out);
    else if (settings.sustain) active.sustained = true;
    else stop(sample, out);
}

void ChordEngine::replay(std::uint32_t id, int sample, Output& out) noexcept
{
    auto sequence = history.snapshot();
    if (id != 0)
    {
        const auto found = std::find_if(sequence.entries.begin(), sequence.entries.begin() + sequence.count,
                                        [id](const HistoryEntry& entry) { return entry.id == id; });
        if (found == sequence.entries.begin() + sequence.count) return;
        sequence.entries[0] = *found;
        sequence.count = 1;
    }
    if (sequence.count == 0) return;
    panic(sample, out);
    playback = sequence;
    replayIndex = 0;
    replayOff = false;
    replayNext(sample, out);
}

void ChordEngine::toggleReplay(int sample, Output& out) noexcept
{
    if (replayAt == PerformanceScheduler::never)
    {
        replay(0, sample, out);
    }
    else if (replayPausedAt == PerformanceScheduler::never)
    {
        replayPausedAt = now;
        stop(sample, out);
    }
    else
    {
        const auto pausedFor = now - replayPausedAt;
        replayAt += pausedFor;
        replayOnset += pausedFor;
        replayPausedAt = PerformanceScheduler::never;
        if (replayOff && replayAt > now) soundReplayChord(sample, out);
    }
}

void ChordEngine::soundReplayChord(int sample, Output& out) noexcept
{
    const auto& entry = playback.entries[replayIndex];
    Held data;
    data.chord.pitches = entry.notes;
    data.chord.harmony = entry.notes;
    data.velocity = static_cast<std::uint8_t>(entry.velocity);
    data.quality = entry.quality;
    data.diatonic = entry.diatonic;
    start(entry.root, data, sample, out, true);
}

void ChordEngine::replayNext(int sample, Output& out) noexcept
{
    if (replayOff)
    {
        stop(sample, out);
        replayOff = false;
        if (++replayIndex == playback.count) stopReplay();
        else
        {
            const auto& next = playback.entries[replayIndex];
            replayAt = std::max(now, replayOnset + scheduler.samples(next.timed ? next.delayMs : historyFallbackMs));
        }
        return;
    }
    const auto& entry = playback.entries[replayIndex];
    soundReplayChord(sample, out);
    replayOnset = now;
    int duration = entry.heldMs > 0 ? entry.heldMs : historyFallbackMs;
    if (replayIndex + 1 < playback.count)
    {
        const auto& next = playback.entries[replayIndex + 1];
        duration = std::min(duration, next.timed ? next.delayMs : historyFallbackMs);
    }
    replayAt = now + scheduler.samples(duration);
    replayOff = true;
}

void ChordEngine::advance(Clock until, std::size_t& budget, Output& out) noexcept
{
    while (budget > 0)
    {
        const auto replayDue = replayPausedAt == PerformanceScheduler::never ? replayAt : PerformanceScheduler::never;
        const auto due = std::min(scheduler.due(), replayDue);
        if (due >= until) return;
        now = std::max({due, blockStart, now});
        const auto offset = static_cast<int>(now - blockStart);
        if (due == replayDue)
        {
            // Keep enough room to transition a complete eight-note voicing.
            if (budget < 8) return;
            const auto before = out.size;
            replayNext(offset, out);
            budget -= out.size - before;
        }
        else budget -= scheduler.emitNext(now, offset, out);
    }
}

bool ChordEngine::process(const Event* input, std::size_t count, Output& out,
                         bool panicRequested, int samples) noexcept
{
    const auto inputLimit = settings.freePlay() ? maxManualInputEvents : maxInputEvents;
    const bool validInput = count <= maxBlockInputEvents && (count == 0 || input != nullptr);
    const auto isControl = [](const Event& event) { return event.fromUi && event.status == midiControl; };
    bool overloaded = !validInput || (count > inputLimit && std::count_if(input, input + count,
        [&](const Event& event) { return !event.isController() && !isControl(event); }) > static_cast<std::ptrdiff_t>(inputLimit));
    if (samples <= 0)
        samples = count > 0 && validInput ? input[count - 1].sample + 1 : 1;
    now = blockStart;
    out.size = 0;
    if (panicRequested || flush || overloaded) panic(0, out);
    manualDivisi = settings.freePlay() && settings.divisi;
    flush = false;
    if (!settings.sustain && active.sustained) stop(0, out);

    if (validInput)
    {
        auto budget = timedEventBudget;
        // Manual re-ranking can emit multiple events for each key. Keep room
        // for every currently routed pitch if an unusually dense block panics.
        auto divisiBudget = std::min<std::size_t>(midiCapacity, Output::noteCapacity - out.size) - manualVoices.size();
        int divisiSample = 0;
        const auto syncDivisi = [&]
        {
            if (!syncManualDivisi(divisiSample, divisiBudget, out))
            {
                panic(divisiSample, out);
                overloaded = true;
            }
        };
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& event = input[i];
            if (manualDivisiDirty && (divisiSample != event.sample || event.isController())) syncDivisi();
            if (overloaded && !event.isController() && !isControl(event)) continue;
            const auto at = blockStart + static_cast<Clock>(event.sample);
            advance(at, budget, out);
            now = at;
            const auto before = out.size;
            handle(event, out);
            divisiSample = event.sample;
            if (manualDivisi && event.isPanicController())
            {
                const auto released = out.size - before - 1; // The last event is the forwarded controller.
                if (released > divisiBudget) overloaded = true;
                divisiBudget -= std::min(divisiBudget, released);
            }
        }
        if (manualDivisiDirty) syncDivisi();
        advance(blockStart + static_cast<Clock>(samples), budget, out);
    }
    blockStart += static_cast<Clock>(samples);
    if (pendingKeyboard >= 0 || pendingStyle >= 0 || pendingDivisi >= 0)
    {
        auto next = settings;
        if (pendingKeyboard >= 0) setMidiValue(next, MidiTarget::keyboard, pendingKeyboard);
        if (pendingStyle >= 0) setMidiValue(next, MidiTarget::playStyle, pendingStyle);
        if (pendingDivisi >= 0) setMidiValue(next, MidiTarget::divisi, pendingDivisi);
        pendingKeyboard = pendingStyle = pendingDivisi = -1;
        applySettings(next, false);
    }
    return !overloaded;
}
}

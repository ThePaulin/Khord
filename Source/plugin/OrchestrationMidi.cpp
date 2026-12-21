#include "OrchestrationMidi.h"

#include <algorithm>
#include <deque>
#include <map>
#include <tuple>

namespace khord::orchestration
{
juce::Result readSketch(juce::InputStream& input, Sketch& sketch)
{
    constexpr int maxBytes = 1024 * 1024;
    juce::MemoryBlock bytes;
    if (input.readIntoMemoryBlock(bytes, maxBytes + 1) > maxBytes)
        return juce::Result::fail("Choose a MIDI file under 1 MiB.");
    juce::MemoryInputStream stream(bytes, false);
    juce::MidiFile file;
    int type = -1;
    if (!file.readFrom(stream, false, &type))
        return juce::Result::fail("This file could not be read as Standard MIDI.");
    if (type > 1 || file.getTimeFormat() <= 0)
        return juce::Result::fail("Choose a type 0 or 1 MIDI file timed in ticks per quarter note.");

    Sketch loaded;
    loaded.ticksPerQuarter = file.getTimeFormat();
    std::size_t noteCount = 0;
    for (int track = 0; track < file.getNumTracks(); ++track)
    {
        const auto& sequence = *file.getTrack(track);
        if (sequence.getEndTime() > maxTick)
            return juce::Result::fail("The MIDI file exceeds the supported timeline length.");
        // MIDI note identity includes both the source track and the channel.
        std::map<int, std::deque<Note>> held;
        for (const auto* event : sequence)
        {
            const auto& message = event->message;
            const auto tick = static_cast<int>(message.getTimeStamp());
            if (message.isNoteOnOrOff() && message.getChannel() != 10 && message.getNoteNumber() < 128)
            {
                const int pitch = message.getNoteNumber();
                const int key = message.getChannel() * 128 + pitch;
                if (message.isNoteOn())
                {
                    if (++noteCount > maxNotes)
                        return juce::Result::fail("Choose a MIDI file with at most 20,000 pitched notes.");
                    held[key].push_back({tick, 0, pitch, message.getVelocity()});
                }
                else if (const auto found = held.find(key); found != held.end())
                {
                    auto note = found->second.front();
                    found->second.pop_front();
                    if (found->second.empty()) held.erase(found);
                    note.end = tick;
                    if (note.end > note.start) loaded.notes.push_back(note);
                }
            }
            else if (message.isTempoMetaEvent() || message.isTimeSignatureMetaEvent() || message.isKeySignatureMetaEvent())
            {
                loaded.conductor.addEvent(message);
            }
        }

        const auto end = static_cast<int>(sequence.getEndTime());
        for (auto& entry : held)
            for (auto note : entry.second)
            {
                // Close an unfinished note at the track end, up to one quarter note.
                note.end = std::min({maxTick, std::max(end, note.start + 1), note.start + loaded.ticksPerQuarter});
                if (note.end > note.start) loaded.notes.push_back(note);
            }
    }
    if (loaded.notes.empty())
        return juce::Result::fail("This MIDI file contains no pitched notes. Channel 10 is treated as percussion.");

    std::stable_sort(loaded.notes.begin(), loaded.notes.end(), [](const Note& a, const Note& b)
    {
        return a.start < b.start;
    });
    sketch = std::move(loaded);
    return juce::Result::ok();
}

Sketch fromHistory(const HistorySnapshot& history)
{
    Sketch sketch;
    constexpr int tempo = 500000; // 120 BPM instead of depending on a running host transport.
    sketch.conductor.addEvent(juce::MidiMessage::tempoMetaEvent(tempo));
    sketch.conductor.addEvent(juce::MidiMessage::timeSignatureMetaEvent(4, 4));
    const auto ticks = [&](std::int64_t ms)
    {
        return static_cast<int>(std::min<std::int64_t>(maxTick, (ms * sketch.ticksPerQuarter * 1000 + tempo / 2) / tempo));
    };
    std::int64_t onset = 0;
    for (std::size_t i = 0; i < history.count; ++i)
    {
        const auto& entry = history.entries[i];
        int duration = entry.heldMs > 0 ? entry.heldMs : historyFallbackMs;
        int nextDelay = 0;
        if (i + 1 < history.count)
        {
            const auto& next = history.entries[i + 1];
            nextDelay = next.timed ? next.delayMs : historyFallbackMs;
            duration = std::min(duration, nextDelay);
        }
        const int start = ticks(onset);
        const int end = std::min(maxTick, std::max(start + 1, ticks(onset + duration)));
        for (std::size_t n = 0; n < entry.notes.size && end > start; ++n)
            sketch.notes.push_back({start, end, entry.notes.notes[n], std::clamp(entry.velocity, 1, 127)});
        onset += std::max(1, nextDelay);
    }
    return sketch;
}

std::size_t partSlot(const std::vector<Part>& parts, std::size_t index)
{
    const auto& part = parts[index];
    if (part.sectionSlot >= 0) return static_cast<std::size_t>(part.sectionSlot);
    if (part.voice == Voice::feature) return part.alternate ? 13 : 14;
    // Piano palettes reserve the second doubling slot for each change of colour.
    if (part.alternate) return static_cast<std::size_t>(part.voice) * 3 + 2;
    const auto role = static_cast<std::size_t>(part.voice) * 3;
    if (!part.doubling) return role;
    const auto earlier = std::count_if(parts.begin(), parts.begin() + static_cast<std::ptrdiff_t>(index),
        [&](const Part& other) { return other.doubling && other.voice == part.voice; });
    return role + 1 + static_cast<std::size_t>(earlier);
}

juce::String partName(const Part& part)
{
    const juce::String instrument = instruments[part.instrument].name;
    if (part.player > 0 && part.instrument > 4 && part.voice != Voice::counter)
        return instrument + " " + juce::String(part.player);
    return instrument + " - " + roleName(part);
}

std::vector<Note> noteIntervals(const std::vector<Note>& notes)
{
    auto ordered = notes;
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b)
    {
        return std::tie(a.pitch, a.start) < std::tie(b.pitch, b.start);
    });
    std::size_t count = 0;
    for (std::size_t i = 0; i < ordered.size();)
    {
        auto note = ordered[i++];
        while (i < ordered.size() && ordered[i].pitch == note.pitch && ordered[i].start < note.end)
            note.end = std::max(note.end, ordered[i++].end);
        ordered[count++] = note;
    }
    ordered.resize(count);
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) { return a.start < b.start; });
    return ordered;
}

std::vector<Note> soundingNotes(const Part& part, const NoteEdit& edit)
{
    if (edit) return *edit;
    auto notes = part.notes;
    for (auto& note : notes)
    {
        note.pitch = voicedPitch(part, note.pitch);
        note.velocity = std::clamp(note.velocity + part.velocityOffset, 1, 127);
    }
    return notes;
}

bool writeScore(juce::OutputStream& stream, const Sketch& sketch, const std::vector<Part>& parts,
                int selectedPart, const PartEdits& edits)
{
    if (parts.empty() || parts.size() > 15 || selectedPart < -1 || selectedPart >= static_cast<int>(parts.size()))
        return false;

    juce::MidiFile file;
    file.setTicksPerQuarterNote(sketch.ticksPerQuarter);
    juce::MidiMessageSequence conductor = sketch.conductor;
    conductor.addEvent(juce::MidiMessage::textMetaEvent(3, "Khord Orchestration"));
    file.addTrack(conductor);
    for (int index = 0; index < static_cast<int>(parts.size()); ++index)
    {
        if (selectedPart >= 0 && index != selectedPart) continue;
        const auto& part = parts[static_cast<std::size_t>(index)];
        const auto& instrument = instruments[part.instrument];
        const int slot = part.player > 0 ? part.sectionSlot : index;
        const int channel = selectedPart >= 0 ? 1 : slot + (slot >= 9 ? 2 : 1);
        juce::MidiMessageSequence track;
        track.addEvent(juce::MidiMessage::textMetaEvent(3, partName(part)));
        track.addEvent(juce::MidiMessage::programChange(channel, instrument.program));
        for (const auto& note : noteIntervals(soundingNotes(part, edits[partSlot(parts, static_cast<std::size_t>(index))])))
        {
            track.addEvent(juce::MidiMessage::noteOn(channel, note.pitch, static_cast<juce::uint8>(note.velocity)), note.start);
            track.addEvent(juce::MidiMessage::noteOff(channel, note.pitch), note.end);
        }
        file.addTrack(track);
    }
    return file.writeTo(stream, 1);
}
}

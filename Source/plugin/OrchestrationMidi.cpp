#include "OrchestrationMidi.h"

#include <algorithm>
#include <cmath>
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

namespace
{
Chord parsePlanChord(const juce::String& symbol, Harmony harmony)
{
    const auto degrees = scaleIntervals(harmony.scale);
    if (symbol.length() == 1 && symbol[0] >= '1' && symbol[0] <= '8')
    {
        const auto index = static_cast<std::size_t>(symbol[0] - '1');
        if (index >= degrees.size) return {};
        harmony.mode = Mode::diatonic;
        harmony.quality = Quality::major;
        return makeChord(60 + (harmony.tonic + degrees.notes[index]) % 12, harmony);
    }

    const int letter = juce::String("ABCDEFG").indexOfChar(juce::CharacterFunctions::toUpperCase(symbol[0]));
    if (letter < 0) return {};
    constexpr std::array roots {9, 11, 0, 2, 4, 5, 7};
    int root = roots[static_cast<std::size_t>(letter)];
    int suffix = 1;
    if (symbol[1] == '#' || symbol[1] == 0x266f) { ++root; ++suffix; }
    else if (symbol[1] == 'b' || symbol[1] == 0x266d) { --root; ++suffix; }

    constexpr std::array qualities {
        "", "m", "dim", "aug", "sus2", "sus4", "6", "m6", "maj7", "m7", "7", "m7b5", "dim7",
        "maj9", "m9", "9", "maj11", "m11", "11", "maj13", "m13", "13"};
    static_assert(qualities.size() == static_cast<std::size_t>(Quality::count));
    const auto kind = symbol.substring(suffix);
    const auto found = std::find_if(qualities.begin(), qualities.end(), [&](const char* quality)
    {
        return kind.compare(quality) == 0;
    });
    if (found == qualities.end()) return {};
    return {60 + (root + 12) % 12, formula(static_cast<Quality>(found - qualities.begin()))};
}
}

juce::Result prepareChordPlan(const juce::String& rows, Harmony harmony, int bpm, int pedalPitch, ChordPlan& result)
{
    if (bpm < 20 || bpm > 300) return juce::Result::fail("Tempo must be between 20 and 300 BPM.");
    if (pedalPitch != -1 && (pedalPitch < 24 || pedalPitch > 47))
        return juce::Result::fail("Choose a pedal between C1 and B2.");
    if (!valid(harmony) || rows.length() > 4096) return juce::Result::fail("The chord plan is too large or invalid.");

    ChordPlan plan;
    auto& sketch = plan.sketch;
    Pitches previous;
    Voicing voicing;
    voicing.smooth = true;
    int count = 0;
    const auto lines = juce::StringArray::fromLines(rows);
    for (int line = 0; line < lines.size(); ++line)
    {
        const auto text = lines[line].trim();
        if (text.isEmpty()) continue;
        if (++count > 64) return juce::Result::fail("Use up to 64 chords or rests.");
        const auto error = [line](const juce::String& message)
        {
            return juce::Result::fail("Line " + juce::String(line + 1) + ". " + message);
        };
        auto words = juce::StringArray::fromTokens(text, " \t", {});
        words.removeEmptyStrings();
        if (words.size() > 2) return error("Enter a chord or rest, then its length in beats.");
        double beats = 4;
        if (words.size() == 2)
        {
            const auto duration = words[1];
            beats = duration.getDoubleValue();
            if (!duration.containsOnly("0123456789.") || duration.indexOfChar('.') != duration.lastIndexOfChar('.')
                || !std::isfinite(beats) || beats < 0.25 || beats > 32)
                return error("Length must be between 0.25 and 32 beats.");
        }

        const int start = sketch.endTick;
        sketch.endTick += juce::roundToInt(beats * sketch.ticksPerQuarter);
        if (words[0].equalsIgnoreCase("rest")) continue;
        const auto chord = parsePlanChord(words[0], harmony);
        if (chord.root < 0) return error("Unknown chord or scale degree.");
        auto pitches = voice(chord, voicing, previous).harmony;
        if (pitches.size == 0) return error("This chord cannot be voiced.");
        const int floor = std::max(48, pedalPitch + 1);
        if (pitches.notes[0] < floor)
        {
            const int shift = 12 * ((floor - pitches.notes[0] + 11) / 12);
            for (std::size_t index = 0; index < pitches.size; ++index)
            {
                if (pitches.notes[index] + shift > 127) return error("This chord will not fit above the pedal.");
                pitches.notes[index] = static_cast<std::uint8_t>(pitches.notes[index] + shift);
            }
        }
        for (std::size_t index = 0; index < pitches.size; ++index)
            sketch.notes.push_back({start, sketch.endTick, pitches.notes[index], 92});
        previous = pitches;
    }
    if (sketch.notes.empty()) return juce::Result::fail("Enter at least one chord.");
    if (pedalPitch >= 0) plan.pedal = Note{0, sketch.endTick, pedalPitch, 82};
    sketch.conductor.addEvent(juce::MidiMessage::tempoMetaEvent(juce::roundToInt(60000000.0 / bpm)));
    sketch.conductor.addEvent(juce::MidiMessage::timeSignatureMetaEvent(4, 4));
    result = std::move(plan);
    return juce::Result::ok();
}

namespace
{
void addSketchNote(juce::MidiMessageSequence& track, const Note& note, int channel)
{
    track.addEvent(juce::MidiMessage::noteOn(channel, note.pitch, static_cast<juce::uint8>(note.velocity)), note.start);
    track.addEvent(juce::MidiMessage::noteOff(channel, note.pitch), note.end);
}

bool writeSketch(juce::OutputStream& stream, const Sketch& sketch, const char* name, std::optional<Note> pedal = {})
{
    if (sketch.notes.empty()) return false;
    juce::MidiFile file;
    file.setTicksPerQuarterNote(sketch.ticksPerQuarter);
    auto conductor = sketch.conductor;
    conductor.addEvent(juce::MidiMessage::endOfTrack(), sketch.endTick);
    file.addTrack(conductor);
    juce::MidiMessageSequence track;
    track.addEvent(juce::MidiMessage::textMetaEvent(3, name));
    for (const auto& note : sketch.notes) addSketchNote(track, note, 1);
    file.addTrack(track);
    if (pedal)
    {
        juce::MidiMessageSequence bass;
        bass.addEvent(juce::MidiMessage::textMetaEvent(3, "Pedal"));
        addSketchNote(bass, *pedal, 2);
        file.addTrack(bass);
    }
    return file.writeTo(stream, 1);
}
}

bool writeChordPlan(juce::OutputStream& stream, const ChordPlan& plan)
{
    return writeSketch(stream, plan.sketch, "Chords", plan.pedal);
}

Sketch fromRun(const Run& run, int notesPerQuarter)
{
    Sketch sketch;
    if (run.error != RunError::none || notesPerQuarter <= 0 || notesPerQuarter > sketch.ticksPerQuarter) return sketch;
    const int duration = sketch.ticksPerQuarter / notesPerQuarter;
    sketch.conductor.addEvent(juce::MidiMessage::tempoMetaEvent(500000));
    sketch.conductor.addEvent(juce::MidiMessage::timeSignatureMetaEvent(4, 4));
    for (const auto pitch : run.pitches)
    {
        sketch.notes.push_back({sketch.endTick, sketch.endTick + duration, pitch, 92});
        sketch.endTick += duration;
    }
    return sketch;
}

bool writeRun(juce::OutputStream& stream, const Sketch& sketch)
{
    return writeSketch(stream, sketch, "Run");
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
    if (sketch.endTick > 0) conductor.addEvent(juce::MidiMessage::endOfTrack(), sketch.endTick);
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

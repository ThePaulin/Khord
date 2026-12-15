#include "PaletteMidi.h"

#include <algorithm>
#include <tuple>

namespace khord::palette
{
namespace
{
juce::Result parseSource(juce::String name, juce::MemoryBlock bytes, std::shared_ptr<const Source>& output)
{
    if (bytes.isEmpty() || bytes.getSize() > maxMidiBytes)
        return juce::Result::fail("Choose a MIDI file up to 1 MiB.");
    auto source = std::make_shared<Source>();
    juce::MemoryInputStream stream(bytes, false);
    if (const auto result = orchestration::readSketch(stream, source->sketch); result.failed())
        return result;
    source->name = std::move(name);
    source->midi = std::move(bytes);
    source->tonic = estimateTonic(source->sketch.notes, source->sketch.ticksPerQuarter);
    for (const auto* event : source->sketch.conductor)
    {
        const auto& message = event->message;
        if (message.getTimeStamp() > source->sketch.notes.front().start) break;
        if (!message.isKeySignatureMetaEvent() || message.getMetaEventLength() != 2) continue;
        const int sharps = message.getKeySignatureNumberOfSharpsOrFlats();
        if (sharps >= -7 && sharps <= 7)
            source->tonic = ((sharps * 7) + 60 + (message.isKeySignatureMajorKey() ? 0 : 9)) % 12;
    }
    output = std::move(source);
    return juce::Result::ok();
}

using Messages = std::vector<juce::MidiMessage>;

void addTrack(juce::MidiFile& file, Messages messages)
{
    std::stable_sort(messages.begin(), messages.end(), [](const auto& a, const auto& b)
    {
        return a.getTimeStamp() < b.getTimeStamp();
    });
    juce::MidiMessageSequence track;
    double tick = 0;
    for (const auto& message : messages)
    {
        // Standard MIDI delta time is a four-byte variable-length quantity.
        while (message.getTimeStamp() - tick > orchestration::maxTick)
        {
            tick += orchestration::maxTick;
            auto spacer = juce::MidiMessage::textMetaEvent(1, {});
            spacer.setTimeStamp(tick);
            track.addEvent(spacer);
        }
        track.addEvent(message);
        tick = message.getTimeStamp();
    }
    file.addTrack(track);
}

void appendNotes(Messages& messages, const std::vector<Note>& notes, int channel, const juce::String& name)
{
    messages.push_back(juce::MidiMessage::textMetaEvent(3, name));
    for (const auto& note : orchestration::noteIntervals(notes))
    {
        auto on = juce::MidiMessage::noteOn(channel, note.pitch, static_cast<juce::uint8>(note.velocity));
        auto off = juce::MidiMessage::noteOff(channel, note.pitch);
        on.setTimeStamp(note.start);
        off.setTimeStamp(note.end);
        messages.push_back(std::move(on));
        messages.push_back(std::move(off));
    }
}
juce::var encodeLayer(const NoteEdit& edit)
{
    if (!edit) return {};
    juce::MemoryOutputStream bytes;
    for (const auto& note : *edit)
    {
        bytes.writeInt(note.start);
        bytes.writeInt(note.end);
        bytes.writeByte(static_cast<char>(note.pitch));
        bytes.writeByte(static_cast<char>(note.velocity));
    }
    return juce::Base64::toBase64(bytes.getData(), bytes.getDataSize());
}

bool decodeLayer(const juce::var& value, NoteEdit& edit, int limit)
{
    if (value.isVoid()) return true;
    if (!value.isString() || value.toString().length() > layerStateBytes) return false;
    juce::MemoryOutputStream bytes;
    if (!juce::Base64::convertFromBase64(bytes, value.toString()) || bytes.getDataSize() % noteBytes != 0
        || bytes.getDataSize() / noteBytes > maxEditedNotes) return false;
    juce::MemoryInputStream input(bytes.getData(), bytes.getDataSize(), false);
    auto notes = std::make_shared<std::vector<Note>>();
    notes->reserve(bytes.getDataSize() / noteBytes);
    while (!input.isExhausted())
    {
        const int start = input.readInt(), end = input.readInt();
        const auto pitch = static_cast<unsigned char>(input.readByte());
        const auto velocity = static_cast<unsigned char>(input.readByte());
        if (start < 0 || end <= start || end > limit || pitch > 127 || velocity < 1 || velocity > 127)
            return false;
        notes->push_back({start, end, pitch, velocity});
    }
    edit = std::move(notes);
    return true;
}

}

juce::Result loadSource(const juce::File& file, std::shared_ptr<const Source>& source)
{
    if (!file.hasFileExtension(".mid;.midi"))
        return juce::Result::fail("Choose a .mid or .midi file.");
    auto stream = file.createInputStream();
    if (!stream) return juce::Result::fail("Could not open " + file.getFileName() + ".");
    juce::MemoryBlock bytes;
    stream->readIntoMemoryBlock(bytes, maxMidiBytes + 1);
    return parseSource(file.getFileName(), std::move(bytes), source);
}

juce::var encode(const State& state)
{
    auto node = std::make_unique<juce::DynamicObject>();
    node->setProperty("version", 2);
    node->setProperty("open", state.pageOpen);
    node->setProperty("tonic", state.options.tonic);
    node->setProperty("chordBeats", state.options.chordBeats);
    node->setProperty("centreInversion", state.options.centreInversion);
    node->setProperty("perVoice", state.routing.perVoice);
    node->setProperty("shared", state.routing.shared);
    node->setProperty("melodyChannel", state.routing.channels[0]);
    node->setProperty("harmonyChannel", state.routing.channels[1]);
    juce::Array<juce::var> channels;
    for (const auto channel : state.clipChannels) channels.add(channel);
    node->setProperty("clipChannels", juce::var(std::move(channels)));
    if (state.source)
    {
        juce::Array<juce::var> edits;
        for (const auto& edit : state.edits) edits.add(encodeLayer(edit));
        node->setProperty("edits", juce::var(std::move(edits)));
        node->setProperty("name", state.source->name);
        node->setProperty("midi", juce::Base64::toBase64(state.source->midi.getData(), state.source->midi.getSize()));
    }
    return juce::var(node.release());
}

juce::Result decode(const juce::var& value, State& output)
{
    State next;
    if (value.isVoid())
    {
        output = {};
        return juce::Result::ok();
    }
    const auto* node = value.getDynamicObject();
    if (!node) return juce::Result::fail("Invalid Palette state.");
    const auto version = node->getProperty("version");
    const auto tonic = node->getProperty("tonic");
    const auto beats = node->getProperty("chordBeats");
    const auto centre = node->getProperty("centreInversion");
    const auto open = node->getProperty("open");
    if (!version.isInt() || (int(version) != 1 && int(version) != 2) || !tonic.isInt() || int(tonic) < -1 || int(tonic) > 11
        || !beats.isInt() || (int(beats) != 1 && int(beats) != 2 && int(beats) != 4) || !centre.isBool() || !open.isBool())
        return juce::Result::fail("Invalid Palette settings.");
    next.options = {int(tonic), int(beats), bool(centre)};
    next.pageOpen = bool(open);
    const auto& midi = node->getProperty("midi");
    const auto& name = node->getProperty("name");
    if (!midi.isVoid() || !name.isVoid())
    {
        if (!midi.isString() || !name.isString() || name.toString().isEmpty() || name.toString().length() > 1024
            || midi.toString().length() > ((maxMidiBytes + 2) / 3) * 4)
            return juce::Result::fail("Invalid Palette MIDI data.");
        juce::MemoryOutputStream bytes;
        if (!juce::Base64::convertFromBase64(bytes, midi.toString()))
            return juce::Result::fail("Invalid Palette MIDI data.");
        if (const auto result = parseSource(name.toString(), bytes.getMemoryBlock(), next.source); result.failed())
            return result;
    }
    if (int(version) == 2)
    {
        const auto split = node->getProperty("perVoice");
        const auto shared = node->getProperty("shared");
        const auto melody = node->getProperty("melodyChannel");
        const auto harmony = node->getProperty("harmonyChannel");
        const auto validChannel = [](const juce::var& channel) { return channel.isInt() && int(channel) >= 1 && int(channel) <= 16; };
        if (!split.isBool() || !validChannel(shared) || !validChannel(melody) || !validChannel(harmony))
            return juce::Result::fail("Invalid Palette preview routing.");
        next.routing.perVoice = bool(split);
        next.routing.shared = int(shared);
        next.routing.channels[0] = int(melody);
        next.routing.channels[1] = int(harmony);
        const auto& clipChannels = node->getProperty("clipChannels");
        if (!clipChannels.isVoid())
        {
            const auto* channels = clipChannels.getArray();
            if (!channels || channels->size() != layerSlots)
                return juce::Result::fail("Invalid Palette clip channels.");
            for (int i = 0; i < layerSlots; ++i)
            {
                const auto& channel = (*channels)[i];
                if (!channel.isInt() || int(channel) < 0 || int(channel) > 16)
                    return juce::Result::fail("Invalid Palette clip channels.");
                next.clipChannels[static_cast<std::size_t>(i)] = int(channel);
            }
        }
        if (next.source)
        {
            const auto& encoded = node->getProperty("edits");
            const auto* edits = encoded.getArray();
            if (!edits || edits->size() != layerSlots) return juce::Result::fail("Invalid Palette note edits.");
            for (int i = 0; i < layerSlots; ++i)
                if (!decodeLayer((*edits)[i], next.edits[static_cast<std::size_t>(i)],
                                 i == static_cast<int>(layerSlot(2, 0)) ? 2 * orchestration::maxTick : orchestration::maxTick))
                    return juce::Result::fail("Invalid Palette note edits.");
        }
    }
    output = std::move(next);
    return juce::Result::ok();
}

State readWorkspace(const juce::File& file)
{
    State state;
    if (file == juce::File{}) return state;
    auto stream = file.createInputStream();
    if (stream && stream->getTotalLength() <= maxStateBytes)
        decode(juce::JSON::parse(stream->readEntireStreamAsString()), state);
    return state;
}

juce::Result writeWorkspace(const juce::File& file, const State& state)
{
    if (file == juce::File{}) return juce::Result::ok();
    if (const auto result = file.getParentDirectory().createDirectory(); result.failed()) return result;
    return file.replaceWithText(juce::JSON::toString(encode(state), true))
        ? juce::Result::ok() : juce::Result::fail("Could not save the last Palette workspace.");
}

bool writeClip(juce::OutputStream& stream, const Source& source, const Clip& clip, Variation variation, int tonic)
{

    juce::MidiFile file;
    file.setTicksPerQuarterNote(clip.ticksPerQuarter);
    const bool harmonized = variation >= Variation::heroic;
    Messages conductor;
    for (const auto* event : source.sketch.conductor)
    {
        auto message = event->message;
        if (message.isKeySignatureMetaEvent() && (variation == Variation::inversion || harmonized)) continue;
        message.setTimeStamp(message.getTimeStamp() * clip.ticksPerQuarter / source.sketch.ticksPerQuarter);
        conductor.push_back(std::move(message));
    }
    if (variation == Variation::major || variation == Variation::minor)
    {
        constexpr int sharpsForMajorTonic[] {0, -5, 2, -3, 4, -1, 6, 1, -4, 3, -2, 5};
        const bool minor = variation == Variation::minor;
        conductor.push_back(juce::MidiMessage::keySignatureMetaEvent(sharpsForMajorTonic[(tonic + (minor ? 3 : 0)) % 12], minor));
    }

    const auto* name = names[static_cast<std::size_t>(variation)];
    if (!harmonized)
    {
        appendNotes(conductor, clip.melody, 1, name);
        addTrack(file, std::move(conductor));
        return file.writeTo(stream, 0);
    }
    Messages melody, harmony;
    appendNotes(melody, clip.melody, 1, "Melody");
    appendNotes(harmony, clip.harmony, 2, juce::String(name) + " Harmony");
    addTrack(file, std::move(conductor));
    addTrack(file, std::move(melody));
    addTrack(file, std::move(harmony));
    return file.writeTo(stream, 1);
}
}

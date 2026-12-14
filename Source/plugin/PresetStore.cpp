#include "PresetStore.h"
#include "PaletteMidi.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <utility>
#include <vector>

namespace khord::presets
{
namespace
{
constexpr int schema = 7;
constexpr int maxBytes = 64 * 1024;
std::mutex libraryWrites;
std::mutex preferenceWrites;

juce::var object(std::initializer_list<std::pair<juce::Identifier, juce::var>> values)
{
    auto node = std::make_unique<juce::DynamicObject>();
    for (const auto& [key, value] : values) node->setProperty(key, value);
    return juce::var(node.release());
}

juce::var jsonMappings(const Mappings& mappings)
{
    juce::Array<juce::var> entries;
    for (std::size_t i = 0; i < mappings.count; ++i)
    {
        const auto& m = mappings.entries[i];
        entries.add(object({{"note", m.note}, {"target", static_cast<int>(m.target)},
                             {"value", m.value}, {"mode", static_cast<int>(m.mode)}}));
    }
    return juce::var(entries);
}

juce::var jsonMidiBindings(const MidiBindings& bindings)
{
    juce::Array<juce::var> entries;
    for (std::size_t i = 0; i < bindings.size(); ++i)
    {
        const auto& source = bindings[i];
        if (source.type == MidiSourceType::none) continue;
        entries.add(object({{"target", static_cast<int>(i)}, {"type", static_cast<int>(source.type)},
                            {"channel", source.channel}, {"number", source.number}}));
    }
    return juce::var(entries);
}

juce::var json(const Preset& preset)
{
    const auto& s = preset.settings;
    const auto& h = s.harmony;
    const auto& v = s.voicing;
    const auto& p = s.performance;
    return object({{"format", "KhordPreset"}, {"version", schema}, {"name", preset.name},
        {"settings", object({
            {"harmony", object({{"key", h.tonic}, {"scale", static_cast<int>(h.scale)},
                                {"mode", static_cast<int>(h.mode)}, {"quality", static_cast<int>(h.quality)},
                                {"mood", static_cast<int>(h.mood)}})},
            {"voicing", object({{"inversion", v.inversion}, {"spread", v.spread}, {"smooth", v.smooth},
                                {"autoBass", v.autoBass}, {"bassOctave", v.bassOctave}})},
            {"performance", object({{"mode", static_cast<int>(p.mode)}, {"intervalMs", p.intervalMs},
                                    {"gatePercent", p.gatePercent}, {"velocityPercent", p.velocityPercent},
                                    {"humanTimeMs", p.humanTimeMs}, {"humanVelocity", p.humanVelocity}})},
            {"progression", object({{"enabled", s.progression.enabled}, {"length", s.progression.length},
                                    {"ending", static_cast<int>(s.progression.ending)}})},
            {"midiLearn", jsonMidiBindings(s.midiBindings)},
            {"sustain", s.sustain}, {"divisi", s.divisi}, {"inputChannel", s.inputChannel}, {"outputChannel", s.outputChannel},
            {"switchDefault", static_cast<int>(s.mappings.defaultMode)}, {"mappings", jsonMappings(s.mappings)},
            {"keyboardMode", static_cast<int>(s.keyboardMode)}, {"transposeOctaves", s.transposeOctaves},
            {"octaveSwitchDefault", static_cast<int>(s.octaveMappings.defaultMode)}, {"octaveMappings", jsonMappings(s.octaveMappings)}
        })}
    });
}

class Reader
{
public:
    explicit Reader(const juce::var& value) : values(value.getDynamicObject()) {}
    juce::var get(const char* key) const { return values ? values->getProperty(key) : juce::var {}; }

    bool read(const char* key, bool& value) const
    {
        const auto item = get(key);
        if (!item.isBool()) return false;
        value = static_cast<bool>(item);
        return true;
    }

    bool read(const char* key, int& value) const
    {
        const auto item = get(key);
        if (!item.isInt()) return false;
        value = static_cast<int>(item);
        return true;
    }

    bool read(const char* key, juce::String& value) const
    {
        const auto item = get(key);
        if (!item.isString()) return false;
        value = item.toString();
        return true;
    }

    template <typename Enum>
    bool read(const char* key, Enum& value) const
    {
        int number = 0;
        if (!read(key, number)) return false;
        value = static_cast<Enum>(number);
        return true;
    }

private:
    const juce::DynamicObject::Ptr values;
};

bool readMappings(const juce::var& list, Mappings& mappings)
{
    const auto* entries = list.getArray();
    if (entries == nullptr || entries->size() > static_cast<int>(Mappings::capacity)) return false;
    mappings.count = 0;
    for (const auto& contents : *entries)
    {
        auto& mapping = mappings.entries[mappings.count++];
        const Reader item(contents);
        if (!item.read("note", mapping.note) || !item.read("target", mapping.target)
            || !item.read("value", mapping.value) || !item.read("mode", mapping.mode)) return false;
    }
    return true;
}

bool readMidiBindings(const juce::var& list, MidiBindings& bindings)
{
    const auto* entries = list.getArray();
    if (!entries || entries->size() > static_cast<int>(bindings.size())) return false;
    for (const auto& entry : *entries)
    {
        const Reader item(entry);
        MidiTarget target;
        MidiSource source;
        if (!item.read("target", target) || !valid(target) || !item.read("type", source.type)
            || !item.read("channel", source.channel) || !item.read("number", source.number) || !valid(source))
            return false;
        auto& binding = bindings[static_cast<std::size_t>(target)];
        if (binding.type != MidiSourceType::none) return false;
        binding = source;
    }
    return valid(bindings);
}

juce::Result readJson(const juce::var& value, Preset& target)
{
    const Reader root(value);
    int version = 0;
    juce::String format;
    Preset next;
    if (!root.read("format", format) || format != "KhordPreset" || !root.read("version", version)
        || version < 1 || version > schema)
        return juce::Result::fail("This Khord preset version is unsupported.");
    if (!root.read("name", next.name) || !validName(next.name))
        return juce::Result::fail("The preset name is missing or invalid.");
    const Reader settings(root.get("settings"));
    auto& s = next.settings;
    const Reader harmony(settings.get("harmony")), voicing(settings.get("voicing")), performance(settings.get("performance"));
    if (!harmony.read("key", s.harmony.tonic) || !harmony.read("scale", s.harmony.scale)
        || !harmony.read("mode", s.harmony.mode) || !harmony.read("quality", s.harmony.quality)
        || !voicing.read("inversion", s.voicing.inversion) || !voicing.read("spread", s.voicing.spread)
        || !voicing.read("autoBass", s.voicing.autoBass) || !voicing.read("smooth", s.voicing.smooth)
        || !voicing.read("bassOctave", s.voicing.bassOctave) || !settings.read("sustain", s.sustain)
        || !settings.read("inputChannel", s.inputChannel) || !settings.read("outputChannel", s.outputChannel)
        || !settings.read("switchDefault", s.mappings.defaultMode))
        return juce::Result::fail("The preset contains missing or invalid settings.");
    // The initial schema used block playback and unity velocity without performance fields.
    if (version >= 2 && (!performance.read("mode", s.performance.mode)
        || !performance.read("intervalMs", s.performance.intervalMs)
        || !performance.read("gatePercent", s.performance.gatePercent)
        || !performance.read("velocityPercent", s.performance.velocityPercent)
        || !performance.read("humanTimeMs", s.performance.humanTimeMs)
        || !performance.read("humanVelocity", s.performance.humanVelocity)
        || (version == 2 && s.freePlay())))
        return juce::Result::fail("The performance settings are invalid.");
    if (!readMappings(settings.get("mappings"), s.mappings))
        return juce::Result::fail("The keyswitch list is invalid.");
    if (version >= 3 && (!settings.read("keyboardMode", s.keyboardMode) || !settings.read("transposeOctaves", s.transposeOctaves)
        || !settings.read("octaveSwitchDefault", s.octaveMappings.defaultMode) || !readMappings(settings.get("octaveMappings"), s.octaveMappings)))
        return juce::Result::fail("The keyboard settings are invalid.");
    if (version >= 4 && !harmony.read("mood", s.harmony.mood))
        return juce::Result::fail("The mood setting is invalid.");
    if (version >= 5 && !settings.read("divisi", s.divisi))
        return juce::Result::fail("The Divisi setting is invalid.");
    const Reader progression(settings.get("progression"));
    if (version >= 6 && (!progression.read("enabled", s.progression.enabled)
        || !progression.read("ending", s.progression.ending) || !progression.read("length", s.progression.length)))
        return juce::Result::fail("The progression settings are invalid.");
    if (version >= 7 && !readMidiBindings(settings.get("midiLearn"), s.midiBindings))
        return juce::Result::fail("The MIDI Learn assignments are invalid.");
    if (!valid(s)) return juce::Result::fail("A setting is out of range or keyswitch notes are duplicated.");
    target = std::move(next);
    return juce::Result::ok();
}

juce::String load(const juce::File& file)
{
    if (file.getSize() <= 0 || file.getSize() > maxBytes) return {};
    juce::MemoryBlock bytes;
    if (!file.loadFileAsData(bytes) || bytes.getSize() > maxBytes) return {};
    const auto* data = static_cast<const char*>(bytes.getData());
    if (std::memchr(data, 0, bytes.getSize()) != nullptr) return {};
    const auto size = static_cast<int>(bytes.getSize());
    if (!juce::CharPointer_UTF8::isValidString(data, size)) return {};
    return juce::String::fromUTF8(data, size);
}

juce::Result write(const juce::File& file, const juce::String& text)
{
    if (const auto result = file.getParentDirectory().createDirectory(); result.failed()) return result;
    if (!file.replaceWithText(text))
        return juce::Result::fail("Could not replace " + file.getFileName() + ".");
    return juce::Result::ok();
}
}

bool validName(const juce::String& name)
{
    if (name.isEmpty() || name.length() > 64 || name != name.trim()) return false;
    for (auto p = name.getCharPointer(); !p.isEmpty();)
    {
        const auto c = p.getAndAdvance();
        if (c < 32 || (c >= 127 && c <= 159)) return false;
    }
    return true;
}

bool validId(const juce::String& id)
{
    return id.length() == 32 && id.containsOnly("0123456789abcdef");
}

bool sameSettings(const Settings& a, const Settings& b) noexcept
{
    const auto& x = a.performance;
    const auto& y = b.performance;
    return a.harmony.tonic == b.harmony.tonic && a.harmony.scale == b.harmony.scale
        && a.harmony.mode == b.harmony.mode && a.harmony.quality == b.harmony.quality && a.harmony.mood == b.harmony.mood
        && a.voicing.inversion == b.voicing.inversion && a.voicing.spread == b.voicing.spread
        && a.voicing.smooth == b.voicing.smooth && a.voicing.autoBass == b.voicing.autoBass
        && a.voicing.bassOctave == b.voicing.bassOctave && a.mappings == b.mappings
        && a.keyboardMode == b.keyboardMode && a.transposeOctaves == b.transposeOctaves && a.octaveMappings == b.octaveMappings
        && a.sustain == b.sustain && a.divisi == b.divisi && a.progression == b.progression
        && a.midiBindings == b.midiBindings
        && a.inputChannel == b.inputChannel && a.outputChannel == b.outputChannel
        && x.mode == y.mode && x.intervalMs == y.intervalMs && x.gatePercent == y.gatePercent
        && x.velocityPercent == y.velocityPercent && x.humanTimeMs == y.humanTimeMs
        && x.humanVelocity == y.humanVelocity;
}

juce::String encode(const Preset& preset) { return juce::JSON::toString(json(preset)); }

juce::String encodeState(const State& state, const juce::var& palette)
{
    auto root = object({{"format", "KhordState"}, {"version", 1}, {"preset", json(state.preset)},
                        {"id", state.id}, {"modified", state.dirty}});
    if (!palette.isVoid()) root.getDynamicObject()->setProperty("palette", palette);
    return juce::JSON::toString(root, true);
}

juce::Result decode(const juce::String& text, Preset& target)
{
    if (text.isEmpty() || text.getNumBytesAsUTF8() > maxBytes)
        return juce::Result::fail("The preset file is empty or too large.");
    juce::var parsed;
    if (auto result = juce::JSON::parse(text, parsed); result.failed()) return result;
    return readJson(parsed, target);
}

juce::Result decodeState(const void* data, int size, State& target, juce::var* palette)
{
    if (data == nullptr || size <= 0 || size > maxBytes + khord::palette::maxStateBytes)
        return juce::Result::fail("Invalid project state size.");
    if (size == 4 && std::memcmp(data, "KHP0", 4) == 0)
    {
        target = {};
        if (palette != nullptr) *palette = juce::var{};
        return juce::Result::ok();
    }
    if (std::memchr(data, 0, static_cast<std::size_t>(size)) != nullptr)
        return juce::Result::fail("Invalid project state bytes.");
    const auto* bytes = static_cast<const char*>(data);
    if (!juce::CharPointer_UTF8::isValidString(bytes, size))
        return juce::Result::fail("Invalid project state encoding.");
    const auto text = juce::String::fromUTF8(bytes, size);
    juce::var parsed;
    if (auto result = juce::JSON::parse(text, parsed); result.failed()) return result;
    const Reader root(parsed);
    juce::String format;
    int version = 0;
    State next;
    if (!root.read("format", format) || format != "KhordState" || !root.read("version", version) || version != 1
        || !root.read("id", next.id) || (next.id.isNotEmpty() && !validId(next.id)) || !root.read("modified", next.dirty))
        return juce::Result::fail("Invalid project state header.");
    if (auto result = readJson(root.get("preset"), next.preset); result.failed()) return result;
    if (palette != nullptr) *palette = root.get("palette");
    target = std::move(next);
    return juce::Result::ok();
}

juce::Result readPreset(const juce::File& file, Preset& preset) { return decode(load(file), preset); }

juce::Result writePreset(const juce::File& file, const Preset& preset)
{
    if (!validName(preset.name) || !valid(preset.settings)) return juce::Result::fail("Invalid preset name or settings.");
    return write(file, encode(preset));
}

juce::File userDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Khord");
}

Preferences readPreferences(const juce::File& file)
{
    const Reader root(juce::JSON::parse(load(file)));
    Preferences result;
    int version = 0;
    if (!root.read("version", version) || version != 1) return {};
    if (!root.read("scale", result.scale) || result.scale < 75 || result.scale > 150 || result.scale % 25 != 0
        || !root.read("suggestions", result.suggestions) || !root.read("record", result.history.enabled)
        || !root.read("timing", result.history.timing) || !root.read("capacity", result.history.capacity)
        || result.history.capacity < 1 || result.history.capacity > static_cast<int>(HistorySnapshot::limits))
        return {};

    const Reader sections(root.get("sections"));
    sections.read("harmony", result.sections.harmony);
    sections.read("readout", result.sections.readout);
    sections.read("playControls", result.sections.playControls);
    sections.read("suggestions", result.sections.suggestions);
    sections.read("history", result.sections.history);
    sections.read("keyswitchLabels", result.sections.keyswitchLabels);

    const Reader size(root.get("editorSize"));
    size.read("width", result.editorSize.width);
    size.read("height", result.editorSize.height);
    result.editorSize = result.editorSize.constrained();
    KeyboardMode mode = KeyboardMode::full;
    if (root.read("keyboardMode", mode) && (mode == KeyboardMode::full || mode == KeyboardMode::singleOctave))
        result.keyboardMode = mode;
    return result;
}

juce::Result updatePreferences(const juce::File& file, const std::function<void(Preferences&)>& update)
{
    // Instances in the same process must also serialize the read and replacement.
    const std::lock_guard<std::mutex> guard(preferenceWrites);
    juce::InterProcessLock fileLock("KhordPreferences-" + juce::String::toHexString(file.getFullPathName().hashCode64()));
    if (!fileLock.enter(250)) return juce::Result::fail("Could not lock Khord preferences.");

    auto preferences = readPreferences(file);
    update(preferences);
    const auto& sections = preferences.sections;
    return write(file, juce::JSON::toString(object({{"version", 1}, {"scale", preferences.scale},
        {"suggestions", preferences.suggestions}, {"record", preferences.history.enabled},
        {"timing", preferences.history.timing}, {"capacity", preferences.history.capacity},
        {"editorSize", object({{"width", preferences.editorSize.width}, {"height", preferences.editorSize.height}})},
        {"keyboardMode", static_cast<int>(preferences.keyboardMode)},
        {"sections", object({{"harmony", sections.harmony}, {"readout", sections.readout},
                             {"playControls", sections.playControls}, {"suggestions", sections.suggestions},
                             {"history", sections.history}, {"keyswitchLabels", sections.keyswitchLabels}})}})));
}

Library::Library(juce::File path) : directory(std::move(path)) {}

std::vector<Record> Library::list() const
{
    std::vector<Record> result;
    for (const auto& entry : directory.findChildFiles(juce::File::findFiles, false, "*.khord"))
    {
        Record item;
        item.id = entry.getFileNameWithoutExtension();
        if (validId(item.id) && readPreset(entry, item.preset).wasOk()) result.push_back(std::move(item));
    }
    std::sort(result.begin(), result.end(), [](const Record& a, const Record& b)
    {
        return a.preset.name.compareIgnoreCase(b.preset.name) < 0;
    });
    return result;
}

juce::Result Library::save(const Record& record, bool creating)
{
    if (!validId(record.id) || !validName(record.preset.name)) return juce::Result::fail("Use a preset name of 1 to 64 characters.");
    const std::lock_guard<std::mutex> guard(libraryWrites);
    const auto file = directory.getChildFile(record.id + ".khord");
    if (!creating && !file.existsAsFile()) return juce::Result::fail("Preset is missing. Save as a new preset.");
    if (creating && file.exists()) return juce::Result::fail("Preset already exists.");
    for (const auto& item : list())
        if (item.id != record.id && item.preset.name.equalsIgnoreCase(record.preset.name))
            return juce::Result::fail("A preset with that name already exists.");
    return writePreset(file, record.preset);
}

juce::Result Library::remove(const juce::String& id)
{
    if (!validId(id)) return juce::Result::fail("Invalid preset ID.");
    const std::lock_guard<std::mutex> guard(libraryWrites);
    const auto file = directory.getChildFile(id + ".khord");
    if (!file.existsAsFile() || !file.deleteFile()) return juce::Result::fail("Could not delete the preset.");
    return juce::Result::ok();
}
}

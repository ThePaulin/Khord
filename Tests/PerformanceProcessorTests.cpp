#include "plugin/PerformanceProcessor.h"
#include "TestSupport.h"

static juce::Component* find(juce::Component& parent, const juce::String& name)
{
    if (parent.getName() == name) return &parent;
    for (auto* child : parent.getChildren())
        if (auto* result = find(*child, name)) return result;
    return nullptr;
}

static void screenshot(juce::Component& editor, const juce::File& target)
{
    auto stream = target.createOutputStream();
    CHECK(stream != nullptr && stream->setPosition(0) && stream->truncate().wasOk());
    CHECK(juce::PNGImageFormat().writeImageToStream(editor.createComponentSnapshot(editor.getLocalBounds()), *stream));
}

struct TestPlayHead final : public juce::AudioPlayHead
{
    bool playing = true;
    juce::int64 sample = 0;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying(playing);
        info.setTimeInSamples(sample);
        return info;
    }
};

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    PerformanceProcessor processor(juce::File{});
    CHECK(processor.acceptsMidi() && processor.producesMidi() && processor.hasEditor());
    CHECK(processor.getTotalNumInputChannels() == 0 && processor.getTotalNumOutputChannels() == 2);
    juce::MidiBuffer midi;
    midi.ensureSize(2048);
    const auto* storage = midi.data.getRawDataPointer();
    juce::AudioBuffer<float> audio(2, 128);
    processor.prepareToPlay(48000, 128);
    auto run = [&]
    {
        audio.setSample(0, 0, 1.0f);
        processor.processBlock(audio, midi);
        CHECK(audio.getSample(0, 0) == 0 && storage == midi.data.getRawDataPointer());
    };
    run();
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
    run();
    const auto physical = juce::MidiBuffer(midi);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
    run();
    CHECK(midi.getNumEvents() == 3);
    midi.clear();
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto* suggestion = dynamic_cast<juce::TextButton*>(find(*editor, "Chord suggestion 1"));
    CHECK(suggestion != nullptr && suggestion->getButtonText().isNotEmpty() && suggestion->isEnabled());
    auto* key = dynamic_cast<juce::TextButton*>(find(*editor, "C4 MIDI 60"));
    CHECK(key != nullptr);
    key->setState(juce::Button::buttonDown);
    run();
    CHECK(midi.getNumEvents() == 3 && midi.data == physical.data);
    midi.clear();
    key->setState(juce::Button::buttonNormal);
    run();
    CHECK(midi.getNumEvents() == 3);
    for (const auto e : midi) CHECK(e.data[0] == 0x80);

    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 5);
    run();
    midi.clear();
    processor.uiNote(60, true);
    run();
    CHECK(midi.getNumEvents() == 6);
    midi.clear();
    processor.releaseUi();
    run();
    CHECK(midi.getNumEvents() == 6); // Releasing the editor restores the held physical trigger.
    khord::ChordSnapshot snapshot;
    CHECK(processor.takeSnapshot(snapshot) && snapshot.trigger == 60);
    midi.clear();
    processor.panic();
    run();
    CHECK(midi.getNumEvents() == 3);

    midi.clear();
    processor.armLearn(true);
    midi.addEvent(juce::MidiMessage::noteOn(3, 18, static_cast<juce::uint8>(100)), 18);
    run();
    CHECK(midi.isEmpty() && processor.takeLearnedNote() == 18);
    midi.addEvent(juce::MidiMessage::noteOff(3, 18), 6);
    run();
    CHECK(midi.isEmpty());

    auto config = processor.readSettings();
    config.harmony.quality = khord::Quality::dominant13;
    config.voicing.autoBass = true;
    CHECK(processor.updateSettings(config));
    for (int block = 0; block < 40; ++block)
    {
        midi.clear();
        for (std::size_t i = 0; i < khord::ChordEngine::maxInputEvents; ++i)
            midi.addEvent(juce::MidiMessage::noteOn(1, 60 + static_cast<int>(i),
                                                   static_cast<juce::uint8>(100)), static_cast<int>(i));
        run();
        CHECK(midi.getNumEvents() <= static_cast<int>(khord::ChordEngine::maxOutputEvents));
    }
    midi.clear();
    for (int i = 0; i < 50; ++i) processor.uiNote(i, true);
    run();
    CHECK(midi.getNumEvents() == 8);
    midi.clear();
    run();
    CHECK(midi.isEmpty());

    TestPlayHead playhead;
    processor.setPlayHead(&playhead);
    midi.addEvent(juce::MidiMessage::noteOn(1, 66, static_cast<juce::uint8>(100)), 17);
    run();
    CHECK(midi.getNumEvents() == 8);
    midi.clear();
    playhead.sample += audio.getNumSamples();
    run();
    CHECK(midi.isEmpty());
    playhead.sample += 24000; // Seek while playing.
    run();
    CHECK(midi.getNumEvents() == 8);
    midi.clear();
    playhead.sample += audio.getNumSamples();
    midi.addEvent(juce::MidiMessage::noteOn(1, 66, static_cast<juce::uint8>(100)), 0);
    run();
    CHECK(midi.getNumEvents() == 8);
    playhead.playing = false;
    midi.clear();
    run();
    CHECK(midi.getNumEvents() == 8);
    processor.setPlayHead(nullptr);
    midi.clear();

    // Project state and preset validation use the same codec and never restore notes.
    using namespace khord::presets;
    const auto temporary = juce::File::getSpecialLocation(juce::File::tempDirectory)
        .getChildFile("khord-test-" + juce::Uuid().toString());
    CHECK(temporary.createDirectory().wasOk());
    Library library(temporary.getChildFile("Presets"));
    Record record {juce::Uuid().toString(), {"Extended voicing", config}};
    record.preset.settings.performance.humanVelocity = 7;
    record.preset.settings.mappings.count = 1;
    record.preset.settings.mappings.entries[0] = {24, khord::SwitchTarget::inversion, 2, khord::SwitchMode::momentary};
    record.preset.settings.octaveMappings.entries[0].mode = khord::SwitchMode::momentary;
    CHECK(library.save(record, true).wasOk());
    const auto items = library.list();
    CHECK(items.size() == 1 && items[0].id == record.id && sameSettings(items[0].preset.settings, record.preset.settings));
    auto duplicate = record;
    duplicate.id = juce::Uuid().toString();
    CHECK(library.save(duplicate, true).failed());
    const auto exported = temporary.getChildFile("Copy.khord");
    CHECK(writePreset(exported, record.preset).wasOk());
    Preset parsed;
    CHECK(readPreset(exported, parsed).wasOk() && sameSettings(parsed.settings, record.preset.settings));
    CHECK(decode(encode(record.preset).replace("\"version\": 3", "\"version\": 1"), parsed).wasOk());
    CHECK(parsed.settings.performance.humanVelocity == 0);
    CHECK(decode(encode(record.preset).replace("\"version\": 3", "\"version\": 2"), parsed).wasOk());
    CHECK(parsed.settings.performance.humanVelocity == 7 && !parsed.settings.singleOctave()
        && parsed.settings.transposeOctaves == 0 && parsed.settings.octaveMappings == khord::defaultOctaveMappings());
    CHECK(decode(encode(record.preset).replace("\"version\": 3", "\"version\": 99"), parsed).failed());
    CHECK(decode("{\"format\":\"KhordPreset\"}", parsed).failed());
    auto invalid = record.preset;
    invalid.settings.outputChannel = 17;
    CHECK(decode(encode(invalid), parsed).failed());

    processor.recallPreset(record);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
    run();
    CHECK(midi.getNumEvents() == 8);
    auto changed = processor.readSettings();
    changed.voicing.inversion = 1;
    CHECK(processor.updateSettings(changed) && processor.presetState().dirty);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    midi.clear();
    run();
    CHECK(midi.getNumEvents() == 8);
    for (const auto event : midi) CHECK(event.data[0] == 0x80);
    CHECK(sameSettings(processor.readSettings(), changed) && processor.presetState().dirty);
    midi.clear();
    run();
    CHECK(midi.isEmpty());
    CHECK(library.remove(record.id).wasOk() && library.list().empty());
    CHECK(temporary.deleteRecursively());

    auto* settings = dynamic_cast<juce::TextButton*>(find(*editor, "Settings"));
    CHECK(settings != nullptr && settings->isVisible());
    if (argc > 1)
        screenshot(*editor, juce::File(juce::String(argv[1])).getChildFile("performance.png"));
    editor->setSize(840, 680);
    auto* presets = dynamic_cast<juce::TextButton*>(find(*editor, "Presets"));
    CHECK(presets != nullptr);
    presets->onClick();
    auto* libraryView = find(*editor, "Saved presets");
    CHECK(libraryView != nullptr && libraryView->isVisible() && libraryView->getHeight() > 80);
    if (argc > 1)
        screenshot(*editor, juce::File(juce::String(argv[1])).getChildFile("presets.png"));
    auto* back = dynamic_cast<juce::TextButton*>(find(*editor, "Performance"));
    CHECK(back != nullptr && back->isVisible());
    back->onClick();
    settings->onClick();
    auto* mapping = find(*editor, "Keyswitch mapping table");
    auto* learn = find(*editor, "Learn note");
    CHECK(mapping != nullptr && mapping->isVisible() && mapping->getHeight() >= 96);
    CHECK(learn != nullptr && learn->isVisible() && learn->getParentComponent()->getLocalBounds().contains(learn->getBounds()));
    for (const auto dpi : {1.0f, 1.5f, 2.0f})
    {
        editor->setScaleFactor(dpi);
        editor->setSize(840, 680);
        CHECK(learn->getParentComponent()->getLocalBounds().contains(learn->getBounds()));
        CHECK(mapping->getParentComponent()->getLocalBounds().contains(mapping->getBounds()));
    }
    editor->setScaleFactor(1.0f);
    if (argc > 1)
        screenshot(*editor, juce::File(juce::String(argv[1])).getChildFile("settings.png"));

    back->onClick();
    auto* layout = dynamic_cast<juce::ComboBox*>(find(*editor, "Keyboard"));
    auto* style = dynamic_cast<juce::ComboBox*>(find(*editor, "Play style"));
    auto* octaveUp = dynamic_cast<juce::TextButton*>(find(*editor, "Octave +"));
    auto* switchKey = dynamic_cast<juce::TextButton*>(find(*editor, "C2 MIDI 36"));
    auto* silentKey = dynamic_cast<juce::TextButton*>(find(*editor, "G4 MIDI 67"));
    auto* playableKey = dynamic_cast<juce::TextButton*>(find(*editor, "C5 MIDI 72"));
    CHECK(layout && style && octaveUp && switchKey && silentKey && playableKey);
    layout->setSelectedId(static_cast<int>(khord::KeyboardMode::singleOctave) + 1, juce::sendNotificationSync);
    CHECK(processor.readSettings().singleOctave());
    CHECK(switchKey->isEnabled());
    CHECK(!silentKey->isEnabled());
    CHECK(playableKey->isEnabled());
    if (argc > 1)
        screenshot(*editor, juce::File(juce::String(argv[1])).getChildFile("c5-only.png"));
    octaveUp->onClick();
    CHECK(processor.readSettings().transposeOctaves == 1);
    style->setSelectedId(static_cast<int>(khord::PerformanceMode::freePlay) + 1, juce::sendNotificationSync);
    playableKey->setState(juce::Button::buttonDown);
    run();
    CHECK(midi.getNumEvents() == 1 && (*midi.begin()).data[1] == 84);
    midi.clear();
    playableKey->setState(juce::Button::buttonNormal);
    run();
    CHECK(midi.getNumEvents() == 1 && (*midi.begin()).data[0] == 0x80 && (*midi.begin()).data[1] == 84);
    processor.getStateInformation(state);
    PerformanceProcessor restored(juce::File{});
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(sameSettings(restored.readSettings(), processor.readSettings()));

    // Dense panics use the storage reserved during prepareToPlay, even after repeated use.
    restored.prepareToPlay(48000, 128);
    auto manual = restored.readSettings();
    manual.keyboardMode = khord::KeyboardMode::full;
    CHECK(restored.updateSettings(manual));
    const juce::uint8* enlargedStorage = nullptr;
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int channel = 1; channel <= 16; ++channel)
        {
            midi.clear();
            for (int note = 0; note < 128; ++note)
                midi.addEvent(juce::MidiMessage::noteOn(channel, note, static_cast<juce::uint8>(71)), note);
            restored.processBlock(audio, midi);
            CHECK(midi.getNumEvents() == 128);
            for (const auto event : midi) CHECK(event.data[0] == (0x90 | (channel - 1)) && event.data[1] == event.samplePosition);
        }
        midi.clear();
        restored.panic();
        if (pass == 1) midi.addEvent(juce::MidiMessage::noteOn(3, 72, static_cast<juce::uint8>(99)), 8);
        restored.processBlock(audio, midi);
        CHECK(midi.getNumEvents() == khord::midiNoteAddresses);
        if (pass == 0) enlargedStorage = midi.data.getRawDataPointer();
        CHECK(enlargedStorage == midi.data.getRawDataPointer());
    }
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOff(3, 72), 3);
    restored.processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 2);
    auto deferred = midi.begin();
    CHECK((*deferred).data[0] == 0x92 && (*deferred).data[1] == 72 && (*deferred).samplePosition == 0);
    ++deferred;
    CHECK((*deferred).data[0] == 0x82 && (*deferred).data[1] == 72 && (*deferred).samplePosition == 3);
}

#include "plugin/PerformanceProcessor.h"
#include "plugin/OrchestrationMidi.h"
#include "plugin/OrchestrationPanel.h"
#include "plugin/PalettePanel.h"
#include "engine/MoodPlanner.h"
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

static void testSuggestionHighlights(const juce::File& screenshotDirectory)
{
    const auto processor = std::make_unique<PerformanceProcessor>(juce::File{});
    auto config = processor->readSettings();
    config.harmony.tonic = 4; // E major supplies both natural and accidental roots.
    config.harmony.mode = khord::Mode::diatonic;
    CHECK(processor->updateSettings(config));
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());
    auto* section = dynamic_cast<juce::TextButton*>(find(*editor, "Suggestions"));
    auto* layout = dynamic_cast<juce::ComboBox*>(find(*editor, "Keyboard"));
    auto* style = dynamic_cast<juce::ComboBox*>(find(*editor, "Play style"));
    CHECK(section && layout && style);
    const auto fill = [](juce::Component& key)
    {
        const auto bounds = key.getLocalBounds();
        return key.createComponentSnapshot(bounds).getPixelAt(bounds.getCentreX(), bounds.getCentreY());
    };
    constexpr std::array roots {64, 71, 69, 61};
    constexpr std::array names {"E4", "B4", "A4", "C#4"};
    std::array<juce::Component*, roots.size()> keys {};
    section->onClick();
    layout->onChange();
    std::array<juce::Colour, roots.size()> base;
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        keys[i] = find(*editor, juce::String(names[i]) + " MIDI " + juce::String(roots[i]));
        CHECK(keys[i] != nullptr && !keys[i]->getDescription().contains("Chord suggestion"));
        base[i] = fill(*keys[i]);
    }
    section->onClick();
    layout->onChange();
    const juce::Colour green(0xff6ddd66);
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        CHECK(keys[i]->getDescription().contains("Chord suggestion " + juce::String(i + 1)));
        CHECK(fill(*keys[i]) == base[i].overlaidWith(green.withAlpha(1.0f - static_cast<float>(i) * 0.1f)));
    }
    if (screenshotDirectory != juce::File{})
        screenshot(*editor, screenshotDirectory.getChildFile("suggestion-highlights.png"));

    processor->setSuggestionsEnabled(false);
    layout->onChange();
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        CHECK(!keys[i]->getDescription().contains("Chord suggestion"));
        CHECK(fill(*keys[i]) == base[i]);
    }
    processor->setSuggestionsEnabled(true);
    layout->onChange();
    CHECK(keys.front()->getDescription().contains("Chord suggestion 1"));
    config.harmony.tonic = 0;
    CHECK(processor->updateSettings(config));
    layout->onChange();
    auto* newFirst = find(*editor, "C4 MIDI 60");
    CHECK(newFirst != nullptr && newFirst->getDescription().contains("Chord suggestion 1"));
    CHECK(!keys.front()->getDescription().contains("Chord suggestion") && fill(*keys.front()) == base.front());
    style->setSelectedId(static_cast<int>(khord::PerformanceMode::freePlay) + 1, juce::sendNotificationSync);
    CHECK(!newFirst->getDescription().contains("Chord suggestion"));
}

static void testEditorPreferences(const juce::File& file)
{
    using namespace khord::presets;
    CHECK(file.replaceWithText(R"({"version":1,"scale":75,"suggestions":true,"record":false,"timing":true,"capacity":12})"));

    const auto firstInstance = std::make_unique<PerformanceProcessor>(file);
    const auto secondInstance = std::make_unique<PerformanceProcessor>(file);
    auto& first = *firstInstance;
    auto& second = *secondInstance;
    juce::MemoryBlock fullProject;
    first.getStateInformation(fullProject);

    const auto button = [](juce::Component& editor, const char* name) -> juce::TextButton&
    {
        auto* toggle = dynamic_cast<juce::TextButton*>(find(editor, name));
        CHECK(toggle != nullptr);
        return *toggle;
    };
    std::unique_ptr<juce::AudioProcessorEditor> editor(first.createEditor());
    std::unique_ptr<juce::AudioProcessorEditor> otherEditor(second.createEditor());
    const auto keyboard = [](juce::Component& editor) -> juce::ComboBox&
    {
        auto* picker = dynamic_cast<juce::ComboBox*>(find(editor, "Keyboard"));
        CHECK(picker != nullptr);
        return *picker;
    };
    CHECK(editor->getWidth() == 1100 && editor->getHeight() == 700);
    CHECK(!first.readSettings().singleOctave());
    keyboard(*editor).setSelectedId(2, juce::sendNotificationSync);
    CHECK(first.readSettings().singleOctave());
    juce::MemoryBlock before;
    first.getStateInformation(before);

    for (const auto* name : {"Harmony", "Chord readout", "Play controls", "Suggestions", "Keyswitch labels"})
        CHECK(button(*editor, name).getToggleState());
    CHECK(!button(*editor, "History").getToggleState());

    for (const auto* name : {"Harmony", "Play controls", "Suggestions", "History", "Keyswitch labels"})
        button(*editor, name).onClick();
    juce::MemoryBlock after;
    first.getStateInformation(after);
    CHECK(before == after);

    // An already-open editor and a stale processor can each change one preference.
    button(*otherEditor, "Chord readout").onClick();
    second.setUiScale(125);
    editor->setSize(1300, 810);
    editor->setSize(1340, 840);
    CHECK(readPreferences(file).editorSize.width == 1100);
    auto settledSize = readPreferences(file).editorSize;
    const auto resizeWaitStart = juce::Time::getMillisecondCounter();
    while ((settledSize.width != 1340 || settledSize.height != 840)
           && juce::Time::getMillisecondCounter() - resizeWaitStart < 2000)
    {
        juce::Thread::sleep(20);
        juce::Timer::callPendingTimersSynchronously();
        settledSize = readPreferences(file).editorSize;
    }
    CHECK(settledSize.width == 1340 && settledSize.height == 840);

    editor->setSize(1260, 780);
    editor.reset();
    otherEditor.reset();

    const auto checkLayout = [&](juce::AudioProcessorEditor& reopened)
    {
        CHECK(reopened.getWidth() == 1260 && reopened.getHeight() == 780);
        CHECK(keyboard(reopened).getSelectedId() == 2);
        for (const auto* name : {"Harmony", "Chord readout", "Play controls", "Suggestions", "Keyswitch labels"})
            CHECK(!button(reopened, name).getToggleState());
        CHECK(button(reopened, "History").getToggleState());
        CHECK(button(reopened, "Keyswitch labels").isVisible());
        CHECK(!find(reopened, "Scale")->isVisible() && !find(reopened, "Play style")->isVisible());
        CHECK(!find(reopened, "Chord suggestion 1")->isVisible() && find(reopened, "Replay all")->isVisible());
    };
    editor.reset(first.createEditor());
    checkLayout(*editor);
    editor.reset();

    const auto restartedInstance = std::make_unique<PerformanceProcessor>(file);
    auto& restarted = *restartedInstance;
    CHECK(restarted.readSettings().singleOctave() && !restarted.presetState().dirty);
    editor.reset(restarted.createEditor());
    checkLayout(*editor);
    editor.reset();

    restarted.setStateInformation(fullProject.getData(), static_cast<int>(fullProject.getSize()));
    CHECK(!restarted.readSettings().singleOctave());
    first.recallPreset({{}, {"Full", {}}});
    CHECK(!first.readSettings().singleOctave());
    const auto preferences = readPreferences(file);
    CHECK(preferences.scale == 125 && preferences.suggestions && !preferences.history.enabled
        && preferences.history.timing && preferences.history.capacity == 12);
    CHECK(preferences.keyboardMode == khord::KeyboardMode::singleOctave);

    editor.reset(second.createEditor());
    keyboard(*editor).setSelectedId(2, juce::sendNotificationSync);
    keyboard(*editor).setSelectedId(1, juce::sendNotificationSync);
    CHECK(readPreferences(file).keyboardMode == khord::KeyboardMode::full);
    editor.reset();

    CHECK(updatePreferences(file, [](auto& prefs)
    {
        prefs.editorSize = {10, 9000};
        prefs.keyboardMode = static_cast<khord::KeyboardMode>(99);
    }).wasOk());
    const auto constrained = readPreferences(file);
    CHECK(constrained.editorSize.width == EditorSize::minWidth && constrained.editorSize.height == EditorSize::maxHeight);
    CHECK(constrained.keyboardMode == khord::KeyboardMode::full);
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

static void testControllerRouting()
{
    PerformanceProcessor processor(juce::File{});
    juce::AudioBuffer<float> audio(2, 128);
    juce::MidiBuffer midi;
    midi.ensureSize(2048 * 9);
    processor.prepareToPlay(48000, 128);
    auto settings = processor.readSettings();
    settings.inputChannel = 3;
    settings.outputChannel = 11;
    CHECK(processor.updateSettings(settings));

    const auto send = [&](int channel, int controller, int value, int sample)
    {
        midi.addEvent(juce::MidiMessage::controllerEvent(channel, controller, value), sample);
    };
    const auto expect = [&](std::initializer_list<khord::Event> events)
    {
        processor.processBlock(audio, midi);
        CHECK(midi.getNumEvents() == static_cast<int>(events.size()));
        auto actual = midi.begin();
        for (const auto& event : events)
        {
            const auto message = *actual++;
            CHECK(message.numBytes == 3 && message.samplePosition == event.sample);
            CHECK(message.data[0] == event.status && message.data[1] == event.note && message.data[2] == event.velocity);
        }
        midi.clear();
    };

    send(4, 1, 33, 1); // Filter the other input channel.
    send(3, 64, 127, 7);
    midi.addEvent(juce::MidiMessage::noteOn(3, 60, static_cast<juce::uint8>(100)), 7);
    send(3, 74, 31, 7);
    midi.addEvent(juce::MidiMessage::pitchWheel(3, 5000), 9);
    expect({{7, 0xba, 64, 127}, {7, 0x9a, 60, 100}, {7, 0x9a, 64, 100}, {7, 0x9a, 67, 100}, {7, 0xba, 74, 31}});

    send(4, 120, 0, 5); // The existing panic works from any channel.
    send(3, 64, 0, 20);
    expect({{5, 0x8a, 60, 0}, {5, 0x8a, 64, 0}, {5, 0x8a, 67, 0}, {5, 0xba, 120, 0}, {20, 0xba, 64, 0}});

    for (int controller = 0; controller < 128; ++controller) send(3, controller, 127 - controller, controller);
    processor.processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 128);
    for (const auto message : midi)
    {
        CHECK(message.numBytes == 3 && message.data[0] == 0xba);
        CHECK(message.data[1] == message.samplePosition && message.data[2] == 127 - message.samplePosition);
    }
    midi.clear();

    settings.inputChannel = 0;
    settings.performance.mode = khord::PerformanceMode::freePlay;
    CHECK(processor.updateSettings(settings));
    send(16, 11, 41, 4);
    send(3, 99, 1, 8);
    send(3, 98, 2, 8);
    send(3, 6, 99, 8);
    send(3, 38, 3, 8);
    midi.addEvent(juce::MidiMessage::noteOn(3, 60, static_cast<juce::uint8>(100)), 8);
    send(16, 123, 0, 10);
    expect({{4, 0xbf, 11, 41}, {8, 0xb2, 99, 1}, {8, 0xb2, 98, 2}, {8, 0xb2, 6, 99}, {8, 0xb2, 38, 3},
            {8, 0x92, 60, 100}, {10, 0x82, 60, 0}, {10, 0xbf, 123, 0}});

    settings.performance.mode = khord::PerformanceMode::block;
    CHECK(processor.updateSettings(settings));
    const juce::uint8* storage = nullptr;
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int i = 0; i < 2047; ++i) send(3, 1, i % 128, i / 16);
        midi.addEvent(juce::MidiMessage::noteOn(3, 60, static_cast<juce::uint8>(100)), 127);
        processor.processBlock(audio, midi);
        CHECK(midi.getNumEvents() == 2048);
        if (pass == 0) storage = midi.data.getRawDataPointer();
        CHECK(midi.data.getRawDataPointer() == storage);
        const auto note = midi.findNextSamplePosition(127);
        int notes = 0;
        const int chord[] {60, 64, 67};
        for (auto event = note; event != midi.end(); ++event)
        {
            const auto message = *event;
            if (message.data[0] == 0xba) continue;
            CHECK(message.data[0] == 0x9a && notes < 3 && message.data[1] == chord[notes]);
            ++notes;
        }
        CHECK(notes == 3);
        midi.clear();
        midi.addEvent(juce::MidiMessage::noteOff(3, 60), 1);
        expect({{1, 0x8a, 60, 0}, {1, 0x8a, 64, 0}, {1, 0x8a, 67, 0}});
    }

    for (int note = 60; note < 73; ++note)
        midi.addEvent(juce::MidiMessage::noteOn(3, note, static_cast<juce::uint8>(100)), note);
    send(3, 1, 48, 80);
    expect({{80, 0xba, 1, 48}}); // The note limit still applies during controller routing.

    settings.divisi = true;
    settings.inputChannel = 3;
    CHECK(processor.updateSettings(settings));
    for (const auto style : {khord::PerformanceMode::block, khord::PerformanceMode::freePlay})
    {
        settings.performance.mode = style;
        CHECK(processor.updateSettings(settings));
        send(4, 1, 0, 0); // The filter still applies before fan-out.
        for (int cc = 0; cc < 128; ++cc) send(3, cc, 127 - cc, cc);
        processor.processBlock(audio, midi);
        CHECK(midi.getNumEvents() == 2048);
        int index = 0;
        for (const auto& message : midi)
        {
            CHECK(message.data[0] == (0xb0 | (index % 16)));
            CHECK(message.samplePosition == index / 16 && message.data[1] == index / 16);
            CHECK(message.data[2] == 127 - index / 16);
            ++index;
        }
        midi.clear();
    }

    settings.performance.mode = khord::PerformanceMode::block;
    CHECK(processor.updateSettings(settings));
    for (int i = 0; i < 128; ++i) send(3, 64, i, i);
    midi.addEvent(juce::MidiMessage::noteOn(3, 60, static_cast<juce::uint8>(100)), 127);
    processor.processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 127 * 16 + 3);
    const auto firstNote = midi.findNextSamplePosition(127);
    CHECK((*firstNote).data[0] == 0x92 && (*firstNote).data[1] == 60);
    midi.clear();
    send(4, 123, 0, 3); // Panic still clears notes and broadcasts from a filtered input.
    processor.processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 19);
    int index = 0;
    for (const auto& message : midi)
    {
        const auto status = index < 3 ? 0x82 - index : 0xb0 + index - 3;
        CHECK(message.data[0] == status && message.samplePosition == 3);
        ++index;
    }
}

static void testMoodEditor(const juce::File& screenshotDirectory)
{
    const auto instance = std::make_unique<PerformanceProcessor>(juce::File{});
    auto& processor = *instance;
    auto config = processor.readSettings();
    config.harmony.mode = khord::Mode::diatonic;
    CHECK(processor.updateSettings(config));
    processor.prepareToPlay(48000, 128);
    juce::AudioBuffer<float> audio(2, 128);
    juce::MidiBuffer midi;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    editor->setSize(840, 680);
    auto* divisi = dynamic_cast<juce::ToggleButton*>(find(*editor, "Divisi"));
    CHECK(divisi && divisi->isVisible() && divisi->isEnabled() && !divisi->getToggleState());
    CHECK(editor->getLocalBounds().contains(divisi->getBounds()));
    divisi->setToggleState(true, juce::sendNotificationSync);
    CHECK(processor.readSettings().divisi);
    divisi->setToggleState(false, juce::sendNotificationSync);
    CHECK(!processor.readSettings().divisi);
    auto* mood = dynamic_cast<juce::ComboBox*>(find(*editor, "Mood"));
    auto* last = dynamic_cast<juce::TextButton*>(find(*editor, "Chord suggestion 4"));
    auto* first = dynamic_cast<juce::TextButton*>(find(*editor, "Chord suggestion 1"));
    CHECK(mood && last && first && mood->isVisible() && mood->getSelectedId() == 1);
    CHECK(mood->getRight() < first->getX());
    mood->setSelectedId(static_cast<int>(khord::Mood::tense) + 1, juce::sendNotificationSync);
    CHECK(processor.readSettings().harmony.mood == khord::Mood::tense);
    CHECK(last->getDescription().startsWith("Secondary dominant"));
    processor.processBlock(audio, midi);
    CHECK(midi.isEmpty());
    last->setState(juce::Button::buttonDown);
    processor.processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 4);
    midi.clear();
    last->setState(juce::Button::buttonNormal);
    processor.processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 4);

    // Reopening the editor between chords still offers the way back.
    khord::ChordSnapshot consumed;
    CHECK(processor.takeSnapshot(consumed) && consumed.departure == khord::SuggestionKind::secondaryDominant);
    editor.reset();
    editor.reset(processor.createEditor());
    editor->setSize(840, 680);
    first = dynamic_cast<juce::TextButton*>(find(*editor, "Chord suggestion 1"));
    CHECK(first && first->getButtonText() == "Home  C4");
    if (screenshotDirectory != juce::File{}) screenshot(*editor, screenshotDirectory.getChildFile("mood-home.png"));
    midi.clear();
    first->setState(juce::Button::buttonDown);
    processor.processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 3);
    for (const auto event : midi) CHECK(event.data[1] == 60 || event.data[1] == 64 || event.data[1] == 67);
    midi.clear();
    first->setState(juce::Button::buttonNormal);
    processor.processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 3);
    CHECK(processor.readSettings().harmony.mode == khord::Mode::diatonic);

    mood = dynamic_cast<juce::ComboBox*>(find(*editor, "Mood"));
    last = dynamic_cast<juce::TextButton*>(find(*editor, "Chord suggestion 4"));
    CHECK(mood && last && mood->getNumItems() == static_cast<int>(khord::Mood::count));
    for (int i = static_cast<int>(khord::Mood::wonder); i < mood->getNumItems(); ++i)
    {
        CHECK(mood->getItemText(i) == khord::moodNames[static_cast<std::size_t>(i)]);
        mood->setSelectedId(i + 1, juce::sendNotificationSync);
        CHECK(processor.readSettings().harmony.mood == static_cast<khord::Mood>(i));
        midi.clear();
        processor.processBlock(audio, midi);
        CHECK(midi.isEmpty());
    }
    mood->setSelectedId(static_cast<int>(khord::Mood::suspense) + 1, juce::sendNotificationSync);
    CHECK(last->getButtonText().contains("/C") && last->getButtonText().endsWith("*"));
    last->setState(juce::Button::buttonDown);
    processor.processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 4 && (*midi.begin()).data[1] == 36);
    midi.clear();
    last->setState(juce::Button::buttonNormal);
    processor.processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 4 && (*midi.begin()).data[1] == 36);
}

static void testMidiPreview()
{
    namespace preview = khord::preview;
    namespace orch = khord::orchestration;
    auto processor = std::make_unique<PerformanceProcessor>(juce::File{});
    processor->prepareToPlay(48000, 4096);
    juce::MidiBuffer midi;
    midi.ensureSize(2048 * 9);
    juce::AudioBuffer<float> audio(2, 4096);
    const auto run = [&](int samples, bool bypass = false)
    {
        audio.setSize(2, samples, false, false, true);
        if (bypass) processor->processBlockBypassed(audio, midi);
        else processor->processBlock(audio, midi);
        std::vector<khord::Event> events;
        for (const auto event : midi)
            events.push_back({event.samplePosition, event.data[0], event.data[1], event.data[2]});
        midi.clear();
        return events;
    };
    run(313);
    auto& player = processor->midiPreview();
    orch::Sketch sketch;
    sketch.conductor.addEvent(juce::MidiMessage::tempoMetaEvent(250000), 480);
    sketch.conductor.addEvent(juce::MidiMessage::timeSignatureMetaEvent(3, 8), 480);
    const std::vector<orch::Note> melody {{0, 720, 60, 91}, {720, 960, 61, 92}};
    const std::vector<orch::Note> harmony {{0, 480, 60, 78}, {480, 960, 65, 79}};
    auto begin = [&](bool perVoice)
    {
        preview::Routing routing;
        routing.shared = 5;
        routing.perVoice = perVoice;
        routing.channels[0] = 3;
        routing.channels[1] = 12;
        player.play(preview::prepare(sketch, 480, 1200, preview::score,
            {{melody, routing.channel(0)}, {harmony, routing.channel(1)}}));
    };
    begin(false);
    auto events = run(1000);
    CHECK(events.size() == 1 && events[0].status == 0x94 && events[0].velocity == 91 && events[0].sample == 0);
    const auto before = player.read();
    player.pause();
    events = run(500);
    CHECK(events.size() == 1 && events[0].status == 0x84 && events[0].sample == 0);
    CHECK(player.read().mode == preview::Mode::paused && player.read().tick == before.tick);
    CHECK(run(991).empty() && player.read().tick == before.tick);
    player.resume();
    events = run(23001);
    CHECK(events.size() == 2 && events[0].note == 60 && events[0].sample == 0);
    CHECK(events[1].note == 65 && events[1].sample == 23000);
    const auto atChange = player.read();
    CHECK(atChange.bar == 2 && atChange.beat == 1 && std::abs(atChange.tick - 480.04) < 0.001);
    events = run(6000);
    CHECK(events.size() == 2 && events[0].status == 0x84 && events[0].note == 60 && events[0].sample == 5999);
    CHECK(events[1].status == 0x94 && events[1].note == 61 && events[1].sample == 5999);
    CHECK(player.read().beat == 2);
    // Replacing the preview first releases both old addresses.
    begin(true);
    events = run(16);
    CHECK(events.size() == 4 && events[0].status == 0x84 && events[1].status == 0x84);
    CHECK(events[2].status == 0x92 && events[3].status == 0x9b);
    player.stop();
    events = run(128);
    CHECK(events.size() == 2 && events[0].status == 0x82 && events[1].status == 0x8b);
    CHECK(run(128).empty());
    begin(true);
    CHECK(run(128).size() == 2);
    processor->panic();
    CHECK(run(128).size() == 2 && player.read().mode == preview::Mode::stopped);
    CHECK(run(128).empty());
    begin(true);
    CHECK(run(128).size() == 2);
    midi.addEvent(juce::MidiMessage::allNotesOff(1), 10);
    CHECK(run(128).size() == 3 && player.read().mode == preview::Mode::stopped);
    begin(true);
    CHECK(run(128).size() == 2);
    CHECK(run(128, true).size() == 2 && run(128).empty());

    TestPlayHead host;
    host.playing = false;
    processor->setPlayHead(&host);
    begin(true);
    CHECK(run(128).size() == 2);
    host.playing = true;
    host.sample = 0;
    CHECK(run(128).size() == 2 && player.read().mode == preview::Mode::stopped);
    host.sample = 128;
    begin(true);
    CHECK(run(128).size() == 2);
    host.sample = 9000;
    CHECK(run(128).size() == 2 && player.read().mode == preview::Mode::stopped);
    host.sample = 9128;
    begin(true);
    CHECK(run(128).size() == 2);
    host.playing = false;
    CHECK(run(128).size() == 2 && player.read().mode == preview::Mode::stopped);
    processor->setPlayHead(nullptr);

    begin(true);
    events = run(48001);
    CHECK(events.size() == 8 && player.read().mode == preview::Mode::stopped);
    CHECK(run(128).empty());
}

static juce::TextButton& button(juce::Component& parent, const char* name)
{
    auto* result = dynamic_cast<juce::TextButton*>(find(parent, name));
    CHECK(result != nullptr);
    return *result;
}

static void choose(juce::Component& parent, const char* name, int id)
{
    auto* menu = dynamic_cast<juce::ComboBox*>(find(parent, name));
    CHECK(menu != nullptr && menu->isEnabled());
    menu->setSelectedId(id, juce::sendNotificationSync);
}

static void setNoteField(juce::Component& editor, const char* name, int value)
{
    auto* field = dynamic_cast<juce::TextEditor*>(find(editor, name));
    CHECK(field != nullptr && field->isEnabled());
    field->setText(juce::String(value), false);
    field->onReturnKey();
}

static bool hasNote(const juce::MidiMessageSequence& track, khord::orchestration::Note note, int channel)
{
    for (const auto* event : track)
        if (const auto& message = event->message; message.isNoteOn() && message.getChannel() == channel
            && message.getNoteNumber() == note.pitch && message.getVelocity() == note.velocity
            && message.getTimeStamp() == note.start && event->noteOffObject
            && event->noteOffObject->message.getTimeStamp() == note.end)
            return true;
    return false;
}

static void dragGesture(juce::Component& component, juce::Point<float> start, juce::Point<float> end)
{
    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const auto event = [&](juce::Point<float> at, bool dragged)
    {
        return juce::MouseEvent(source, at, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0,
                                &component, &component, now, start, now, 1, dragged);
    };
    component.mouseDown(event(start, false));
    component.mouseDrag(event(end, true));
    component.mouseUp(event(end, true));
}

static float rollX(juce::Component& roll, double fraction)
{
    return 55.0f + static_cast<float>(fraction * (roll.getWidth() - 55));
}

static void selectRollNote(juce::Component& roll, const std::vector<khord::orchestration::Note>& notes, int endTick)
{
    int low = 127, high = 0;
    for (const auto& note : notes)
    {
        low = std::min(low, note.pitch);
        high = std::max(high, note.pitch);
    }
    low = std::max(0, low - 3);
    high = std::min(127, std::max(low + 11, high + 3));
    low = std::min(low, high - 11);
    const auto& note = notes.front();
    const auto x = rollX(roll, (note.start + (note.end - note.start) * 0.25) / endTick);
    const auto y = 28.0f + (high - note.pitch + 0.5f) * (roll.getHeight() - 67) / (high - low + 1);
    dragGesture(roll, {x, y}, {x, y});
}

static void testNoteEditorRoll()
{
    MidiNoteEditor editor;
    MidiNoteEditor::History history;
    khord::NoteEdit edit;
    editor.setSize(760, 235);
    editor.setHasLayers(false, 0);
    editor.open("Test part", {{100, 230, 60, 80}}, {}, history, 480, 480, khord::orchestration::maxTick,
                [&](khord::NoteEdit next) { edit = std::move(next); });
    auto* roll = find(editor, "Piano roll and velocity lane");
    CHECK(roll && !find(editor, "MIDI note list"));
    const auto x = [&](int tick) { return rollX(*roll, tick / 480.0); };
    const auto y = [&](float row) { return 28.0f + row * (roll->getHeight() - 67) / 12.0f; };
    // Fit places MIDI 60 three rows above the bottom of this twelve-row view.
    dragGesture(*roll, {x(130), y(8.5f)}, {x(150), y(7.5f)});
    CHECK(edit && edit->front().start == 120 && edit->front().end == 250 && edit->front().pitch == 61);
    CHECK(dynamic_cast<juce::TextEditor&>(*find(editor, "Note pitch")).getText() == "61");
    dragGesture(*roll, {x(250) - 2, y(8.5f)}, {x(280) - 2, y(8.5f)});
    CHECK(edit->front().start == 120 && edit->front().end == 280);
    dragGesture(*roll, {x(120) + 1, static_cast<float>(roll->getHeight() - 4)},
                      {x(120) + 1, static_cast<float>(roll->getHeight() - 20)});
    CHECK(edit->front().velocity == 73);
    CHECK(dynamic_cast<juce::TextEditor&>(*find(editor, "Note velocity")).getText() == "73");
}

static void testNoteEditorGroup()
{
    MidiNoteEditor editor;
    MidiNoteEditor::History history;
    khord::NoteEdit edit;
    int commits = 0;
    editor.setSize(760, 235);
    editor.setHasLayers(false, 0);
    editor.open("Test part", {{100, 160, 60, 80}, {220, 280, 64, 90}, {360, 420, 60, 70}},
                {}, history, 480, 480, 480, [&](khord::NoteEdit next) { edit = std::move(next); ++commits; });
    auto* roll = find(editor, "Piano roll and velocity lane");
    CHECK(roll);
    const auto x = [&](int tick) { return rollX(*roll, tick / 480.0); };
    const auto y = [&](float row) { return 28.0f + row * (roll->getHeight() - 67) / 12.0f; };
    dragGesture(*roll, {x(80), y(3.6f)}, {x(340), y(9.4f)});
    CHECK(commits == 0);
    dragGesture(*roll, {x(125), y(8.5f)}, {x(155), y(7.5f)});
    CHECK(commits == 1 && edit->size() == 3);
    CHECK((*edit)[0].start == 130 && (*edit)[0].end == 190 && (*edit)[0].pitch == 61);
    CHECK((*edit)[1].start == 250 && (*edit)[1].end == 310 && (*edit)[1].pitch == 65);
    CHECK((*edit)[2].start == 360 && (*edit)[2].pitch == 60);

    setNoteField(editor, "Note velocity", 125);
    CHECK(commits == 2 && (*edit)[0].velocity == 117 && (*edit)[1].velocity == 127 && (*edit)[2].velocity == 70);
    setNoteField(editor, "Note length ticks", 76);
    CHECK(commits == 3 && (*edit)[0].end == 206 && (*edit)[1].end == 326);
    CHECK(roll->keyPressed(juce::KeyPress(juce::KeyPress::deleteKey)));
    CHECK(commits == 4 && edit->size() == 1 && edit->front().start == 360);
    dynamic_cast<juce::Button&>(*find(editor, "Undo MIDI edit")).onClick();
    CHECK(commits == 5 && edit->size() == 3 && (*edit)[1].end == 326);

    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const juce::Point<float> point {x(300), y(8.5f)};
    const juce::MouseEvent event(source, point, {}, 0, 0, 0, 0, 0, roll, roll, now, point, now, 0, false);
    auto& zoom = dynamic_cast<juce::ComboBox&>(*find(editor, "Piano roll time zoom"));
    auto& scroll = dynamic_cast<juce::Slider&>(*find(editor, "Piano roll timeline scroll"));
    roll->mouseWheelMove(event, {0, 1, false, false, false});
    CHECK(zoom.getSelectedId() == 2 && scroll.getValue() == 150);
    roll->mouseWheelMove(event, {0, -1, false, false, false});
    CHECK(zoom.getSelectedId() == 1 && scroll.getValue() == 0);
}

static void testChordPlan()
{
    namespace orch = khord::orchestration;
    const auto processor = std::make_unique<PerformanceProcessor>(juce::File{});
    auto settings = processor->readSettings();
    settings.harmony.scale = khord::Scale::octatonicHalfWhole;
    CHECK(processor->updateSettings(settings));

    juce::MemoryBlock state;
    processor->getStateInformation(state);
    const auto restored = std::make_unique<PerformanceProcessor>(juce::File{});
    restored->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(restored->readSettings().harmony.scale == khord::Scale::octatonicHalfWhole);

    const juce::String text = "1 1.5\n8 .5\nrest 1\nEbmaj7 2\nrest";
    orch::ChordPlan plan;
    CHECK(orch::prepareChordPlan(text, settings.harmony, 96, 36, plan).wasOk());
    CHECK(plan.sketch.endTick == 4320 && plan.sketch.notes.size() == 10);
    CHECK(plan.sketch.notes[0].pitch == 60 && plan.sketch.notes[1].pitch == 63
          && plan.sketch.notes[2].pitch == 66 && plan.sketch.notes[2].end == 720);
    CHECK(plan.sketch.notes[3].pitch % 12 == 10 && plan.sketch.notes[3].start == 720
          && plan.sketch.notes[3].end == 960);
    CHECK(plan.sketch.notes[6].pitch % 12 == 3 && plan.sketch.notes[6].start == 1440);
    CHECK(plan.pedal && plan.pedal->start == 0 && plan.pedal->end == 4320 && plan.pedal->pitch == 36);
    CHECK(orch::prepareChordPlan("1 1\nCm 2.5.3", settings.harmony, 96, 36, plan)
          .getErrorMessage().startsWith("Line 2."));
    CHECK(orch::prepareChordPlan("8", {}, 96, -1, plan).failed());
    CHECK(orch::prepareChordPlan("rest 2", settings.harmony, 96, 36, plan).failed());

    juce::MemoryOutputStream exported;
    CHECK(orch::writeChordPlan(exported, plan));
    juce::MemoryInputStream input(exported.getMemoryBlock());
    juce::MidiFile file;
    int type = 0;
    CHECK(file.readFrom(input, true, &type) && type == 1 && file.getNumTracks() == 3);
    CHECK(hasNote(*file.getTrack(1), {0, 720, 60, 92}, 1));
    CHECK(hasNote(*file.getTrack(2), {0, 4320, 36, 82}, 2));
    CHECK(file.getTrack(0)->getEndTime() == 4320 && file.getTrack(2)->getNumEvents() == 4);

    {
        OrchestrationPanel panel(*processor);
        panel.setSize(820, 600);
        button(panel, "Plan chords").onClick();
        auto* editor = find(panel, "Chord plan editor");
        CHECK(editor && editor->isVisible());
        auto& rows = dynamic_cast<juce::TextEditor&>(*find(panel, "Chord plan rows"));
        rows.setText(text, false);
        choose(panel, "Chord plan pedal", 14); // C2 / MIDI 36.
        button(panel, "Use as source").onClick();
        auto& session = processor->orchestrationSession();
        CHECK(!editor->isVisible() && session.sketch.notes.size() == 11 && !session.parts.empty());
        CHECK(session.sketch.notes.front().pitch == 36 && session.sketch.notes.front().end == 4320);
        button(panel, "Plan chords").onClick();
        rows.setText("Hminor", false);
        button(panel, "Use as source").onClick();
        CHECK(editor->isVisible() && session.sketch.notes.size() == 11);
        rows.setText(text, false);
        button(panel, "Use as source").onClick();
    }
    OrchestrationPanel reopened(*processor);
    button(reopened, "Plan chords").onClick();
    CHECK(dynamic_cast<juce::TextEditor&>(*find(reopened, "Chord plan rows")).getText() == text);
}

static void testRunsBuilder()
{
    namespace orch = khord::orchestration;
    const auto processor = std::make_unique<PerformanceProcessor>(juce::File{});
    OrchestrationPanel panel(*processor);
    panel.setSize(820, 600);
    button(panel, "Runs builder").onClick();
    auto* editor = find(panel, "Runs builder editor");
    CHECK(editor && editor->isVisible() && !find(panel, "Run mid note")->isEnabled());
    choose(panel, "Run direction", 3);
    CHECK(find(panel, "Run mid note")->isEnabled());
    choose(panel, "Run key", 3); // D
    choose(panel, "Run mode", static_cast<int>(khord::Scale::dorian) + 1);
    choose(panel, "Run starting note", 63); // D4
    choose(panel, "Run end note", 65); // E4
    choose(panel, "Run mid note", 70); // A4
    choose(panel, "Run note value", 6);
    dynamic_cast<juce::TextEditor&>(*find(panel, "Run note count")).setText("6", true);
    button(panel, "Use run as source").onClick();

    const auto& session = processor->orchestrationSession();
    const auto& sketch = session.sketch;
    CHECK(!editor->isVisible() && session.sourceName == "Run" && !session.parts.empty());
    CHECK(sketch.notes.size() == 6 && sketch.endTick == 480);
    CHECK(sketch.notes.front().pitch == 62 && sketch.notes.front().start == 0 && sketch.notes.back().pitch == 64);
    CHECK(std::count_if(sketch.notes.begin(), sketch.notes.end(),
                        [](const auto& note) { return note.pitch == 69; }) == 1);
    juce::MemoryOutputStream bytes;
    CHECK(orch::writeRun(bytes, sketch));
    juce::MemoryInputStream reader(bytes.getMemoryBlock());
    juce::MidiFile file;
    CHECK(file.readFrom(reader) && file.getNumTracks() == 2);
    CHECK(hasNote(*file.getTrack(1), {0, 80, 62, 92}, 1) && hasNote(*file.getTrack(1), {400, 480, 64, 92}, 1));
    button(panel, "Runs builder").onClick();
    CHECK(dynamic_cast<juce::ComboBox&>(*find(panel, "Run mid note")).getSelectedId() == 70);
    choose(panel, "Run mid note", 65); // Mid note at the end pitch is invalid.
    CHECK(!button(panel, "Use run as source").isEnabled() && sketch.notes.size() == 6);
}

static void testPaletteEditor(const juce::File& temporary, const juce::File& screenshotDirectory)
{
    namespace palette = khord::palette;
    const auto input = temporary.getChildFile("Palette Melody.mid");
    juce::MidiFile file;
    file.setTicksPerQuarterNote(480);
    juce::MidiMessageSequence track;
    track.addEvent(juce::MidiMessage::keySignatureMetaEvent(0, false));
    track.addEvent(juce::MidiMessage::timeSignatureMetaEvent(3, 4));
    track.addEvent(juce::MidiMessage::tempoMetaEvent(600000));
    track.addEvent(juce::MidiMessage::tempoMetaEvent(500000), 480);
    // Force project state to exceed the original preset-sized state limit.
    track.addEvent(juce::MidiMessage::textMetaEvent(1, juce::String::repeatedString("a", 70000)));
    constexpr std::array pitches {60, 64, 67, 69, 67, 62, 59, 60};
    for (std::size_t i = 0; i < pitches.size(); ++i)
    {
        const auto time = 31 + static_cast<int>(i) * 240;
        track.addEvent(juce::MidiMessage::noteOn(1, pitches[i], static_cast<juce::uint8>(100)), time);
        track.addEvent(juce::MidiMessage::noteOff(1, pitches[i]), time + 201);
    }
    track.addEvent(juce::MidiMessage::noteOn(10, 38, static_cast<juce::uint8>(100)), 0);
    track.addEvent(juce::MidiMessage::noteOff(10, 38), 100);
    file.addTrack(track);
    juce::MemoryOutputStream bytes;
    CHECK(file.writeTo(bytes, 0));
    CHECK(input.replaceWithData(bytes.getData(), bytes.getDataSize()));

    const auto preferences = temporary.getChildFile("palette-prefs").getChildFile("Preferences.json");
    auto instance = std::make_unique<PerformanceProcessor>(preferences);
    std::unique_ptr<juce::AudioProcessorEditor> editor(instance->createEditor());
    editor->setSize(840, 680);
    auto* open = dynamic_cast<juce::TextButton*>(find(*editor, "Palette"));
    CHECK(open && open->isVisible());
    open->onClick();
    auto* panel = find(*editor, "Palette page");
    auto* drop = dynamic_cast<juce::FileDragAndDropTarget*>(panel);
    CHECK(panel && panel->isVisible() && drop);
    CHECK(!find(*panel, "Drag Retrograde MIDI")->isEnabled());

    const juce::StringArray files {input.getFullPathName()};
    CHECK(drop->isInterestedInFileDrag(files));
    drop->fileDragEnter(files, 4, 4);
    drop->filesDropped(files, 4, 4);
    auto state = instance->readPalette();
    CHECK(state.source && state.source->tonic == 0 && state.source->sketch.notes.size() == pitches.size());

    for (std::size_t i = 0; i < palette::variations.size(); ++i)
    {
        const auto variation = palette::variations[i];
        const juce::String name = palette::names[i];
        const auto* drag = find(*panel, "Drag " + name + " MIDI");
        const auto* save = find(*panel, "Save " + name);
        CHECK(drag && drag->isEnabled() && save && save->isEnabled());
        CHECK(drag->getParentComponent()->getLocalBounds().contains(drag->getBounds()));
        CHECK(drag->getRight() <= save->getX());
        const auto clip = palette::generate(state.source->sketch.notes, 480, variation, state.options);
        juce::MemoryOutputStream exported;
        CHECK(palette::writeClip(exported, *state.source, clip, variation, state.source->tonic));
        juce::MemoryInputStream exportedInput(exported.getData(), exported.getDataSize(), false);
        juce::MidiFile midi;
        int type = -1;
        CHECK(midi.readFrom(exportedInput, true, &type));
        const bool harmonized = i >= 4;
        CHECK(type == (harmonized ? 1 : 0));
        CHECK(midi.getNumTracks() == (harmonized ? 3 : 1));
        CHECK(midi.getTimeFormat() == (variation == palette::Variation::diminished ? 960 : 480));
        CHECK(std::any_of(midi.getTrack(0)->begin(), midi.getTrack(0)->end(), [&](auto* event)
        {
            return event->message.isTempoMetaEvent() && event->message.getTimeStamp() == midi.getTimeFormat();
        }));
        int melodyNotes = 0;
        for (const auto* event : *midi.getTrack(harmonized ? 1 : 0))
            if (event->message.isNoteOn())
            {
                const auto& expected = clip.melody[static_cast<std::size_t>(melodyNotes++)];
                CHECK(event->message.getChannel() == 1 && event->message.getNoteNumber() == expected.pitch);
                CHECK(event->message.getTimeStamp() == expected.start);
                CHECK(event->noteOffObject && event->noteOffObject->message.getTimeStamp() == expected.end);
            }
        CHECK(melodyNotes == static_cast<int>(pitches.size()));
        if (harmonized)
        {
            CHECK(std::any_of(midi.getTrack(2)->begin(), midi.getTrack(2)->end(), [](auto* event)
            {
                return event->message.isNoteOn() && event->message.getChannel() == 2 && event->noteOffObject != nullptr;
            }));
        }
        if (variation == palette::Variation::major || variation == palette::Variation::minor)
            CHECK(std::any_of(midi.getTrack(0)->begin(), midi.getTrack(0)->end(), [&](auto* event)
            {
                return event->message.isKeySignatureMetaEvent()
                    && event->message.isKeySignatureMajorKey() == (variation == palette::Variation::major);
            }));
    }

    // Use the real Palette controls, including roll selection and edit history.
    auto& play = dynamic_cast<PalettePanel&>(*panel);
    button(*panel, "Edit Heroic notes").onClick();
    auto* noteEditor = find(*panel, "MIDI note editor");
    CHECK(noteEditor && noteEditor->isVisible());
    auto* roll = find(*noteEditor, "Piano roll and velocity lane");
    CHECK(roll && !roll->getBounds().isEmpty());
    const auto initialClip = palette::generate(state.source->sketch.notes, 480, palette::Variation::heroic, state.options);
    const auto clipEnd = std::max(initialClip.melody.back().end, initialClip.harmony.back().end);
    selectRollNote(*roll, initialClip.melody, clipEnd);
    CHECK(dynamic_cast<juce::TextEditor&>(*find(*noteEditor, "Note pitch")).getText() == "60");
    button(*noteEditor, "Add MIDI note").onClick();
    setNoteField(*noteEditor, "Note pitch", 112);
    setNoteField(*noteEditor, "Note start tick", 720);
    setNoteField(*noteEditor, "Note length ticks", 120);
    setNoteField(*noteEditor, "Note velocity", 50);
    const auto melodySlot = palette::layerSlot(4, 0);
    const auto harmonySlot = palette::layerSlot(4, 1);
    const auto editedMelody = instance->readPalette().edits[melodySlot];
    CHECK(editedMelody && editedMelody->size() == pitches.size() + 1);
    CHECK(editedMelody->back().pitch == 112);
    choose(*noteEditor, "Palette editing layer", 2);
    button(*noteEditor, "Add MIDI note").onClick();
    setNoteField(*noteEditor, "Note pitch", 38);
    setNoteField(*noteEditor, "Note start tick", 720);
    setNoteField(*noteEditor, "Note length ticks", 120);
    setNoteField(*noteEditor, "Note velocity", 86);
    const auto editedHarmony = instance->readPalette().edits[harmonySlot];
    CHECK(editedHarmony && editedHarmony->back().pitch == 38);
    button(*noteEditor, "Delete selected MIDI notes").onClick();
    CHECK(instance->readPalette().edits[harmonySlot]->size() + 1 == editedHarmony->size());
    button(*noteEditor, "Undo MIDI edit").onClick();
    CHECK(instance->readPalette().edits[harmonySlot] == editedHarmony);
    button(*noteEditor, "Reset to generated MIDI notes").onClick();
    CHECK(!instance->readPalette().edits[harmonySlot]);
    button(*noteEditor, "Undo MIDI edit").onClick();
    button(*noteEditor, "Redo MIDI edit").onClick();
    CHECK(!instance->readPalette().edits[harmonySlot]);
    button(*noteEditor, "Undo MIDI edit").onClick();

    // Set distinct preview channels and compare the emitted events with the actual drag file.
    choose(*panel, "Heroic melody MIDI channel", 5);
    choose(*panel, "Heroic harmony MIDI channel", 12);
    choose(*panel, "Retrograde MIDI channel", 16);
    CHECK(instance->readPalette().channel(5, 0) == 1);
    instance->prepareToPlay(48000, 50000);
    juce::AudioBuffer<float> audio(2, 50000);
    juce::MidiBuffer out;
    out.ensureSize(2048);
    instance->processBlock(audio, out);
    button(*panel, "Play Heroic").onClick();
    instance->processBlock(audio, out);
    std::array<int, 4> matched {};
    for (const auto e : out)
    {
        if (e.data[0] == 0x94 && e.data[1] == 112 && e.data[2] == 50) matched[0] = e.samplePosition;
        if (e.data[0] == 0x84 && e.data[1] == 112) matched[1] = e.samplePosition;
        if (e.data[0] == 0x9b && e.data[1] == 38 && e.data[2] == 86) matched[2] = e.samplePosition;
        if (e.data[0] == 0x8b && e.data[1] == 38) matched[3] = e.samplePosition;
    }
    CHECK((matched == std::array<int, 4>{40800, 46800, 40800, 46800}));
    play.updatePlayback(instance->midiPreview().read());
    CHECK(dynamic_cast<juce::Label&>(*find(*panel, "Preview bar and beat")).getText().contains("Beat 2"));
    auto& heroicTransport = button(*panel, "Play Heroic");
    CHECK(heroicTransport.getButtonText() == "Pause");
    heroicTransport.onClick();
    out.clear();
    instance->processBlock(audio, out);
    CHECK(heroicTransport.getButtonText() == "Resume");
    CHECK(instance->midiPreview().read().mode == khord::preview::Mode::paused);
    dragGesture(*roll, {rollX(*roll, 0.4), 9}, {rollX(*roll, (755.0 / clipEnd)), 9});
    out.clear();
    instance->processBlock(audio, out);
    CHECK(out.isEmpty() && std::abs(instance->midiPreview().read().tick - 755) <= 1);
    heroicTransport.onClick();
    audio.setSize(2, 64);
    instance->processBlock(audio, out);
    bool chasedMelody = false, chasedHarmony = false;
    for (const auto event : out)
    {
        chasedMelody |= event.data[0] == 0x94 && event.data[1] == 112 && event.samplePosition == 0;
        chasedHarmony |= event.data[0] == 0x9b && event.data[1] == 38 && event.samplePosition == 0;
    }
    CHECK(chasedMelody && chasedHarmony && heroicTransport.getButtonText() == "Pause");
    play.updatePlayback(instance->midiPreview().read());
    auto& dragHeroic = button(*panel, "Drag Heroic MIDI");
    dragGesture(dragHeroic, {4, 7}, {20, 7});
    const auto dragFiles = instance->paletteDragDirectory()->file.findChildFiles(juce::File::findFiles, false, "*.mid");
    CHECK(dragFiles.size() == 1);
    const auto dragInput = dragFiles[0].createInputStream();
    juce::MidiFile dragged;
    CHECK(dragInput && dragged.readFrom(*dragInput, true) && dragged.getNumTracks() == 3);
    CHECK(hasNote(*dragged.getTrack(1), {720, 840, 112, 50}, 1));
    CHECK(hasNote(*dragged.getTrack(2), {720, 840, 38, 86}, 2));
    auto editedClip = palette::generate(state.source->sketch.notes, 480, palette::Variation::heroic, state.options);
    editedClip.melody = *editedMelody;
    editedClip.harmony = *editedHarmony;
    juce::MemoryOutputStream saved;
    CHECK(palette::writeClip(saved, *state.source, editedClip, palette::Variation::heroic, state.source->tonic));
    juce::MemoryBlock dragBytes;
    CHECK(dragFiles[0].loadFileAsData(dragBytes) && dragBytes == saved.getMemoryBlock());
    if (screenshotDirectory != juce::File{})
    {
        editor->setSize(1100, 920);
        screenshot(*editor, screenshotDirectory.getChildFile("palette-note-editor.png"));
        editor->setSize(840, 680);
    }
    button(*noteEditor, "Close MIDI note editor").onClick();

    const auto rejected = temporary.getChildFile("Invalid Melody.mid");
    CHECK(rejected.replaceWithText("bad MIDI"));
    drop->filesDropped({rejected.getFullPathName()}, 4, 4);
    const auto* status = dynamic_cast<juce::Label*>(find(*panel, "Palette status"));
    CHECK(status && status->getText().contains("could not be read"));
    CHECK(instance->readPalette().source == state.source);

    const auto set = [&](const char* control, int id)
    {
        dynamic_cast<juce::ComboBox&>(*find(*panel, control)).setSelectedId(id, juce::sendNotificationSync);
    };
    set("Palette harmony tonic", 4); // D.
    set("Palette chord changes", 4);
    set("Palette inversion pivot", 2);
    CHECK(instance->readPalette().edits[melodySlot] == editedMelody);
    CHECK(instance->readPalette().edits[harmonySlot] == editedHarmony);
    if (screenshotDirectory != juce::File{})
        screenshot(*editor, screenshotDirectory.getChildFile("melody-palette.png"));

    juce::MemoryBlock project;
    instance->getStateInformation(project);
    CHECK(project.getSize() > 65536);
    CHECK(input.deleteFile());
    editor.reset();
    editor.reset(instance->createEditor());
    CHECK(find(*editor, "Palette page")->isVisible());
    CHECK(instance->readPalette().source->name == "Palette Melody.mid");
    editor.reset();
    instance.reset();

    auto checkRestored = [&](PerformanceProcessor& restored)
    {
        const auto recalled = restored.readPalette();
        CHECK(recalled.pageOpen && recalled.source && recalled.source->midi == state.source->midi);
        CHECK(recalled.options.tonic == 2 && recalled.options.chordBeats == 4 && recalled.options.centreInversion);
        CHECK(recalled.routing.perVoice && recalled.channel(4, 0) == 5 && recalled.channel(4, 1) == 12
              && recalled.channel(0, 0) == 16 && recalled.channel(5, 0) == 1);
        CHECK(recalled.edits[melodySlot] && recalled.edits[melodySlot]->back().pitch == 112);
        CHECK(recalled.edits[harmonySlot] && recalled.edits[harmonySlot]->back().velocity == 86);
        const std::unique_ptr<juce::AudioProcessorEditor> reopened(restored.createEditor());
        CHECK(find(*reopened, "Palette page")->isVisible());
        CHECK(find(*reopened, "Drag Minor MIDI")->isEnabled());
    };
    auto fresh = std::make_unique<PerformanceProcessor>(preferences);
    checkRestored(*fresh);
    const std::unique_ptr<juce::AudioProcessorEditor> freshEditor(fresh->createEditor());
    dynamic_cast<juce::TextButton&>(*find(*freshEditor, "Clear Palette MIDI")).onClick();
    CHECK(!find(*freshEditor, "Drag Retrograde MIDI")->isEnabled());
    CHECK(!std::make_unique<PerformanceProcessor>(preferences)->readPalette().source);

    const auto restored = std::make_unique<PerformanceProcessor>(juce::File{});
    restored->setStateInformation(project.getData(), static_cast<int>(project.getSize()));
    checkRestored(*restored);
    auto oldPalette = palette::encode(state);
    oldPalette.getDynamicObject()->setProperty("version", 1);
    const auto legacy = khord::presets::encodeState({}, oldPalette);
    restored->setStateInformation(legacy.toRawUTF8(), static_cast<int>(legacy.getNumBytesAsUTF8()));
    CHECK(restored->readPalette().source && !restored->readPalette().routing.perVoice
          && !restored->readPalette().edits[melodySlot]);
    auto emptyLayer = restored->readPalette();
    emptyLayer.edits[melodySlot] = std::make_shared<const std::vector<palette::Note>>();
    palette::State decoded;
    CHECK(palette::decode(palette::encode(emptyLayer), decoded).wasOk());
    CHECK(decoded.edits[melodySlot] && decoded.edits[melodySlot]->empty());
    const auto old = khord::presets::encodeState({});
    restored->setStateInformation(old.toRawUTF8(), static_cast<int>(old.getNumBytesAsUTF8()));
    CHECK(!restored->readPalette().source && !restored->readPalette().pageOpen);
}

static void testOrchestrationEditor(const juce::File& temporary, const juce::File& screenshotDirectory)
{
    namespace orch = khord::orchestration;
    const auto input = temporary.getChildFile("Orchestration Sketch.midi");
    const auto rejected = temporary.getChildFile("Invalid Sketch.mid");
    CHECK(rejected.replaceWithText("bad MIDI"));

    juce::MidiFile file;
    file.setTicksPerQuarterNote(480);
    juce::MidiMessageSequence conductor;
    conductor.addEvent(juce::MidiMessage::tempoMetaEvent(555556));
    conductor.addEvent(juce::MidiMessage::tempoMetaEvent(500000), 480);
    conductor.addEvent(juce::MidiMessage::timeSignatureMetaEvent(3, 4));
    file.addTrack(conductor);
    for (const int pitch : {48, 60, 64, 72, 38})
    {
        juce::MidiMessageSequence line;
        const int channel = pitch == 38 ? 10 : 1;
        line.addEvent(juce::MidiMessage::noteOn(channel, pitch, static_cast<juce::uint8>(100)), 60);
        line.addEvent(juce::MidiMessage::noteOn(channel, pitch, static_cast<juce::uint8>(0)), 510);
        file.addTrack(line);
    }

    juce::MemoryOutputStream source;
    CHECK(file.writeTo(source));
    CHECK(input.replaceWithData(source.getData(), source.getDataSize()));
    juce::MemoryInputStream sourceInput(source.getData(), source.getDataSize(), false);
    orch::Sketch sketch;
    CHECK(orch::readSketch(sourceInput, sketch).wasOk());
    CHECK(sketch.ticksPerQuarter == 480 && sketch.notes.size() == 4);
    CHECK(sketch.notes[0].start == 60 && sketch.notes[0].end == 510 && sketch.notes[0].pitch == 48);

    const auto parts = orch::arrange(sketch.notes, sketch.ticksPerQuarter, {});
    for (const int selected : {-1, 0})
    {
        juce::MemoryOutputStream output;
        CHECK(orch::writeScore(output, sketch, parts, selected));
        juce::MemoryInputStream data(output.getData(), output.getDataSize(), false);
        juce::MidiFile score;
        int type = 0;
        CHECK(score.readFrom(data, true, &type) && type == 1 && score.getTimeFormat() == 480);
        CHECK(score.getNumTracks() == (selected < 0 ? static_cast<int>(parts.size()) + 1 : 2));
        CHECK(score.getTrack(0)->getEventPointer(1)->message.isTimeSignatureMetaEvent());
        CHECK(score.getTrack(0)->getEventPointer(3)->message.getTimeStamp() == 480);
        for (int track = 1; track < score.getNumTracks(); ++track)
        {
            const auto& line = *score.getTrack(track);
            const auto& part = parts[static_cast<std::size_t>(track - 1)];
            CHECK(line.getEventPointer(0)->message.isTrackNameEvent());
            const auto& program = line.getEventPointer(1)->message;
            CHECK(program.isProgramChange() && program.getProgramChangeNumber() == orch::instruments[part.instrument].program);
            CHECK(program.getChannel() == track);
            auto* on = line.getEventPointer(2);
            CHECK(on->message.isNoteOn() && on->message.getTimeStamp() == part.notes[0].start);
            CHECK(on->message.getNoteNumber() == orch::voicedPitch(part, part.notes[0].pitch));
            CHECK(on->noteOffObject != nullptr && on->noteOffObject->message.getTimeStamp() == part.notes[0].end);
        }
    }

    // Each change of instrument needs its own edit and routing slot, including
    // the fourth upper wind and low string line. Export skips percussion.
    for (auto mood : {orch::Mood::processional, orch::Mood::pastoral, orch::Mood::symphonic, orch::Mood::lyric, orch::Mood::adaptive})
    {
        std::vector<orch::Note> reduction {{0,480,60,90}};
        for (int p : {43,55,58,62,67}) reduction.push_back({480,960,p,90});
        for (int p : {30,42,56,63,68}) reduction.push_back({960,1920,p,90});
        for (int p : {51,67,70,75,79}) reduction.push_back({1920,2400,p,90});
        const auto scoreParts = orch::arrange(reduction, 480, {mood,true,true});
        std::array<bool, 15> used {};
        for (std::size_t i = 0; i < scoreParts.size(); ++i)
        {
            const auto slot = orch::partSlot(scoreParts, i);
            CHECK(slot < used.size() && !used[slot]);
            used[slot] = true;
        }
        juce::MemoryOutputStream output;
        CHECK(orch::writeScore(output, sketch, scoreParts));
        juce::MemoryInputStream data(output.getData(), output.getDataSize(), false);
        juce::MidiFile exported;
        CHECK(exported.readFrom(data));
        CHECK(exported.getNumTracks() == static_cast<int>(scoreParts.size()) + 1);
        for (int i = 1; i < exported.getNumTracks(); ++i)
            CHECK(exported.getTrack(i)->getEventPointer(1)->message.getChannel() != 10);
    }

    for (const auto selectedMood : {orch::Mood::airy, orch::Mood::processional})
    {
        std::vector<orch::Note> chord;
        for (int i = 0; i < 14; ++i) chord.push_back({0, 480, 60 + i * 2, 90});
        const auto players = orch::planMood(chord, 480, {selectedMood, false, false, true}, false);
        juce::MemoryOutputStream output;
        CHECK(orch::writeScore(output, sketch, players));
        juce::MemoryInputStream data(output.getData(), output.getDataSize(), false);
        juce::MidiFile exported;
        CHECK(exported.readFrom(data) && exported.getNumTracks() == 15);
        juce::StringArray names;
        std::array<bool, 17> channels {};
        for (int i = 1; i < exported.getNumTracks(); ++i)
        {
            const auto& track = *exported.getTrack(i);
            const auto channel = track.getEventPointer(1)->message.getChannel();
            CHECK(channel > 0 && channel != 10 && !channels[channel]);
            channels[channel] = true;
            CHECK(track.getEventPointer(2)->message.getChannel() == channel);
            names.add(track.getEventPointer(0)->message.getTextFromTextMetaEvent());
        }
        if (selectedMood == orch::Mood::airy)
            CHECK(names.contains("Flute 1") && names.contains("Flute 2"));
        else
            CHECK(names.contains("Trumpet 1") && names.contains("Trumpet 2") && names.contains("Trumpet 3"));
    }

    const auto processor = std::make_unique<PerformanceProcessor>(juce::File{});
    processor->prepareToPlay(48000, 128);
    juce::MidiBuffer midi;
    midi.ensureSize(2048);
    juce::AudioBuffer<float> audio(2, 128);
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
    processor->processBlock(audio, midi);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
    processor->processBlock(audio, midi);
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());
    editor->setSize(840, 680);
    auto* open = dynamic_cast<juce::TextButton*>(find(*editor, "Orchestration"));
    CHECK(open && open->isVisible());
    open->onClick();
    auto* panel = find(*editor, "Orchestration page");
    auto* drop = dynamic_cast<juce::FileDragAndDropTarget*>(panel);
    auto* exportScore = find(*editor, "Export full score");
    auto* dragScore = find(*editor, "Drag full score MIDI");
    auto* history = dynamic_cast<juce::TextButton*>(find(*editor, "Use chord history"));
    auto* mood = dynamic_cast<juce::ComboBox*>(find(*editor, "Orchestral mood"));
    CHECK(panel && panel->isVisible() && drop && exportScore && !exportScore->isEnabled());
    CHECK(dragScore && dragScore->isVisible() && !dragScore->isEnabled());
    CHECK(history && history->isEnabled() && mood);
    juce::StringArray moodLabels;
    for (juce::PopupMenu::MenuItemIterator item(*mood->getRootMenu()); item.next();)
        moodLabels.add(item.getItem().text);
    for (const auto* label : {u8"Planner \u00B7 Piano MIDI", u8"Planner \u00B7 Block chords",
                              u8"Piano \u00B7 Full", u8"Chords \u00B7 Full"})
        CHECK(moodLabels.contains(juce::String::fromUTF8(label)));
    auto* players = dynamic_cast<juce::ToggleButton*>(find(*panel, "Individual players"));
    CHECK(players && !players->isVisible());
    const int moodCount = static_cast<int>(orch::moodNames.size());
    for (int planner : {1, 2})
    {
        mood->setSelectedId(1 + planner * moodCount, juce::sendNotificationSync);
        CHECK(players->isVisible() && panel->getLocalBounds().contains(players->getBounds()));
    }
    players->setToggleState(true, juce::sendNotificationSync);
    CHECK(processor->orchestrationSession().options.individualPlayers);
    mood->setSelectedId(1, juce::sendNotificationSync);
    CHECK(!players->isVisible());
    CHECK(panel->getLocalBounds().contains(exportScore->getBounds()));
    CHECK(exportScore->getRight() <= dragScore->getX() && panel->getLocalBounds().contains(dragScore->getBounds()));
    history->onClick();
    CHECK(exportScore->isEnabled() && dragScore->isEnabled());
    const juce::StringArray files {input.getFullPathName()};
    CHECK(drop->isInterestedInFileDrag(files));
    CHECK(!drop->isInterestedInFileDrag({input.getFullPathName(), input.getFullPathName()}));
    CHECK(!drop->isInterestedInFileDrag({temporary.getChildFile("notes.txt").getFullPathName()}));
    drop->fileDragEnter(files, 1, 1);
    drop->filesDropped(files, 1, 1);
    auto* violin = dynamic_cast<juce::ComboBox*>(find(*panel, "Violin I instrument"));
    CHECK(violin && find(*panel, "Export Double bass") && find(*panel, "Export Clarinet"));
    auto* exportClarinet = find(*panel, "Export Clarinet");
    auto* dragClarinet = find(*panel, "Drag MIDI for Clarinet");
    CHECK(dragClarinet && dragClarinet->isEnabled() && dragClarinet->getParentComponent() == exportClarinet->getParentComponent());
    CHECK(exportClarinet->getRight() <= dragClarinet->getX()
          && dragClarinet->getParentComponent()->getLocalBounds().contains(dragClarinet->getBounds()));
    violin->setSelectedId(9, juce::sendNotificationSync);
    CHECK(find(*panel, "Export Oboe"));
    drop->filesDropped({rejected.getFullPathName()}, 1, 1);
    auto* status = dynamic_cast<juce::Label*>(find(*panel, "Orchestration status"));
    CHECK(status && status->getText().contains("could not be read") && exportScore->isEnabled());
    drop->filesDropped(files, 1, 1);
    auto& orchestration = processor->orchestrationSession();
    const auto melodyIndex = orch::partSlot(orchestration.parts, 0);
    const auto upperIndex = orch::partSlot(orchestration.parts, 1);
    button(*panel, "Edit Violin I Melody").onClick();
    auto* noteEditor = find(*panel, "MIDI note editor");
    CHECK(noteEditor && noteEditor->isVisible());
    auto* roll = find(*noteEditor, "Piano roll and velocity lane");
    CHECK(roll != nullptr);
    const auto lead = orch::soundingNotes(orchestration.parts[0]);
    const auto inner = orch::soundingNotes(orchestration.parts[1]);
    selectRollNote(*roll, lead, 510);
    setNoteField(*noteEditor, "Note pitch", 111);
    setNoteField(*noteEditor, "Note velocity", 79);
    button(*panel, "Edit Violin II Upper harmony").onClick();
    selectRollNote(*roll, inner, 510);
    setNoteField(*noteEditor, "Note pitch", 106);
    CHECK(orchestration.edits[melodyIndex] && orchestration.edits[upperIndex]);
    const auto editedLead = orchestration.edits[melodyIndex]->front();
    const auto editedInner = orchestration.edits[upperIndex]->front();
    CHECK(editedLead.pitch == 111 && editedInner.pitch == 106);

    choose(*panel, "Melody preview MIDI channel", 5);
    CHECK(orchestration.routing.perVoice);
    choose(*panel, "Upper harmony preview MIDI channel", 12);
    button(*panel, "Play Score").onClick();
    midi.clear();
    audio.setSize(2, 3400);
    processor->processBlock(audio, midi);
    CHECK(processor->midiPreview().read().source == khord::preview::score);
    bool heardLead = false, heardInner = false;
    for (const auto event : midi)
    {
        heardLead |= event.data[0] == 0x94 && event.data[1] == 111 && event.data[2] == 79 && event.samplePosition == 3333;
        heardInner |= event.data[0] == 0x9b && event.data[1] == 106 && event.samplePosition == 3333;
    }
    CHECK(heardLead && heardInner);
    button(*panel, "Edit Violin I Melody").onClick();
    midi.clear();
    processor->processBlock(audio, midi);
    CHECK(midi.isEmpty() && processor->midiPreview().read().source == khord::preview::score);
    button(*panel, "Solo Melody, 1 notes").onClick();
    midi.clear();
    processor->processBlock(audio, midi);
    const auto soloPosition = processor->midiPreview().read();
    CHECK(soloPosition.source == khord::preview::firstSolo && soloPosition.tick > 180);
    int soloOns = 0;
    for (const auto event : midi)
        if ((event.data[0] & 0xf0) == 0x90)
        {
            ++soloOns;
            CHECK(event.data[0] == 0x94 && event.data[1] == 111 && event.samplePosition == 0);
        }
    CHECK(soloOns == 1);
    dynamic_cast<OrchestrationPanel&>(*panel).updatePlayback(processor->midiPreview().read());
    if (screenshotDirectory != juce::File{})
    {
        editor->setSize(1100, 920);
        screenshot(*editor, screenshotDirectory.getChildFile("orchestration-note-editor.png"));
        editor->setSize(840, 680);
    }
    auto& scoreTransport = button(*panel, "Play Score");
    CHECK(scoreTransport.getButtonText() == "Pause Score");
    dragGesture(*roll, {rollX(*roll, soloPosition.tick / 510), 11}, {rollX(*roll, 0.6), 11});
    midi.clear();
    audio.setSize(2, 64);
    processor->processBlock(audio, midi);
    const auto seeked = processor->midiPreview().read();
    CHECK(seeked.source == khord::preview::firstSolo && seeked.mode == khord::preview::Mode::playing
          && seeked.tick > 306 && seeked.tick < 309);
    CHECK(midi.getNumEvents() == 2);
    scoreTransport.onClick();
    midi.clear();
    processor->processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 1 && scoreTransport.getButtonText() == "Resume Score");
    scoreTransport.onClick();
    midi.clear();
    processor->processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 1 && scoreTransport.getButtonText() == "Pause Score");
    button(*panel, "Stop MIDI preview").onClick();
    midi.clear();
    processor->processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 1);

    juce::MemoryOutputStream fullEdit;
    CHECK(orch::writeScore(fullEdit, orchestration.sketch, orchestration.parts, -1, orchestration.edits));
    juce::MemoryInputStream fullEditInput(fullEdit.getData(), fullEdit.getDataSize(), false);
    juce::MidiFile editedScore;
    CHECK(editedScore.readFrom(fullEditInput, true));
    CHECK(hasNote(*editedScore.getTrack(1), editedLead, 1));
    CHECK(hasNote(*editedScore.getTrack(2), editedInner, 2));
    mood->setSelectedId(1 + static_cast<int>(orch::Mood::symphonic), juce::sendNotificationSync);
    CHECK(!orchestration.edits[melodyIndex] && !orchestration.edits[upperIndex]);
    CHECK(find(*panel, "Export Trumpet") && find(*panel, "Export Tuba"));
    mood->setSelectedId(1 + static_cast<int>(orch::Mood::lyric), juce::sendNotificationSync);
    CHECK(find(*panel, "Export Oboe") && find(*panel, "Export Bassoon"));
    mood->setSelectedId(1 + static_cast<int>(orch::Mood::adaptive), juce::sendNotificationSync);
    CHECK(!orchestration.edits[melodyIndex] && find(*panel, "Export Cello"));
    mood->setSelectedId(1, juce::sendNotificationSync);
    CHECK(orchestration.edits[melodyIndex] && orchestration.edits[upperIndex]);
    button(*panel, "Edit Violin II Upper harmony").onClick();
    if (screenshotDirectory != juce::File{})
        screenshot(*editor, screenshotDirectory.getChildFile("orchestration.png"));
    mood->setSelectedId(2, juce::sendNotificationSync);
    CHECK(find(*panel, "Export Viola") && !find(*panel, "Export Double bass"));
    CHECK(orchestration.edits[melodyIndex]->front().pitch == 111 && orchestration.edits[upperIndex]->front().pitch == 106);
    auto* back = dynamic_cast<juce::TextButton*>(find(*editor, "Performance"));
    CHECK(back && back->isVisible());
    back->onClick();
    CHECK(!panel->isVisible());
    open->onClick();
    CHECK(panel->isVisible() && mood->getSelectedId() == 2 && exportScore->isEnabled());

    auto* viola = dynamic_cast<juce::ComboBox*>(find(*panel, "Viola instrument"));
    auto* counter = dynamic_cast<juce::ToggleButton*>(find(*panel, "Countermelody"));
    CHECK(viola && counter);
    counter->setToggleState(false, juce::sendNotificationSync);
    viola = dynamic_cast<juce::ComboBox*>(find(*panel, "Viola instrument"));
    CHECK(viola);
    viola->setSelectedId(9, juce::sendNotificationSync);
    CHECK(input.deleteFile()); // The in-memory score must survive without the original MIDI file.
    editor.reset();
    editor.reset(processor->createEditor());
    panel = find(*editor, "Orchestration page");
    CHECK(panel && panel->isVisible());
    auto* sourceLabel = dynamic_cast<juce::Label*>(find(*panel, "MIDI source name"));
    CHECK(sourceLabel && sourceLabel->getText() == "Orchestration Sketch.midi");
    CHECK(find(*panel, "MIDI note editor")->isVisible() && orchestration.edits[melodyIndex]->front().pitch == 111);
    juce::MemoryBlock orchestratedProject;
    processor->getStateInformation(orchestratedProject);
    CHECK(dynamic_cast<juce::ComboBox&>(*find(*panel, "Orchestral mood")).getSelectedId() == 2);
    CHECK(!dynamic_cast<juce::ToggleButton&>(*find(*panel, "Instrument doubling")).getToggleState());
    CHECK(!dynamic_cast<juce::ToggleButton&>(*find(*panel, "Countermelody")).getToggleState());
    CHECK(find(*panel, "Export Oboe") && find(*panel, "Drag MIDI for Oboe")->isEnabled());
    CHECK(find(*panel, "Export full score")->isEnabled() && find(*panel, "Drag full score MIDI")->isEnabled());

    const auto other = std::make_unique<PerformanceProcessor>(juce::File{});
    other->setStateInformation(orchestratedProject.getData(), static_cast<int>(orchestratedProject.getSize()));
    CHECK(other->orchestrationSession().parts.empty());
    const std::unique_ptr<juce::AudioProcessorEditor> otherEditor(other->createEditor());
    CHECK(!find(*otherEditor, "Orchestration page")->isVisible());
    dynamic_cast<juce::TextButton&>(*find(*otherEditor, "Orchestration")).onClick();
    CHECK(!find(*otherEditor, "Drag full score MIDI")->isEnabled());
    midi.clear();
    processor->processBlock(audio, midi);
    CHECK(midi.isEmpty());
}

static void testHistoryPlaybackEditor()
{
    const auto processor = std::make_unique<PerformanceProcessor>(juce::File{});
    processor->prepareToPlay(1000, 32);
    juce::AudioBuffer<float> audio(2, 32);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 16);
    processor->processBlock(audio, midi);

    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());
    auto& history = dynamic_cast<juce::TextButton&>(*find(*editor, "History"));
    if (!history.getToggleState()) history.onClick();
    auto& replay = dynamic_cast<juce::TextButton&>(*find(*editor, "Replay all"));
    auto& keyboard = dynamic_cast<juce::ComboBox&>(*find(*editor, "Keyboard"));
    CHECK(replay.isVisible() && replay.isEnabled());
    const auto click = [&]
    {
        replay.onClick();
        midi.clear();
        processor->processBlock(audio, midi);
        keyboard.onChange(); // Refresh from the latest processing snapshot.
    };
    click();
    CHECK(replay.getButtonText() == "Pause" && midi.getNumEvents() == 3 && (*midi.begin()).getMessage().isNoteOn());
    click();
    CHECK(replay.getButtonText() == "Resume" && midi.getNumEvents() == 3 && (*midi.begin()).getMessage().isNoteOff());
    click();
    CHECK(replay.getButtonText() == "Pause" && midi.getNumEvents() == 3 && (*midi.begin()).getMessage().isNoteOn());
    processor->panic();
    midi.clear();
    processor->processBlock(audio, midi);
    keyboard.onChange();
    CHECK(replay.getButtonText() == "Replay all" && midi.getNumEvents() == 3 && (*midi.begin()).getMessage().isNoteOff());
}

static void testProgressionEditor(const juce::File& screenshotDirectory)
{
    auto processor = std::make_unique<PerformanceProcessor>(juce::File{});
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());
    editor->setSize(840, 680);
    auto* progression = dynamic_cast<juce::ToggleButton*>(find(*editor, "Progression"));
    auto* ending = dynamic_cast<juce::ComboBox*>(find(*editor, "Ending"));
    auto* length = dynamic_cast<juce::ComboBox*>(find(*editor, "Chords"));
    auto* reset = dynamic_cast<juce::TextButton*>(find(*editor, "Reset count"));
    auto* first = dynamic_cast<juce::TextButton*>(find(*editor, "Chord suggestion 1"));
    auto* refresh = dynamic_cast<juce::ComboBox*>(find(*editor, "Keyboard"));
    CHECK(progression && ending && length && reset && first && refresh);
    CHECK(progression->isVisible() && !ending->isVisible() && !length->isVisible() && !reset->isVisible());
    progression->setToggleState(true, juce::dontSendNotification);
    progression->onClick();
    CHECK(ending->isVisible() && length->isVisible() && reset->isVisible());
    CHECK(progression->getBottom() <= first->getY() && length->getNumItems() == 10);
    CHECK(progression->getParentComponent()->getLocalBounds().contains(reset->getBounds()));
    ending->setSelectedId(static_cast<int>(khord::Cadence::plagal) + 1, juce::sendNotificationSync);
    length->setSelectedId(2, juce::sendNotificationSync);
    CHECK(first->getButtonText().startsWith("F4"));
    juce::AudioBuffer<float> audio(2, 128);
    juce::MidiBuffer midi;
    midi.ensureSize(2048);
    processor->prepareToPlay(48000, 128);
    processor->processBlock(audio, midi);
    const auto play = [&](int note)
    {
        midi.clear();
        midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 2);
        midi.addEvent(juce::MidiMessage::noteOff(1, note), 24);
        processor->processBlock(audio, midi);
        refresh->onChange();
    };
    play(65);
    CHECK(first->getButtonText().startsWith("C4"));
    if (screenshotDirectory != juce::File{})
        screenshot(*editor, screenshotDirectory.getChildFile("progression.png"));
    first->setState(juce::Button::buttonDown);
    midi.clear();
    processor->processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 3 && (*midi.begin()).data[1] == 60);
    refresh->onChange();
    CHECK(first->getButtonText().startsWith("F4"));
    first->setState(juce::Button::buttonNormal);
    midi.clear();
    processor->processBlock(audio, midi);
    CHECK(midi.getNumEvents() == 3 && (*midi.begin()).data[1] == 60 && (*midi.begin()).data[0] == 0x80);
    play(65);
    CHECK(first->getButtonText().startsWith("C4"));
    reset->onClick();
    midi.clear();
    processor->processBlock(audio, midi);
    CHECK(midi.isEmpty());
    refresh->onChange();
    CHECK(first->getButtonText().startsWith("F4"));
}

static void testMidiLearn()
{
    using khord::MidiSource;
    using khord::MidiSourceType;
    using khord::MidiTarget;
    const auto owner = std::make_unique<PerformanceProcessor>(juce::File{});
    auto& processor = *owner;
    juce::MidiBuffer midi;
    midi.ensureSize(2048);
    juce::AudioBuffer<float> audio(2, 128);
    processor.prepareToPlay(48000, 128);
    const auto run = [&](std::initializer_list<juce::MidiMessage> messages)
    {
        midi.clear();
        int position = 2;
        for (const auto& message : messages) midi.addEvent(message, position++);
        processor.processBlock(audio, midi);
    };
    const auto noteOn = [](int channel, int note)
    { return juce::MidiMessage::noteOn(channel, note, static_cast<juce::uint8>(100)); };
    const auto cc = juce::MidiMessage::controllerEvent;
    const auto binding = [&](MidiTarget target) { return processor.readSettings().midiBindings[static_cast<std::size_t>(target)]; };

    processor.setKeyboardMode(khord::KeyboardMode::singleOctave);
    processor.armSettingLearn(true);
    run({noteOn(1, 36), juce::MidiMessage::noteOff(1, 36)});
    const MidiSource switchNote {MidiSourceType::note, 1, 36};
    CHECK(midi.isEmpty() && processor.learnedSettingSource() == switchNote);
    auto conflict = processor.assignMidiBinding(MidiTarget::progression, switchNote);
    CHECK(!conflict.assigned && conflict.keyswitch && binding(MidiTarget::progression) == MidiSource{});
    processor.armSettingLearn(false); // Cancel keeps the original keyswitch available.
    run({noteOn(1, 36), juce::MidiMessage::noteOff(1, 36)});
    khord::ChordSnapshot snapshot;
    processor.takeSnapshot(snapshot);
    CHECK(snapshot.switches[36] == 2 && !processor.readSettings().progression.enabled && midi.isEmpty());
    CHECK(processor.assignMidiBinding(MidiTarget::progression, switchNote, true).assigned);
    run({noteOn(1, 36), noteOn(1, 36), noteOn(1, 72), juce::MidiMessage::noteOff(1, 72)});
    CHECK(midi.getNumEvents() == 6 && processor.readSettings().progression.enabled);
    processor.takeSnapshot(snapshot);
    CHECK(snapshot.progressionPlayed == 1);
    processor.unsetMidiBinding(MidiTarget::progression);
    run({juce::MidiMessage::noteOff(1, 36)});
    CHECK(midi.isEmpty());
    run({noteOn(1, 36), juce::MidiMessage::noteOff(1, 36)});
    CHECK(processor.readSettings().progression.enabled && midi.isEmpty());

    const MidiSource knob {MidiSourceType::controller, 2, 21};
    processor.armSettingLearn(true);
    run({cc(2, 123, 0), cc(2, 21, 30), cc(2, 21, 90)});
    CHECK(midi.getNumEvents() == 1 && processor.learnedSettingSource() == knob);
    conflict = processor.assignMidiBinding(MidiTarget::length, knob);
    CHECK(!conflict.assigned && conflict.controller && processor.readSettings().progression.length == 4);
    CHECK(processor.assignMidiBinding(MidiTarget::length, knob, true).assigned);
    processor.armSettingLearn(false);
    run({cc(2, 21, 127), cc(1, 21, 43)});
    CHECK(processor.readSettings().progression.length == 10 && midi.getNumEvents() == 1);
    CHECK((*midi.begin()).samplePosition == 3);
    conflict = processor.assignMidiBinding(MidiTarget::mood, knob);
    CHECK(!conflict.assigned && conflict.other == MidiTarget::length && binding(MidiTarget::length) == knob);
    CHECK(processor.assignMidiBinding(MidiTarget::mood, knob, true).assigned);
    run({cc(2, 21, 127)});
    CHECK(midi.isEmpty() && binding(MidiTarget::length) == MidiSource{}
        && processor.readSettings().harmony.mood == khord::Mood::uncanny);

    const MidiSource playable {MidiSourceType::note, 1, 72};
    conflict = processor.assignMidiBinding(MidiTarget::resetProgression, playable);
    CHECK(!conflict.assigned && conflict.playable);
    // An ordinary note already held when its binding is assigned still gets a note-off.
    run({noteOn(1, 72)});
    CHECK(midi.getNumEvents() == 3);
    CHECK(processor.assignMidiBinding(MidiTarget::resetProgression, playable, true).assigned);
    run({juce::MidiMessage::noteOff(1, 72)});
    CHECK(midi.getNumEvents() == 3);
    run({noteOn(1, 72), juce::MidiMessage::noteOff(1, 72)});
    processor.takeSnapshot(snapshot);
    CHECK(midi.isEmpty() && snapshot.progressionPlayed == 0);

    const MidiSource resetPedal {MidiSourceType::controller, 1, 25};
    CHECK(processor.assignMidiBinding(MidiTarget::resetProgression, resetPedal, true).assigned);
    run({cc(1, 25, 127), noteOn(1, 72), cc(1, 25, 125)});
    processor.takeSnapshot(snapshot);
    CHECK(midi.getNumEvents() == 3 && snapshot.progressionPlayed == 1);
    run({cc(1, 25, 0), cc(1, 25, 64), juce::MidiMessage::noteOff(1, 72)});
    processor.takeSnapshot(snapshot);
    CHECK(midi.getNumEvents() == 3 && snapshot.progressionPlayed == 0);

    CHECK(processor.assignMidiBinding(MidiTarget::velocity, {MidiSourceType::controller, 1, 24}, true).assigned);
    run({cc(1, 24, 0), noteOn(1, 72)});
    CHECK(midi.getNumEvents() == 3 && (*midi.begin()).getMessage().getVelocity() == 1);
    CHECK(processor.readSettings().performance.velocityPercent == 1);
    CHECK(processor.modifySettings([](auto& s) { s.voicing.autoBass = true; }));
    CHECK(processor.readSettings().performance.velocityPercent == 1);
    run({juce::MidiMessage::noteOff(1, 72)});
    CHECK(processor.readSettings().performance.velocityPercent == 1);

    CHECK(processor.assignMidiBinding(MidiTarget::divisi, {MidiSourceType::controller, 1, 23}, true).assigned);
    run({noteOn(1, 72), cc(1, 23, 127), cc(1, 1, 5)});
    CHECK(midi.getNumEvents() == 5 && processor.readSettings().divisi);
    run({cc(1, 1, 6)});
    CHECK(midi.getNumEvents() == 20); // Four note-offs, then 16 controller copies.

    juce::MemoryBlock state;
    processor.getStateInformation(state);
    const auto restored = std::make_unique<PerformanceProcessor>(juce::File{});
    restored->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(khord::presets::sameSettings(processor.readSettings(), restored->readSettings()));
    midi.clear();
    restored->processBlock(audio, midi);
    restored->takeSnapshot(snapshot);
    CHECK(snapshot.progressionPlayed == 0);
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    testSuggestionHighlights(argc > 1 ? juce::File(juce::String(argv[1])) : juce::File{});
    testProgressionEditor(argc > 1 ? juce::File(juce::String(argv[1])) : juce::File{});
    testMidiLearn();
    testControllerRouting();
    testMidiPreview();
    testNoteEditorRoll();
    testNoteEditorGroup();
    testChordPlan();
    testRunsBuilder();
    // Several fixtures coexist. Keep their fixed-capacity MIDI buffers off the test thread stack.
    const auto instance = std::make_unique<PerformanceProcessor>(juce::File{});
    auto& processor = *instance;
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
    record.preset.settings.divisi = true;
    record.preset.settings.harmony.mood = khord::Mood::melancholy;
    record.preset.settings.progression = {true, khord::Cadence::plagal, 10};
    record.preset.settings.midiBindings[static_cast<std::size_t>(khord::MidiTarget::ending)] =
        {khord::MidiSourceType::controller, 12, 18};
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
    const auto encoded = encode(record.preset);
    const auto legacyPreset = juce::JSON::parse(encoded);
    const auto legacySettings = legacyPreset["settings"];
    const auto legacyHarmony = legacySettings["harmony"];
    CHECK(legacySettings.getDynamicObject() && legacyHarmony.getDynamicObject());
    legacySettings.getDynamicObject()->removeProperty("midiLearn");
    const auto v6 = juce::JSON::toString(legacyPreset).replace("\"version\": 7", "\"version\": 6");
    CHECK(decode(v6, parsed).wasOk() && parsed.settings.midiBindings == khord::MidiBindings{}
        && parsed.settings.progression == record.preset.settings.progression);
    legacySettings.getDynamicObject()->removeProperty("progression");
    const auto v5 = juce::JSON::toString(legacyPreset).replace("\"version\": 7", "\"version\": 5");
    CHECK(decode(v5, parsed).wasOk() && parsed.settings.progression == khord::Progression{});
    legacySettings.getDynamicObject()->removeProperty("divisi");
    const auto v4 = juce::JSON::toString(legacyPreset).replace("\"version\": 7", "\"version\": 4");
    CHECK(decode(v4, parsed).wasOk() && !parsed.settings.divisi && parsed.settings.harmony.mood == khord::Mood::melancholy);
    legacyHarmony.getDynamicObject()->removeProperty("mood");
    const auto legacy = juce::JSON::toString(legacyPreset);
    CHECK(decode(legacy.replace("\"version\": 7", "\"version\": 1"), parsed).wasOk());
    CHECK(parsed.settings.performance.humanVelocity == 0);
    CHECK(decode(legacy.replace("\"version\": 7", "\"version\": 2"), parsed).wasOk());
    CHECK(parsed.settings.performance.humanVelocity == 7 && !parsed.settings.singleOctave()
        && parsed.settings.transposeOctaves == 0 && parsed.settings.octaveMappings == khord::defaultOctaveMappings());
    CHECK(decode(legacy.replace("\"version\": 7", "\"version\": 3"), parsed).wasOk());
    CHECK(parsed.settings.harmony.mood == khord::Mood::off);
    CHECK(decode(legacy, parsed).failed());
    CHECK(decode(encoded.replace("\"version\": 7", "\"version\": 99"), parsed).failed());
    CHECK(decode("{\"format\":\"KhordPreset\"}", parsed).failed());
    auto invalid = record.preset;
    invalid.settings.outputChannel = 17;
    CHECK(decode(encode(invalid), parsed).failed());
    invalid = record.preset;
    invalid.settings.harmony.mood = khord::Mood::count;
    CHECK(decode(encode(invalid), parsed).failed());
    for (int i = static_cast<int>(khord::Mood::wonder); i < static_cast<int>(khord::Mood::count); ++i)
    {
        auto cinematic = record.preset;
        cinematic.settings.harmony.mood = static_cast<khord::Mood>(i);
        CHECK(decode(encode(cinematic), parsed).wasOk() && sameSettings(cinematic.settings, parsed.settings));
    }

    processor.recallPreset(record);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
    run();
    CHECK(midi.getNumEvents() == 8);
    const auto savedChord = midi;
    auto changed = processor.readSettings();
    changed.voicing.inversion = 1;
    changed.harmony.mood = khord::Mood::uncanny;
    CHECK(processor.updateSettings(changed) && processor.presetState().dirty);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    midi.clear();
    run();
    CHECK(midi.getNumEvents() == 8);
    auto on = savedChord.begin();
    for (const auto event : midi)
    {
        const auto original = *on++;
        CHECK(event.data[0] == (original.data[0] & 0x8f) && event.data[1] == original.data[1]);
    }
    CHECK(sameSettings(processor.readSettings(), changed) && processor.presetState().dirty);
    midi.clear();
    run();
    CHECK(midi.isEmpty());
    CHECK(library.remove(record.id).wasOk() && library.list().empty());
    testEditorPreferences(temporary.getChildFile("Preferences.json"));
    testMoodEditor(argc > 1 ? juce::File(juce::String(argv[1])) : juce::File{});
    testOrchestrationEditor(temporary, argc > 1 ? juce::File(juce::String(argv[1])) : juce::File{});
    testPaletteEditor(temporary, argc > 1 ? juce::File(juce::String(argv[1])) : juce::File{});
    testHistoryPlaybackEditor();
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
    auto* minorSwitch = find(*editor, "C#2 MIDI 37");
    auto* silentKey = dynamic_cast<juce::TextButton*>(find(*editor, "G4 MIDI 67"));
    auto* playableKey = dynamic_cast<juce::TextButton*>(find(*editor, "C5 MIDI 72"));
    auto* labels = dynamic_cast<juce::TextButton*>(find(*editor, "Keyswitch labels"));
    auto* history = dynamic_cast<juce::TextButton*>(find(*editor, "History"));
    auto* harmony = dynamic_cast<juce::TextButton*>(find(*editor, "Harmony"));
    auto* readout = dynamic_cast<juce::TextButton*>(find(*editor, "Chord readout"));
    auto* playControls = dynamic_cast<juce::TextButton*>(find(*editor, "Play controls"));
    auto* suggestions = dynamic_cast<juce::TextButton*>(find(*editor, "Suggestions"));
    auto* replay = find(*editor, "Replay all");
    auto* scale = find(*editor, "Scale");
    CHECK(layout && style && octaveUp && switchKey && minorSwitch && silentKey && playableKey);
    CHECK(labels && history && harmony && readout && playControls && suggestions && replay && scale);
    CHECK(!labels->isVisible() && !replay->isVisible());
    layout->setSelectedId(static_cast<int>(khord::KeyboardMode::singleOctave) + 1, juce::sendNotificationSync);
    CHECK(processor.readSettings().singleOctave());
    CHECK(switchKey->isEnabled());
    CHECK(!silentKey->isEnabled());
    CHECK(playableKey->isEnabled());
    CHECK(labels->isVisible() && labels->getToggleState() && switchKey->getDescription().contains("Major"));
    auto* keyboard = switchKey->getParentComponent();
    auto* keyboardView = keyboard->findParentComponentOfClass<juce::Viewport>();
    CHECK(keyboardView != nullptr);
    const auto scrollPosition = keyboardView->getViewPositionX();
    history->onClick();
    CHECK(replay->isVisible() && scale->isVisible() && suggestion->isVisible());
    const auto heightWithAllSections = keyboard->getHeight();
    harmony->onClick();
    CHECK(!scale->isVisible() && replay->isVisible() && style->isVisible());
    CHECK(keyboard->getHeight() > heightWithAllSections);
    playControls->onClick();
    CHECK(!style->isVisible() && replay->isVisible() && !scale->isVisible() && layout->isVisible());
    suggestions->onClick();
    CHECK(!suggestion->isVisible() && replay->isVisible() && labels->getToggleState());
    readout->onClick();
    labels->onClick();
    CHECK(keyboard->getHeight() == switchKey->getHeight() && replay->isVisible());
    CHECK(keyboardView->getViewPositionX() == scrollPosition);
    labels->onClick();
    readout->onClick();
    suggestions->onClick();
    playControls->onClick();
    harmony->onClick();
    CHECK(keyboard->getHeight() == heightWithAllSections && style->isVisible() && scale->isVisible());

    midi.addEvent(juce::MidiMessage::noteOn(1, 37, static_cast<juce::uint8>(100)), 0);
    midi.addEvent(juce::MidiMessage::noteOff(1, 37), 1);
    run();
    CHECK(midi.isEmpty());
    layout->onChange(); // Refresh the editor from the processor snapshot.
    CHECK(minorSwitch->getDescription().contains("Minor") && minorSwitch->getDescription().contains("Switch active"));
    if (argc > 1)
        screenshot(*editor, juce::File(juce::String(argv[1])).getChildFile("c5-only.png"));
    history->onClick();
    harmony->onClick();
    readout->onClick();
    playControls->onClick();
    const auto heightWithSuggestions = keyboard->getHeight();
    suggestions->onClick();
    CHECK(keyboard->getHeight() > heightWithSuggestions);
    CHECK(keyboard->getHeight() - heightWithAllSections >= 240);
    CHECK(keyboardView->getViewPositionX() == scrollPosition && playableKey->isEnabled());
    if (argc > 1)
        screenshot(*editor, juce::File(juce::String(argv[1])).getChildFile("c5-focus.png"));

    const auto beforeRemapping = processor.readSettings();
    auto remapped = beforeRemapping;
    remapped.octaveMappings.entries[0] = {127, khord::SwitchTarget::smooth, 0, khord::SwitchMode::latch};
    CHECK(processor.updateSettings(remapped));
    run();
    layout->onChange();
    auto* farSwitch = find(*editor, "G9 MIDI 127");
    CHECK(farSwitch != nullptr && farSwitch->isEnabled() && farSwitch->getDescription().contains("Voice leading off"));
    CHECK(!switchKey->isEnabled());
    keyboardView->setViewPosition(keyboard->getWidth(), 0);
    CHECK(keyboardView->getViewArea().contains(farSwitch->getBounds()));
    CHECK(keyboardView->getViewArea().getRight() > farSwitch->getRight());
    if (argc > 1)
        screenshot(*editor, juce::File(juce::String(argv[1])).getChildFile("c5-focus-remapped.png"));
    CHECK(processor.updateSettings(beforeRemapping));
    run();
    layout->onChange();
    keyboardView->setViewPosition(scrollPosition, 0);
    suggestions->onClick();
    playControls->onClick();
    readout->onClick();
    harmony->onClick();
    history->onClick();
    CHECK(keyboard->getHeight() == heightWithAllSections);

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
    const auto restoredInstance = std::make_unique<PerformanceProcessor>(juce::File{});
    auto& restored = *restoredInstance;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(sameSettings(restored.readSettings(), processor.readSettings()));

    // Dense panics use the storage reserved during prepareToPlay, even after repeated use.
    restored.prepareToPlay(48000, 128);
    auto manual = restored.readSettings();
    manual.keyboardMode = khord::KeyboardMode::full;
    manual.divisi = false;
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

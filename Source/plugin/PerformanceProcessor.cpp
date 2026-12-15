#include "PerformanceProcessor.h"
#include "PerformanceEditor.h"

#include <limits>

PerformanceProcessor::PerformanceProcessor(juce::File preferences)
    : AudioProcessor(BusesProperties().withOutput("Silent output", juce::AudioChannelSet::stereo(), true)),
      preferencesFile(std::move(preferences))
{
    if (preferencesFile == juce::File{}) return;
    palette = khord::palette::readWorkspace(preferencesFile.getSiblingFile("Palette.json"));
    const auto values = khord::presets::readPreferences(preferencesFile);
    uiScale.store(values.scale);
    suggestionsEnabled.store(values.suggestions);
    current.history = values.history;
    current.settings.keyboardMode = savedSettings.keyboardMode = values.keyboardMode;
    changes.publish(current);
}

void PerformanceProcessor::prepareToPlay(double rate, int)
{
    engine.prepare(rate);
    previewRate = rate > 0 ? rate : 48000;
    // Three MIDI bytes, a sample position and a length per event in JUCE's buffer.
    largeMidiOutput.ensureSize(vstEventLimit * 9);
    transferredMidiStorage = false;
    panic();
}
void PerformanceProcessor::releaseResources() { panic(); }
void PerformanceProcessor::reset() { panic(); }

bool PerformanceProcessor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    return layout.getMainInputChannelSet().isDisabled()
        && layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

juce::AudioProcessorEditor* PerformanceProcessor::createEditor() { return new PerformanceEditor(*this); }

khord::Settings PerformanceProcessor::readSettings() const
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    return settingsWithMidi(current);
}

bool PerformanceProcessor::updateSettings(const khord::Settings& settings, bool recall)
{
    if (!khord::valid(settings)) return false;
    const std::lock_guard<std::mutex> guard(configurationMutex);
    replaceSettings(settings, settingsWithMidi(current), recall);
    return true;
}

bool PerformanceProcessor::modifySettings(const std::function<void(khord::Settings&)>& modify)
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    const auto before = settingsWithMidi(current);
    auto settings = before;
    modify(settings);
    if (!khord::valid(settings)) return false;
    replaceSettings(settings, before);
    return true;
}

khord::Settings PerformanceProcessor::settingsWithMidi(const Configuration& config) const noexcept
{
    auto result = config.settings;
    for (std::size_t i = 0; i < midiValues.size(); ++i)
    {
        const auto packed = midiValues[i].load(std::memory_order_acquire);
        const auto value = static_cast<std::uint32_t>(packed);
        if (value != 0 && packed >> 32 == config.midiGenerations[i])
            khord::setMidiValue(result, static_cast<khord::MidiTarget>(i), static_cast<int>(value - 1));
    }
    return result;
}

void PerformanceProcessor::replaceSettings(const khord::Settings& settings, const khord::Settings& before, bool recall)
{
    for (std::size_t i = 0; i < midiValues.size(); ++i)
    {
        const auto target = static_cast<khord::MidiTarget>(i);
        if (recall || !(before.midiBindings[i] == settings.midiBindings[i])
            || khord::midiValue(before, target) != khord::midiValue(settings, target))
        {
            const auto generation = ++current.midiGenerations[i];
            midiValues[i].store(std::uint64_t{generation} << 32, std::memory_order_release);
        }
    }
    current.settings = settings;
    if (recall) ++current.recall;
    changes.publish(current);
}

void PerformanceProcessor::publishMidiValues(const khord::Settings& settings) noexcept
{
    for (std::size_t i = 0; i < midiValues.size(); ++i)
    {
        const auto target = static_cast<khord::MidiTarget>(i);
        const int value = khord::midiValue(settings, target);
        if (value == khord::midiValue(applied.settings, target)) continue;
        auto previous = midiValues[i].load(std::memory_order_acquire);
        const std::uint64_t generation = applied.midiGenerations[i];
        if (previous >> 32 == generation)
        {
            const auto packed = (generation << 32) | static_cast<std::uint32_t>(value + 1);
            midiValues[i].compare_exchange_strong(previous, packed, std::memory_order_release, std::memory_order_relaxed);
        }
    }
    applied.settings = settings;
}

void PerformanceProcessor::setKeyboardMode(khord::KeyboardMode mode)
{
    if (mode != khord::KeyboardMode::full && mode != khord::KeyboardMode::singleOctave) return;
    const std::lock_guard<std::mutex> guard(configurationMutex);
    const auto before = settingsWithMidi(current);
    auto settings = before;
    if (settings.keyboardMode == mode) return;
    settings.keyboardMode = mode;
    replaceSettings(settings, before);
    persistPreferences([mode](auto& preferences) { preferences.keyboardMode = mode; });
}

khord::HistoryOptions PerformanceProcessor::readHistoryOptions() const
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    return current.history;
}

bool PerformanceProcessor::updateHistoryOptions(khord::HistoryOptions options)
{
    if (options.capacity < 1 || options.capacity > static_cast<int>(khord::HistorySnapshot::limits)) return false;
    const std::lock_guard<std::mutex> guard(configurationMutex);
    current.history = options;
    changes.publish(current);
    persistPreferences([options](auto& preferences) { preferences.history = options; });
    return true;
}

void PerformanceProcessor::setSuggestionsEnabled(bool enabled)
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    suggestionsEnabled.store(enabled);
    persistPreferences([enabled](auto& preferences) { preferences.suggestions = enabled; });
}

void PerformanceProcessor::setUiScale(int percent)
{
    if (percent < 75 || percent > 150 || percent % 25 != 0) return;
    const std::lock_guard<std::mutex> guard(configurationMutex);
    uiScale.store(percent);
    persistPreferences([percent](auto& preferences) { preferences.scale = percent; });
}

khord::presets::PerformanceSections PerformanceProcessor::readSections() const
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    return preferencesFile == juce::File{} ? sections : khord::presets::readPreferences(preferencesFile).sections;
}

void PerformanceProcessor::setSectionOpen(bool khord::presets::PerformanceSections::* section, bool open)
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    sections.*section = open;
    persistPreferences([section, open](auto& preferences) { preferences.sections.*section = open; });
}

khord::presets::EditorSize PerformanceProcessor::readEditorSize() const
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    return preferencesFile == juce::File{} ? editorSize : khord::presets::readPreferences(preferencesFile).editorSize;
}

void PerformanceProcessor::saveEditorSize(khord::presets::EditorSize size)
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    editorSize = size.constrained();
    persistPreferences([this](auto& preferences) { preferences.editorSize = editorSize; });
}

void PerformanceProcessor::persistPreferences(const std::function<void(khord::presets::Preferences&)>& update)
{
    if (preferencesFile != juce::File{})
        khord::presets::updatePreferences(preferencesFile, update);
}

khord::presets::State PerformanceProcessor::presetState() const
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    const auto settings = settingsWithMidi(current);
    return {{presetName, settings}, presetId,
             restoredDirty || !khord::presets::sameSettings(settings, savedSettings)};
}

void PerformanceProcessor::installState(const khord::presets::State& state)
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    savedSettings = state.preset.settings;
    presetName = state.preset.name;
    presetId = state.id;
    restoredDirty = state.dirty;
    settingCapture.store(0);
    replaceSettings(savedSettings, current.settings, true);
}

void PerformanceProcessor::recallPreset(const khord::presets::Record& record)
{
    installState({record.preset, record.id, false});
}

void PerformanceProcessor::markSaved(const khord::presets::Record& record)
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    presetId = record.id;
    presetName = record.preset.name;
    savedSettings = record.preset.settings;
    restoredDirty = false;
}

void PerformanceProcessor::detachPreset(const juce::String& id)
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    if (id == presetId)
    {
        presetId.clear();
        restoredDirty = true;
    }
}

bool PerformanceProcessor::takeHistory(khord::HistorySnapshot& value) noexcept
{
    histories.take(editorHistory);
    if (editorHistory.revision == value.revision) return false;
    value = editorHistory;
    return true;
}

void PerformanceProcessor::triggerSuggestion(const khord::Suggestion& suggestion, bool pressed) noexcept
{
    if (suggestion.root < 0 || suggestion.root > 127) return;
    const auto status = pressed ? khord::ChordEngine::suggestOn : khord::ChordEngine::suggestOff;
    enqueue({0, status, static_cast<std::uint8_t>(suggestion.root), 100, true,
             suggestion.commandArgument()});
}

void PerformanceProcessor::replayHistory(std::uint32_t id) noexcept
{
    enqueue({0, khord::ChordEngine::replayHistory, 0, 0, true, id});
}

void PerformanceProcessor::toggleHistoryPlayback() noexcept
{
    enqueue({0, khord::ChordEngine::toggleHistoryPlayback, 0, 0, true});
}

void PerformanceProcessor::clearHistory() noexcept { enqueue({0, khord::ChordEngine::clearHistory, 0, 0, true}); }

void PerformanceProcessor::armLearn(bool armed) noexcept
{
    settingCapture.store(0);
    learnedNote.store(-1);
    learnArmed.store(armed);
}

void PerformanceProcessor::armSettingLearn(bool armed) noexcept
{
    learnArmed.store(false);
    learnedNote.store(-1);
    settingCapture.store(armed ? waitingForSource : 0);
}

khord::MidiSource PerformanceProcessor::learnedSettingSource() const noexcept
{
    const int encoded = settingCapture.load() - captureBase;
    if (encoded < 0) return {};
    const auto type = encoded >= midiAddresses ? khord::MidiSourceType::controller : khord::MidiSourceType::note;
    const int address = encoded % midiAddresses;
    return {type, address / 128 + 1, address % 128};
}

PerformanceProcessor::BindingResult PerformanceProcessor::assignMidiBinding(khord::MidiTarget target,
                                                                             khord::MidiSource source, bool proceed)
{
    BindingResult result;
    if (!khord::valid(target) || !khord::valid(source)) return result;
    const std::lock_guard<std::mutex> guard(configurationMutex);
    const auto before = settingsWithMidi(current);
    auto settings = before;
    const auto index = static_cast<std::size_t>(target);
    if (settings.midiBindings[index] == source)
    {
        result.assigned = true;
        return result;
    }

    const auto other = std::find(settings.midiBindings.begin(), settings.midiBindings.end(), source);
    if (other != settings.midiBindings.end())
        result.other = static_cast<khord::MidiTarget>(other - settings.midiBindings.begin());

    const auto mappedNote = [&](const khord::Mappings& mappings)
    {
        return std::any_of(mappings.entries.begin(), mappings.entries.begin() + mappings.count,
                           [&](const auto& mapping) { return mapping.note == source.number; });
    };
    if (source.type == khord::MidiSourceType::note)
    {
        const bool fullSwitch = mappedNote(settings.mappings);
        result.keyswitch = fullSwitch || mappedNote(settings.octaveMappings);
        result.playable = !fullSwitch || khord::inPlayableOctave(source.number)
            || (settings.freePlay() && !settings.singleOctave());
    }
    else result.controller = result.other == khord::MidiTarget::count;

    if (!proceed && (other != settings.midiBindings.end() || result.keyswitch || result.playable || result.controller))
        return result;
    if (other != settings.midiBindings.end()) *other = {};
    settings.midiBindings[index] = source;
    replaceSettings(settings, before);
    result.assigned = true;
    return result;
}

void PerformanceProcessor::unsetMidiBinding(khord::MidiTarget target)
{
    if (khord::valid(target))
        modifySettings([target](auto& settings) { settings.midiBindings[static_cast<std::size_t>(target)] = {}; });
}

void PerformanceProcessor::indexMidiBindings(const khord::MidiBindings& bindings) noexcept
{
    learnedNoteTargets.fill(0);
    learnedCcTargets.fill(0);
    for (std::size_t i = 0; i < bindings.size(); ++i)
    {
        const auto& source = bindings[i];
        if (source.type == khord::MidiSourceType::none) continue;
        const auto address = (source.channel - 1) * 128 + source.number;
        auto& index = source.type == khord::MidiSourceType::note ? learnedNoteTargets : learnedCcTargets;
        index[address] = static_cast<std::uint8_t>(i + 1);
    }
}

bool PerformanceProcessor::captureSetting(int address) noexcept
{
    const int captured = captureBase + address;
    int expected = settingCapture.load(std::memory_order_relaxed);
    if (expected != waitingForSource) return expected == captured;
    return settingCapture.compare_exchange_strong(expected, captured) || expected == captured;
}

void PerformanceProcessor::addMidiControl(int targetIndex, const khord::Event& event,
                                         bool note, std::size_t& count) noexcept
{
    const int target = targetIndex - 1;
    if (target == static_cast<int>(khord::MidiTarget::resetProgression) && !note)
    {
        const bool high = event.velocity >= 64;
        const bool triggered = high && !resetCcHigh;
        resetCcHigh = high;
        if (!triggered) return;
    }
    input[count++] = {event.sample, khord::ChordEngine::midiControl, static_cast<std::uint8_t>(note),
                      event.velocity, true, static_cast<std::uint32_t>(target)};
}

void PerformanceProcessor::enqueue(khord::Event event) noexcept
{
    const auto write = writeIndex.load(std::memory_order_relaxed);
    const auto next = (write + 1) % queueCapacity;
    if (next == readIndex.load(std::memory_order_acquire))
    {
        uiOverflow.store(true);
        return;
    }
    queued[write] = event;
    writeIndex.store(next, std::memory_order_release);
}

void PerformanceProcessor::uiNote(int note, bool pressed) noexcept
{
    if (note >= 0 && note < 128)
        enqueue({0, static_cast<std::uint8_t>(pressed ? 0x90 : 0x80),
                 static_cast<std::uint8_t>(note), static_cast<std::uint8_t>(pressed ? 100 : 0), true});
}

void PerformanceProcessor::releaseUi() noexcept { enqueue({0, khord::ChordEngine::releaseEditor, 0, 0, true}); }

bool PerformanceProcessor::transportChanged(int blockSize) noexcept
{
    const auto* playhead = getPlayHead();
    const auto position = playhead ? playhead->getPosition() : juce::nullopt;
    if (!position)
    {
        const bool stopped = wasPlaying;
        wasPlaying = false;
        expectedPosition.reset();
        return stopped;
    }
    const auto playing = position->getIsPlaying();
    const auto sample = position->getTimeInSamples();
    const bool changed = wasPlaying && (!playing || (sample && expectedPosition && *sample != *expectedPosition));
    expectedPosition.reset();
    if (playing && sample && *sample <= std::numeric_limits<juce::int64>::max() - blockSize)
        expectedPosition = *sample + blockSize;
    wasPlaying = playing;
    return changed;
}

void PerformanceProcessor::run(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi, bool bypassed)
{
    audio.clear();
    const auto block = audio.getNumSamples();
    if (block == 0)
    {
        midi.clear();
        panic();
        return;
    }
    Configuration next;
    const bool changed = changes.take(next);
    const bool recalled = changed && next.recall != applied.recall;
    if (changed)
    {
        next.settings = settingsWithMidi(next);
        if (next.settings.inputChannel != applied.settings.inputChannel) physicalDown.fill(false);
        if (recalled || !(next.settings.midiBindings == applied.settings.midiBindings))
            indexMidiBindings(next.settings.midiBindings);
        constexpr auto reset = static_cast<std::size_t>(khord::MidiTarget::resetProgression);
        if (recalled || !(next.settings.midiBindings[reset] == applied.settings.midiBindings[reset]))
            resetCcHigh = false;
        engine.configure(next.settings, recalled);
        engine.configureHistory(next.history);
        applied = next;
    }
    if (progressionResetPending.exchange(false)) engine.resetProgression();

    const bool previouslyPlaying = wasPlaying;
    const bool transport = transportChanged(block);
    const bool requested = panicPending.exchange(false);
    const bool overflow = uiOverflow.exchange(false);
    const bool flush = recalled || transport || requested || bypassed || overflow;
    if (flush)
    {
        if (transport || bypassed || overflow) capturedNotes.fill(false);
        physicalDown.fill(false);
    }

    std::size_t count = 0;
    auto read = readIndex.load(std::memory_order_relaxed);
    const auto end = writeIndex.load(std::memory_order_acquire);
    if (!flush)
        for (; read != end; read = (read + 1) % queueCapacity)
            input[count++] = queued[read];
    readIndex.store(end, std::memory_order_release);

    bool midiPanic = false;
    if (!bypassed && !overflow)
    {
        std::size_t inspected = 0;
        for (const auto message : midi)
        {
            // Bound even a flood of messages that this plug-in consumes.
            if (++inspected > khord::maxMidiInputEvents)
            {
                count = input.size() + 1;
                break;
            }
            if (message.numBytes != 3) continue;
            const auto status = message.data[0];
            const auto type = status & 0xf0;
            const auto note = message.data[1];
            const auto velocity = message.data[2];
            if (note > 127 || velocity > 127) continue;
            const khord::Event event { juce::jlimit(0, block - 1, message.samplePosition), status, note, velocity };
            const auto id = (status & 15) * 128 + note;
            if (type == 0x80 || type == 0x90)
            {
                const bool pressed = type == 0x90 && velocity != 0;
                if (capturedNotes[id])
                {
                    if (!pressed) capturedNotes[id] = false;
                    continue;
                }
                if (!physicalDown[id])
                {
                    const bool captured = pressed && captureSetting(id);
                    const int learned = learnedNoteTargets[id];
                    if (captured || learned != 0)
                    {
                        if (pressed)
                        {
                            capturedNotes[id] = true;
                            if (!captured) addMidiControl(learned, event, true, count);
                        }
                        continue;
                    }
                }
                const int channel = applied.settings.inputChannel;
                if (channel != 0 && (status & 15) + 1 != channel) continue;
                if (pressed && !physicalDown[id] && learnArmed.exchange(false))
                {
                    capturedNotes[id] = true;
                    learnedNote.store(note);
                    continue;
                }
                physicalDown[id] = pressed;
            }
            else if (!event.isController()) continue;
            else if (event.isPanicController())
            {
                physicalDown.fill(false);
                midiPanic = true;
            }
            else
            {
                const bool captured = captureSetting(midiAddresses + id);
                const int learned = learnedCcTargets[id];
                if (captured || learned != 0)
                {
                    if (!captured) addMidiControl(learned, event, false, count);
                    continue;
                }
            }

            input[count++] = event;
        }
    }
    const bool accepted = engine.process(input.data(), count, output, flush, block);
    if (!accepted)
    {
        capturedNotes.fill(false);
        physicalDown.fill(false);
    }
    const auto endOfOutput = output.events.begin() + output.size;
    const auto noteCount = static_cast<std::size_t>(std::count_if(output.events.begin(), endOfOutput,
        [](const khord::Event& event) { return !event.isController(); }));
    const std::size_t controllerChannels = applied.settings.divisi ? khord::midiChannels : 1;
    const auto eventCount = noteCount + (output.size - noteCount) * controllerChannels;
    auto noteSlots = vstEventLimit - nDeferredOutput;
    const auto previewCount = preview.render(block, previewRate,
        flush || midiPanic || !accepted || (!previouslyPlaying && wasPlaying),
        previewEvents.data(), noteSlots - std::min(noteSlots, noteCount));
    noteSlots -= previewCount;
    midi.clear();
    // The VST3 adapter reuses its MIDI buffer. Give it preallocated storage
    // on the first burst that exceeds its normal 2048-byte reserve.
    if (!transferredMidiStorage && eventCount + nDeferredOutput + previewCount > khord::EventOutput::chordCapacity)
    {
        midi.swapWith(largeMidiOutput);
        transferredMidiStorage = true;
    }
    const auto write = [&](const khord::Event& event, int sample, bool fromPreview)
    {
        if (!event.isController())
        {
            const auto address = (event.status & 15) * 128 + event.note;
            auto& own = fromPreview ? previewNotes[address] : liveNotes[address];
            const bool other = fromPreview ? liveNotes[address] : previewNotes[address];
            own = (event.status & 0xf0) == 0x90 && event.velocity != 0;
            if (other) return; // Keep a shared channel/pitch sounding until both sources release it.
        }
        const std::uint8_t bytes[] {event.status, event.note, event.velocity};
        midi.addEvent(bytes, 3, sample);
    };
    std::size_t previewIndex = 0;
    const auto through = [&](int sample)
    {
        while (previewIndex < previewCount && previewEvents[previewIndex].sample <= sample)
        {
            const auto& event = previewEvents[previewIndex++];
            write(event, event.sample, true);
        }
    };
    through(0);
    for (std::size_t i = 0; i < nDeferredOutput; ++i) write(deferredOutput[i], 0, false);
    // Reserve room for every note event before writing controllers. If a dense
    // panic needs another callback, defer only its excess note events.
    auto controllerSlots = noteSlots - std::min(noteCount, noteSlots);
    nDeferredOutput = 0;
    for (auto event = output.events.begin(); event != endOfOutput; ++event)
    {
        through(event->sample);
        if (event->isController())
        {
            // Deliver each CC to every Divisi part or drop the entire copy
            // group at the host limit so controller state stays in sync.
            if (controllerSlots < controllerChannels) continue;
            controllerSlots -= controllerChannels;
            if (applied.settings.divisi)
            {
                auto controller = *event;
                for (int channel = 0; channel < khord::midiChannels; ++channel)
                {
                    controller.status = static_cast<std::uint8_t>(0xb0 | channel);
                    write(controller, event->sample, false);
                }
                continue;
            }
        }
        else if (noteSlots == 0)
        {
            deferredOutput[nDeferredOutput++] = *event;
            continue;
        }
        else --noteSlots;
        write(*event, event->sample, false);
    }
    through(block - 1);
    publishMidiValues(engine.baseSettings());
    snapshots.publish(engine.snapshot());
    const auto revision = engine.historyRevision();
    if (revision != lastHistoryRevision)
    {
        lastHistoryRevision = revision;
        histories.publish(engine.historySnapshot());
    }
}

void PerformanceProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    run(audio, midi, false);
}

void PerformanceProcessor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    run(audio, midi, true);
}

void PerformanceProcessor::getStateInformation(juce::MemoryBlock& state)
{
    const auto text = khord::presets::encodeState(presetState(), khord::palette::encode(readPalette()));
    state.replaceAll(text.toRawUTF8(), text.getNumBytesAsUTF8());
}

void PerformanceProcessor::setStateInformation(const void* data, int size)
{
    khord::presets::State state;
    juce::var savedPalette;
    if (khord::presets::decodeState(data, size, state, &savedPalette).failed()) return;
    khord::palette::State next;
    khord::palette::decode(savedPalette, next);
    {
        const std::lock_guard<std::mutex> guard(paletteMutex);
        palette = std::move(next);
    }
    installState(state);
}

khord::palette::State PerformanceProcessor::readPalette() const
{
    const std::lock_guard<std::mutex> guard(paletteMutex);
    return palette;
}

juce::Result PerformanceProcessor::changePalette(const std::function<void(khord::palette::State&)>& change)
{
    khord::palette::State next;
    {
        const std::lock_guard<std::mutex> guard(paletteMutex);
        change(palette);
        next = palette;
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return khord::palette::writeWorkspace(
        preferencesFile == juce::File{} ? juce::File{} : preferencesFile.getSiblingFile("Palette.json"), next);
}

std::shared_ptr<khord::palette::DragDirectory> PerformanceProcessor::paletteDragDirectory()
{
    if (!paletteExports) paletteExports = std::make_shared<khord::palette::DragDirectory>();
    return paletteExports;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PerformanceProcessor; }

#include "PerformanceProcessor.h"
#include "PerformanceEditor.h"

#include <limits>

PerformanceProcessor::PerformanceProcessor(juce::File preferences)
    : AudioProcessor(BusesProperties().withOutput("Silent output", juce::AudioChannelSet::stereo(), true)),
      preferencesFile(std::move(preferences))
{
    if (preferencesFile == juce::File{}) return;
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
    return current.settings;
}

bool PerformanceProcessor::updateSettings(const khord::Settings& settings, bool recall)
{
    if (!khord::valid(settings)) return false;
    const std::lock_guard<std::mutex> guard(configurationMutex);
    current.settings = settings;
    if (recall) ++current.recall;
    changes.publish(current);
    return true;
}

void PerformanceProcessor::setKeyboardMode(khord::KeyboardMode mode)
{
    if (mode != khord::KeyboardMode::full && mode != khord::KeyboardMode::singleOctave) return;
    const std::lock_guard<std::mutex> guard(configurationMutex);
    if (current.settings.keyboardMode == mode) return;
    current.settings.keyboardMode = mode;
    changes.publish(current);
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
    return {{presetName, current.settings}, presetId,
             restoredDirty || !khord::presets::sameSettings(current.settings, savedSettings)};
}

void PerformanceProcessor::installState(const khord::presets::State& state)
{
    const std::lock_guard<std::mutex> guard(configurationMutex);
    current.settings = savedSettings = state.preset.settings;
    presetName = state.preset.name;
    presetId = state.id;
    restoredDirty = state.dirty;
    ++current.recall;
    changes.publish(current);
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

void PerformanceProcessor::clearHistory() noexcept { enqueue({0, khord::ChordEngine::clearHistory, 0, 0, true}); }

void PerformanceProcessor::armLearn(bool armed) noexcept
{
    learnedNote.store(-1);
    learnArmed.store(armed);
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
        engine.configure(next.settings, recalled);
        engine.configureHistory(next.history);
        applied = next;
    }

    const bool transport = transportChanged(block);
    const bool requested = panicPending.exchange(false);
    const bool overflow = uiOverflow.exchange(false);
    const bool flush = recalled || transport || requested || bypassed || overflow;
    if (flush)
    {
        capturedNotes.fill(false);
        physicalDown.fill(false);
    }

    std::size_t count = 0;
    auto read = readIndex.load(std::memory_order_relaxed);
    const auto end = writeIndex.load(std::memory_order_acquire);
    if (!flush)
        for (; read != end; read = (read + 1) % queueCapacity)
            input[count++] = queued[read];
    readIndex.store(end, std::memory_order_release);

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
            if (type == 0x80 || type == 0x90)
            {
                const bool pressed = type == 0x90 && velocity != 0;
                const auto id = (status & 15) * 128 + note;
                if (capturedNotes[id])
                {
                    if (!pressed) capturedNotes[id] = false;
                    continue;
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
            else if (event.isPanicController()) physicalDown.fill(false);

            input[count++] = event;
        }
    }
    if (!engine.process(input.data(), count, output, flush, block))
    {
        capturedNotes.fill(false);
        physicalDown.fill(false);
    }
    const auto endOfOutput = output.events.begin() + output.size;
    const auto noteCount = static_cast<std::size_t>(std::count_if(output.events.begin(), endOfOutput,
        [](const khord::Event& event) { return !event.isController(); }));
    const std::size_t controllerChannels = applied.settings.divisi ? khord::midiChannels : 1;
    const auto eventCount = noteCount + (output.size - noteCount) * controllerChannels;
    midi.clear();
    // The VST3 adapter reuses its MIDI buffer. Give it preallocated storage
    // on the first burst that exceeds its normal 2048-byte reserve.
    if (!transferredMidiStorage && eventCount + nDeferredOutput > khord::EventOutput::chordCapacity)
    {
        midi.swapWith(largeMidiOutput);
        transferredMidiStorage = true;
    }
    const auto write = [&midi](const khord::Event& event, int sample)
    {
        const std::uint8_t bytes[] {event.status, event.note, event.velocity};
        midi.addEvent(bytes, 3, sample);
    };
    for (std::size_t i = 0; i < nDeferredOutput; ++i) write(deferredOutput[i], 0);
    auto noteSlots = vstEventLimit - nDeferredOutput;
    // Reserve room for every note event before writing controllers. If a dense
    // panic needs another callback, defer only its excess note events.
    auto controllerSlots = noteSlots - std::min(noteCount, noteSlots);
    nDeferredOutput = 0;
    for (auto event = output.events.begin(); event != endOfOutput; ++event)
    {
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
                    write(controller, event->sample);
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
        write(*event, event->sample);
    }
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
    const auto text = khord::presets::encodeState(presetState());
    state.replaceAll(text.toRawUTF8(), text.getNumBytesAsUTF8());
}

void PerformanceProcessor::setStateInformation(const void* data, int size)
{
    khord::presets::State state;
    if (khord::presets::decodeState(data, size, state).wasOk()) installState(state);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PerformanceProcessor; }

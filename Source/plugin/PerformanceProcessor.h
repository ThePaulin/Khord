#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "engine/ChordEngine.h"
#include "engine/Suggestions.h"
#include "RealtimeMailbox.h"
#include "PresetStore.h"
#include "OrchestrationMidi.h"
#include "PaletteMidi.h"
#include "MidiPreview.h"

#include <mutex>

class PerformanceProcessor final : public juce::AudioProcessor
{
public:
    explicit PerformanceProcessor(juce::File preferences = khord::presets::userDirectory().getChildFile("Preferences.json"));
    const juce::String getName() const override { return "Khord"; }
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Init"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    khord::Settings readSettings() const;
    bool updateSettings(const khord::Settings&, bool recall = false);
    bool modifySettings(const std::function<void(khord::Settings&)>&);
    void setKeyboardMode(khord::KeyboardMode);
    bool takeSnapshot(khord::ChordSnapshot& snapshot) noexcept
    {
        const bool changed = snapshots.take(editorSnapshot);
        snapshot = editorSnapshot;
        return changed;
    }
    void panic() noexcept { panicPending.store(true); }
    khord::HistoryOptions readHistoryOptions() const;
    bool updateHistoryOptions(khord::HistoryOptions);
    bool takeHistory(khord::HistorySnapshot& value) noexcept;
    bool getSuggestionsEnabled() const noexcept { return suggestionsEnabled.load(); }
    void setSuggestionsEnabled(bool enabled);
    khord::presets::State presetState() const;
    void recallPreset(const khord::presets::Record&);
    void markSaved(const khord::presets::Record&);
    void detachPreset(const juce::String& id);
    void triggerSuggestion(const khord::Suggestion&, bool pressed) noexcept;
    void replayHistory(std::uint32_t id) noexcept;
    void toggleHistoryPlayback() noexcept;
    void clearHistory() noexcept;
    void resetProgression() noexcept { progressionResetPending.store(true); }
    void uiNote(int note, bool pressed) noexcept;
    void releaseUi() noexcept;
    void armLearn(bool armed) noexcept;
    int takeLearnedNote() noexcept { return learnedNote.exchange(-1); }
    void armSettingLearn(bool armed) noexcept;
    bool settingLearnActive() const noexcept { return settingCapture.load() != 0; }
    khord::MidiSource learnedSettingSource() const noexcept;
    struct BindingResult
    {
        bool assigned = false;
        khord::MidiTarget other = khord::MidiTarget::count;
        bool keyswitch = false, playable = false, controller = false;
    };
    BindingResult assignMidiBinding(khord::MidiTarget, khord::MidiSource, bool proceed = false);
    void unsetMidiBinding(khord::MidiTarget);
    int getUiScale() const noexcept { return uiScale.load(); }
    void setUiScale(int percent);
    khord::presets::PerformanceSections readSections() const;
    void setSectionOpen(bool khord::presets::PerformanceSections::* section, bool open);
    khord::presets::EditorSize readEditorSize() const;
    void saveEditorSize(khord::presets::EditorSize);
    khord::orchestration::Session& orchestrationSession() noexcept { return orchestration; }
    khord::preview::Player& midiPreview() noexcept { return preview; }
    khord::palette::State readPalette() const;
    juce::Result changePalette(const std::function<void(khord::palette::State&)>&);
    std::shared_ptr<khord::palette::DragDirectory> paletteDragDirectory();

private:
    struct Configuration
    {
        khord::Settings settings;
        khord::HistoryOptions history;
        unsigned recall = 0;
        std::array<std::uint32_t, khord::midiTargetCount> midiGenerations {};
    };
    void enqueue(khord::Event) noexcept;
    void persistPreferences(const std::function<void(khord::presets::Preferences&)>&);
    void installState(const khord::presets::State&);
    khord::Settings settingsWithMidi(const Configuration&) const noexcept;
    void replaceSettings(const khord::Settings&, const khord::Settings& before, bool recall = false);
    void publishMidiValues(const khord::Settings&) noexcept;
    void indexMidiBindings(const khord::MidiBindings&) noexcept;
    bool captureSetting(int address) noexcept;
    void addMidiControl(int targetIndex, const khord::Event&, bool note, std::size_t& count) noexcept;
    void run(juce::AudioBuffer<float>&, juce::MidiBuffer&, bool bypassed);
    bool transportChanged(int blockSize) noexcept;

    mutable std::mutex configurationMutex;
    Configuration current, applied;
    juce::File preferencesFile;
    khord::presets::PerformanceSections sections;
    khord::presets::EditorSize editorSize;
    khord::orchestration::Session orchestration;
    mutable std::mutex paletteMutex;
    khord::palette::State palette;
    std::shared_ptr<khord::palette::DragDirectory> paletteExports; // Editor thread only.
    juce::String presetName { "Init" }, presetId;
    khord::Settings savedSettings;
    bool restoredDirty = false;
    RealtimeMailbox<Configuration> changes;
    RealtimeMailbox<khord::ChordSnapshot> snapshots;
    RealtimeMailbox<khord::HistorySnapshot> histories;
    khord::ChordSnapshot editorSnapshot;
    khord::HistorySnapshot editorHistory;
    khord::ChordEngine engine;
    std::uint32_t lastHistoryRevision = 0;
    std::array<khord::Event, khord::maxBlockInputEvents> input {};
    khord::ChordEngine::Output output;
    juce::MidiBuffer largeMidiOutput;
    bool transferredMidiStorage = false;
    // JUCE's VST3 conversion accepts at most 2048 events per callback.
    static constexpr std::size_t vstEventLimit = 2048;
    std::array<khord::Event, khord::EventOutput::noteCapacity - vstEventLimit> deferredOutput {};
    khord::preview::Player preview;
    std::array<khord::Event, vstEventLimit> previewEvents {};
    std::array<bool, khord::preview::Player::addresses> liveNotes {}, previewNotes {};
    double previewRate = 48000;
    std::size_t nDeferredOutput = 0;
    bool wasPlaying = false;
    juce::Optional<juce::int64> expectedPosition;

    static constexpr unsigned queueCapacity = 64;
    static_assert(khord::maxMidiInputEvents + queueCapacity <= khord::maxBlockInputEvents);
    std::array<khord::Event, queueCapacity> queued {};
    std::atomic<unsigned> writeIndex { 0 }, readIndex { 0 };
    std::atomic<bool> panicPending { false }, uiOverflow { false }, learnArmed { false }, suggestionsEnabled { true };
    std::atomic<bool> progressionResetPending { false };
    std::atomic<int> learnedNote { -1 }, uiScale { 100 };
    // Each slot stores a configuration generation and the last hardware value.
    // A new editor value or binding invalidates writes from older callbacks.
    std::array<std::atomic<std::uint64_t>, khord::midiTargetCount> midiValues {};
    static constexpr int midiAddresses = 16 * 128;
    static constexpr int waitingForSource = 1, captureBase = 2;
    std::atomic<int> settingCapture { 0 };
    std::array<std::uint8_t, midiAddresses> learnedNoteTargets {}, learnedCcTargets {};
    bool resetCcHigh = false;
    std::array<bool, 16 * 128> capturedNotes {}, physicalDown {};
    static_assert(std::atomic<bool>::is_always_lock_free && std::atomic<int>::is_always_lock_free
                  && std::atomic<std::uint64_t>::is_always_lock_free);
};

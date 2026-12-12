#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "engine/ChordEngine.h"
#include "engine/Suggestions.h"
#include "RealtimeMailbox.h"
#include "PresetStore.h"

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
    void replayHistory(std::uint32_t id = 0) noexcept;
    void clearHistory() noexcept;
    void uiNote(int note, bool pressed) noexcept;
    void releaseUi() noexcept;
    void armLearn(bool armed) noexcept;
    int takeLearnedNote() noexcept { return learnedNote.exchange(-1); }
    int getUiScale() const noexcept { return uiScale.load(); }
    void setUiScale(int percent);
    khord::presets::PerformanceSections readSections() const;
    void setSectionOpen(bool khord::presets::PerformanceSections::* section, bool open);
    khord::presets::EditorSize readEditorSize() const;
    void saveEditorSize(khord::presets::EditorSize);

private:
    struct Configuration
    {
        khord::Settings settings;
        khord::HistoryOptions history;
        unsigned recall = 0;
    };
    void enqueue(khord::Event) noexcept;
    void persistPreferences(const std::function<void(khord::presets::Preferences&)>&);
    void installState(const khord::presets::State&);
    void run(juce::AudioBuffer<float>&, juce::MidiBuffer&, bool bypassed);
    bool transportChanged(int blockSize) noexcept;

    mutable std::mutex configurationMutex;
    Configuration current, applied;
    juce::File preferencesFile;
    khord::presets::PerformanceSections sections;
    khord::presets::EditorSize editorSize;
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
    std::size_t nDeferredOutput = 0;
    bool wasPlaying = false;
    juce::Optional<juce::int64> expectedPosition;

    static constexpr unsigned queueCapacity = 64;
    static_assert(khord::maxMidiInputEvents + queueCapacity <= khord::maxBlockInputEvents);
    std::array<khord::Event, queueCapacity> queued {};
    std::atomic<unsigned> writeIndex { 0 }, readIndex { 0 };
    std::atomic<bool> panicPending { false }, uiOverflow { false }, learnArmed { false }, suggestionsEnabled { true };
    std::atomic<int> learnedNote { -1 }, uiScale { 100 };
    std::array<bool, 16 * 128> capturedNotes {}, physicalDown {};
    static_assert(std::atomic<bool>::is_always_lock_free && std::atomic<int>::is_always_lock_free);
};

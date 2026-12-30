#pragma once

#include "OrchestrationMidi.h"
#include "PreviewControls.h"
#include "MidiNoteEditor.h"
#include <atomic>
#include <juce_gui_basics/juce_gui_basics.h>

class PerformanceProcessor;

class OrchestrationPanel final : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit OrchestrationPanel(PerformanceProcessor&);
    int contentHeight() const;
    std::function<void()> layoutChanged;
    void updatePlayback(khord::preview::Position);
    ~OrchestrationPanel() override;
    void setHistory(const khord::HistorySnapshot&);
    void paint(juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void fileDragEnter(const juce::StringArray&, int, int) override;
    void fileDragExit(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;

private:
    class PartRow;
    class ChordPlanEditor;
    class RunsEditor;
    class DragButton final : public juce::TextButton
    {
    public:
        std::function<void(juce::Component&)> startDrag;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;

    private:
        bool dragStarted = false;
    };

    void browseForMidi();
    void loadFile(const juce::File&);
    void useHistory();
    void applyGeneratedSource(khord::orchestration::Sketch, const juce::String& name);
    void saveMidi(juce::MemoryBlock, const juce::String& filename, const juce::String& title);
    void regenerate();
    void refreshScore();
    void applyScore(std::vector<khord::orchestration::Part>, int bank, int omitted = 0);
    void togglePlayback();
    void play(int part, bool continueScore = false, int tick = 0,
              khord::preview::Mode = khord::preview::Mode::playing);
    void refreshRouting();
    void selectPart(int);
    void openNoteEditor();
    void updateTimeline();
    void replaceSource();
    void exportMidi(int part);
    void dragMidi(int part, juce::Component& source);
    juce::String midiFilename(int part) const;
    void updateStatus();
    void report(const juce::String&, bool error = false);

    khord::HistorySnapshot history;
    PerformanceProcessor& processor;
    khord::orchestration::Session& session;
    PreviewControls playback;
    MidiNoteEditor noteEditor;
    using Histories = std::array<MidiNoteEditor::History, 15>;
    Histories editHistory;
    std::array<Histories, khord::orchestration::Session::editBanks> sectionHistory;
    juce::TextButton playScore;
    khord::preview::Position position;
    int endTick = 1;
    bool resumeAfterSeek = false;
    std::vector<std::unique_ptr<PartRow>> rows;
    juce::Label sourceHeading, sourceName, moodHeading, moodDescription, partsHeading, emptyScore, status, channelHeading;
    juce::TextButton browse, useCaptured, planChords, buildRuns, exportScore;
    std::unique_ptr<ChordPlanEditor> chordPlanEditor;
    std::unique_ptr<RunsEditor> runsEditor;
    DragButton dragScore;
    juce::ToggleButton doubling, counter, individualPlayers;
    juce::ComboBox mood;
    juce::Rectangle<int> dropZone, sidebar, scoreArea;
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragOver = false;
    std::shared_ptr<std::atomic<unsigned>> request = std::make_shared<std::atomic<unsigned>>(0);
};

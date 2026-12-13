#pragma once

#include "OrchestrationMidi.h"
#include <juce_gui_basics/juce_gui_basics.h>

class OrchestrationPanel final : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit OrchestrationPanel(khord::orchestration::Session&);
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
    void regenerate();
    void refreshScore();
    void exportMidi(int part);
    void dragMidi(int part, juce::Component& source);
    juce::String midiFilename(int part) const;
    void updateStatus();
    void report(const juce::String&, bool error = false);

    khord::HistorySnapshot history;
    khord::orchestration::Session& session;
    std::vector<std::unique_ptr<PartRow>> rows;
    juce::Label sourceHeading, sourceName, moodHeading, moodDescription, partsHeading, emptyScore, status;
    juce::TextButton browse, useCaptured, exportScore;
    DragButton dragScore;
    juce::ToggleButton doubling, counter;
    juce::ComboBox mood;
    juce::Rectangle<int> dropZone, sidebar, scoreArea;
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragOver = false;
};

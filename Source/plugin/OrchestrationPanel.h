#pragma once

#include "OrchestrationMidi.h"
#include <juce_gui_basics/juce_gui_basics.h>

class OrchestrationPanel final : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    OrchestrationPanel();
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
    void browseForMidi();
    void loadFile(const juce::File&);
    void useHistory();
    void regenerate();
    void exportMidi(int part);
    void report(const juce::String&, bool error = false);

    khord::HistorySnapshot history;
    khord::orchestration::Sketch sketch;
    std::vector<khord::orchestration::Part> parts;
    std::vector<std::unique_ptr<PartRow>> rows;
    juce::Label sourceHeading, sourceName, moodHeading, moodDescription, partsHeading, emptyScore, status;
    juce::TextButton browse, useCaptured, exportScore;
    juce::ToggleButton doubling, counter;
    juce::ComboBox mood;
    juce::Rectangle<int> dropZone, sidebar, scoreArea;
    juce::String sourceStem;
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragOver = false;
};

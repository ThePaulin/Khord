#pragma once

#include "PaletteMidi.h"
#include <juce_gui_basics/juce_gui_basics.h>

class PerformanceProcessor;

class PalettePanel final : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit PalettePanel(PerformanceProcessor&);
    ~PalettePanel() override;
    void refresh(const khord::palette::State&);
    void report(const juce::String&, bool error = false);

    void paint(juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void fileDragEnter(const juce::StringArray&, int, int) override;
    void fileDragExit(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;

private:
    class Card;
    void browse();
    void load(const juce::File&);
    void changeSettings();
    void save(std::size_t);
    void drag(std::size_t, juce::Component&);
    bool write(std::size_t, juce::MemoryOutputStream&);
    juce::String filename(std::size_t) const;

    PerformanceProcessor& processor;
    khord::palette::State shown;
    std::weak_ptr<khord::palette::DragDirectory> dragDirectory;
    std::array<std::unique_ptr<Card>, khord::palette::variations.size()> cards;
    juce::Label title, summary, status, tonicLabel, chordLabel, pivotLabel, transformsLabel, harmoniesLabel;
    juce::TextButton browseButton, clear;
    juce::ComboBox tonic, chordBeats, pivot;
    juce::Rectangle<int> dropBounds;
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragOver = false;
};

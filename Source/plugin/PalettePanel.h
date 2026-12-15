#pragma once

#include "PaletteMidi.h"
#include "PreviewControls.h"
#include "MidiNoteEditor.h"
#include <juce_gui_basics/juce_gui_basics.h>

class PerformanceProcessor;

class PalettePanel final : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit PalettePanel(PerformanceProcessor&);
    ~PalettePanel() override;
    void refresh(const khord::palette::State&, bool updateEditor = true);
    int contentHeight() const { return selected >= 0 ? 795 : 548; }
    std::function<void()> layoutChanged;
    void updatePlayback(khord::preview::Position);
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
    void togglePlayback(std::size_t);
    void play(std::size_t, int tick = 0, khord::preview::Mode = khord::preview::Mode::playing);
    void refreshRouting();
    void changeRouting(const std::function<void(khord::palette::State&)>&);
    void selectCard(int);
    void openNoteEditor();
    void save(std::size_t);
    void drag(std::size_t, juce::Component&);
    bool write(std::size_t, juce::MemoryOutputStream&);
    juce::String filename(std::size_t) const;

    PerformanceProcessor& processor;
    khord::palette::State shown;
    PreviewControls playback;
    MidiNoteEditor noteEditor;
    std::array<MidiNoteEditor::History, khord::palette::layerSlots> editHistory;
    std::array<khord::palette::Clip, khord::palette::variations.size()> generated;
    double viewBeats = 1;
    int selected = -1, selectedLayer = 0;
    bool resumeAfterSeek = false;
    khord::preview::Position position;
    std::weak_ptr<khord::palette::DragDirectory> dragDirectory;
    std::array<std::unique_ptr<Card>, khord::palette::variations.size()> cards;
    juce::Label title, summary, status, tonicLabel, chordLabel, pivotLabel, transformsLabel, harmoniesLabel;
    juce::TextButton browseButton, clear;
    juce::ComboBox tonic, chordBeats, pivot;
    juce::Rectangle<int> dropBounds;
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragOver = false;
};

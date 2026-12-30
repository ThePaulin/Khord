#pragma once

#include "MidiPreview.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <set>

class MidiNoteEditor final : public juce::Component
{
public:
    using Note = khord::orchestration::Note;
    using Edit = khord::NoteEdit;

    struct History
    {
        std::vector<Edit> undo, redo;
        void record(const Edit&);
    };

    using PlacementCheck = std::function<bool(const std::vector<Note>&, const std::set<int>& changedRows)>;

    MidiNoteEditor();
    ~MidiNoteEditor() override;

    void open(const juce::String& title, std::vector<Note> generated, Edit edited, History&,
              int quarter, int endTick, int limit, std::function<void(Edit)> commit,
              PlacementCheck canPlace = {});
    void close();
    void setTimelineEnd(int endTick);
    void setPosition(khord::preview::Position);
    void setMeters(std::vector<khord::preview::Plan::Meter>);
    std::function<void(int tick, bool finished)> seek;
    void setHasLayers(bool, int layer);
    std::function<void(int)> layerChanged;
    std::function<void()> closed;
    void resized() override;
    void paint(juce::Graphics&) override;

private:
    class Roll;
    const std::vector<Note>& notes() const;
    void select(int row);
    void selectionChanged();
    bool isSelected(int row) const { return selection.count(row) != 0; }
    void changeSelection(int startDelta, int pitchDelta, int lengthDelta, int velocityDelta,
                         std::vector<Note>& result) const;
    void syncSelection();
    void refresh();
    void apply(Edit, int row);
    void commitSelection(std::vector<Note>);
    void addNote(Note);
    void commitField(std::size_t);
    void setView();
    void setViewStart(int start);

    std::vector<Note> original;
    Edit edit;
    History* history = nullptr;
    std::function<void(Edit)> save;
    PlacementCheck validatePlacement;
    std::unique_ptr<Roll> roll;
    std::set<int> selection;
    int selected = -1, quarter = 480, timelineEnd = 1, tickLimit = khord::orchestration::maxTick;

    juce::Label heading;
    std::array<juce::Label, 4> fieldLabels;
    std::array<juce::TextEditor, 4> fields;
    juce::ComboBox layer, zoom;
    juce::Slider scroll;
    juce::TextButton add, remove, undo, redo, reset, closeButton;
};

#include "MidiNoteEditor.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
namespace preview = khord::preview;
const juce::Colour ivory(0xffe6d9bd), charcoal(0xff292a2b), screen(0xff202223);
const juce::Colour amber(0xffffb340), teal(0xff49c5b1);
constexpr std::array<const char*, 4> fieldNames {"Pitch", "Start", "Length", "Velocity"};
constexpr std::array<const char*, 4> accessibleNames {"Note pitch", "Note start tick", "Note length ticks", "Note velocity"};
constexpr std::array zoomFactors {1, 2, 4, 8, 16, 32, 64};

void name(juce::Component& component, const juce::String& title)
{
    component.setName(title);
    component.setTitle(title);
}

int noteHeight(int low, int high, int height)
{
    return std::max(1, height / (high - low + 1));
}
}

class MidiNoteEditor::Roll final : public juce::Component
{
public:
    explicit Roll(MidiNoteEditor& editor) : owner(editor)
    {
        name(*this, "Piano roll and velocity lane");
        setDescription("Drag a note to move it. Drag its right edge to resize. Double-click empty space to add a note.");
    }

    void setView(int start, int span)
    {
        viewStart = start;
        viewSpan = span;
        repaint();
    }

    void fitPitch()
    {
        low = 60;
        high = 71;
        if (!owner.notes().empty())
        {
            const auto pitchLess = [](const Note& a, const Note& b) { return a.pitch < b.pitch; };
            const auto extremes = std::minmax_element(owner.notes().begin(), owner.notes().end(), pitchLess);
            low = std::max(0, extremes.first->pitch - 3);
            high = std::min(127, std::max(low + 11, extremes.second->pitch + 3));
            low = std::min(low, high - 11);
        }
        repaint();
    }

    void setPosition(preview::Position next)
    {
        if (next.mode == position.mode && next.tick == position.tick) return;
        position = next;
        repaint();
    }

    void resized() override
    {
        plot = getLocalBounds();
        velocity = plot.removeFromBottom(39).withTrimmedTop(4);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(screen);
        const auto gridStep = std::max(1, viewSpan / std::max(1, owner.quarter * 24)) * owner.quarter;
        g.setColour(ivory.withAlpha(0.12f));
        for (auto tick = (viewStart / gridStep + 1) * gridStep; tick < viewStart + viewSpan; tick += gridStep)
            g.drawVerticalLine(juce::roundToInt(x(tick)), 0, static_cast<float>(getHeight()));

        const auto height = noteHeight(low, high, plot.getHeight());
        if (height >= 3)
            for (int pitch = low; pitch <= high; ++pitch)
                if (pitch % 12 == 0)
                {
                    g.setColour(ivory.withAlpha(0.21f));
                    const auto y = pitchY(pitch);
                    g.drawHorizontalLine(y + height, 0, static_cast<float>(getWidth()));
                    g.setFont(juce::FontOptions(10));
                    g.drawText("C" + juce::String(pitch / 12 - 1), 2, std::clamp(y - 4, 0, std::max(0, plot.getHeight() - 12)),
                               23, 12, juce::Justification::centredLeft);
                }

        g.setColour(charcoal);
        g.fillRect(velocity);
        for (std::size_t i = 0; i < owner.notes().size(); ++i)
        {
            const auto& note = static_cast<int>(i) == dragging ? draft : owner.notes()[i];
            if (note.end <= viewStart || note.start >= viewStart + viewSpan) continue;
            const auto bounds = noteBounds(note);
            const bool selected = static_cast<int>(i) == owner.selected;
            const auto colour = selected ? amber : teal.withAlpha(0.82f);
            g.setColour(colour);
            g.fillRect(bounds);
            const auto bar = velocityBounds(note);
            g.fillRect(bar);
            if (selected)
            {
                g.setColour(ivory);
                g.drawRect(bounds.expanded(1, 1), 1);
                g.drawRect(bar.expanded(1, 0), 1);
            }
        }
        g.setColour(ivory);
        g.setFont(juce::FontOptions(11));
        g.drawText("Velocity", velocity.reduced(4, 0), juce::Justification::topRight);

        if (position.mode != preview::Mode::stopped && position.tick >= viewStart
            && position.tick <= viewStart + viewSpan)
        {
            g.setColour(amber);
            g.drawVerticalLine(juce::roundToInt(x(position.tick)), 0, static_cast<float>(getHeight()));
        }
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (!event.mods.isLeftButtonDown()) return;
        const bool inVelocity = velocity.contains(event.getPosition());
        int hit = -1;
        for (int row = static_cast<int>(owner.notes().size()) - 1; row >= 0; --row)
        {
            const auto& note = owner.notes()[static_cast<std::size_t>(row)];
            const auto bounds = inVelocity ? velocityBounds(note).withY(velocity.getY()).withHeight(velocity.getHeight())
                                           : noteBounds(note);
            if (!bounds.expanded(inVelocity ? 3 : 0, 0).contains(event.position)) continue;
            hit = row;
            if (row == owner.selected) break;
        }
        owner.select(hit);
        if (hit < 0) return;
        dragging = hit;
        initial = draft = owner.notes()[static_cast<std::size_t>(hit)];
        action = inVelocity ? Action::velocity
            : event.position.x >= noteBounds(initial).getRight() - 5 && x(initial.end) <= getWidth()
                ? Action::resize : Action::move;
    }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (dragging < 0) return;
        const auto delta = event.getDistanceFromDragStartX() * double(viewSpan) / std::max(1, getWidth());
        const int dt = juce::roundToInt(std::clamp(delta, -double(owner.tickLimit), double(owner.tickLimit)));
        if (action == Action::velocity)
        {
            mouseDragVelocity(event.position.y);
        }
        else if (action == Action::resize)
            draft.end = std::clamp(initial.end + dt, initial.start + 1, owner.tickLimit);
        else
        {
            const int length = initial.end - initial.start;
            draft.start = std::clamp(initial.start + dt, 0, owner.tickLimit - length);
            draft.end = draft.start + length;
            const int dp = juce::roundToInt(event.getDistanceFromDragStartY() * (high - low + 1)
                                             / double(std::max(1, plot.getHeight())));
            draft.pitch = std::clamp(initial.pitch - dp, 0, 127);
        }
        repaint();
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        const int row = std::exchange(dragging, -1);
        if (row >= 0 && (event.mouseWasDraggedSinceMouseDown() || action == Action::velocity))
        {
            if (action == Action::velocity) mouseDragVelocity(event.position.y);
            owner.changeNote(row, draft);
        }
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent& event) override
    {
        if (!event.mods.isLeftButtonDown() || !plot.contains(event.getPosition()) || owner.selected >= 0) return;
        const int start = std::clamp(viewStart + juce::roundToInt(event.position.x * viewSpan
            / std::max(1, getWidth())), 0, owner.tickLimit - 1);
        const int pitch = std::clamp(high - (event.y / std::max(1, plot.getHeight() / (high - low + 1))), low, high);
        owner.addNote({start, std::min(owner.tickLimit, start + std::max(1, owner.quarter / 2)), pitch, 96});
    }

private:
    enum class Action { move, resize, velocity };

    float x(double tick) const
    {
        return static_cast<float>((tick - viewStart) * getWidth() / viewSpan);
    }

    int pitchY(int pitch) const
    {
        return (high - pitch) * plot.getHeight() / (high - low + 1);
    }

    juce::Rectangle<float> noteBounds(const Note& note) const
    {
        const float left = x(note.start);
        return {left, static_cast<float>(pitchY(note.pitch)), std::max(3.0f, x(note.end) - left),
                static_cast<float>(std::max(2, noteHeight(low, high, plot.getHeight()) - 1))};
    }

    juce::Rectangle<float> velocityBounds(const Note& note) const
    {
        const auto height = std::max(1.0f, (velocity.getHeight() - 2) * note.velocity / 127.0f);
        return {x(note.start), velocity.getBottom() - height, 3.0f, height};
    }

    void mouseDragVelocity(float y)
    {
        draft.velocity = std::clamp(juce::roundToInt((velocity.getBottom() - y) * 127.0
            / std::max(1, velocity.getHeight())), 1, 127);
    }

    MidiNoteEditor& owner;
    preview::Position position;
    juce::Rectangle<int> plot, velocity;
    int low = 60, high = 71, viewStart = 0, viewSpan = 1, dragging = -1;
    Note initial {}, draft {};
    Action action = Action::move;
};

void MidiNoteEditor::History::record(const Edit& edit)
{
    if (undo.size() == 8) undo.erase(undo.begin());
    undo.push_back(edit);
    redo.clear();
}

MidiNoteEditor::MidiNoteEditor() : roll(std::make_unique<Roll>(*this)), list("MIDI note list", this)
{
    name(*this, "MIDI note editor");
    name(list, "MIDI note list");
    list.setRowHeight(23);
    list.setColour(juce::ListBox::backgroundColourId, screen);
    heading.setFont(juce::FontOptions(16, juce::Font::bold));
    heading.setColour(juce::Label::textColourId, ivory);
    layer.addItem("Melody", 1);
    layer.addItem("Harmony", 2);
    name(layer, "Palette editing layer");
    layer.onChange = [this] { if (layerChanged) layerChanged(layer.getSelectedId() - 1); };

    auto button = [this](juce::TextButton& b, const char* text, const char* accessible, std::function<void()> action)
    {
        b.setButtonText(text);
        name(b, accessible);
        b.onClick = std::move(action);
        addAndMakeVisible(b);
    };
    button(add, "Add note", "Add MIDI note", [this]
    {
        Note note {0, std::max(1, quarter / 2), 60, 96};
        if (selected >= 0)
        {
            const auto& previous = notes()[static_cast<std::size_t>(selected)];
            note.start = std::min(tickLimit - 1, previous.end);
            note.end = std::min(tickLimit, note.start + std::max(1, quarter / 2));
            note.pitch = previous.pitch;
            note.velocity = previous.velocity;
        }
        addNote(note);
    });
    button(remove, "Delete", "Delete selected MIDI note", [this]
    {
        if (selected < 0) return;
        auto next = std::make_shared<std::vector<Note>>(notes());
        next->erase(next->begin() + selected);
        apply(next, std::min(selected, static_cast<int>(next->size()) - 1));
    });
    button(undo, "Undo", "Undo MIDI edit", [this]
    {
        if (history == nullptr || history->undo.empty()) return;
        history->redo.push_back(edit);
        edit = history->undo.back();
        history->undo.pop_back();
        refresh();
        save(edit);
    });
    button(redo, "Redo", "Redo MIDI edit", [this]
    {
        if (history == nullptr || history->redo.empty()) return;
        history->undo.push_back(edit);
        edit = history->redo.back();
        history->redo.pop_back();
        refresh();
        save(edit);
    });
    button(reset, "Reset", "Reset to generated MIDI notes", [this] { apply({}, selected); });
    button(closeButton, "Close", "Close MIDI note editor", [this] { if (closed) closed(); });

    name(zoom, "Piano roll time zoom");
    for (std::size_t i = 0; i < zoomFactors.size(); ++i)
        zoom.addItem("Zoom " + juce::String(zoomFactors[i]) + "×", static_cast<int>(i) + 1);
    zoom.setSelectedId(1, juce::dontSendNotification);
    zoom.onChange = [this] { setView(); };
    scroll.setSliderStyle(juce::Slider::LinearHorizontal);
    scroll.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    name(scroll, "Piano roll timeline scroll");
    scroll.onValueChange = [this] { setView(); };

    constexpr std::array columnNames {"Pitch", "Start (ticks)", "Length (ticks)", "Velocity"};
    for (std::size_t i = 0; i < fields.size(); ++i)
    {
        auto& column = columns[i];
        column.setText(columnNames[i], juce::dontSendNotification);
        column.setColour(juce::Label::textColourId, ivory);
        column.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(column);
        auto& field = fields[i];
        name(field, accessibleNames[i]);
        field.setInputRestrictions(9, "0123456789");
        field.setSelectAllWhenFocused(true);
        field.onReturnKey = [this, i] { commitField(i); };
        field.onFocusLost = [this, i] { commitField(i); };
        field.onEscapeKey = [this] { syncSelection(); };
        auto& label = fieldLabels[i];
        label.setText(fieldNames[i], juce::dontSendNotification);
        label.setColour(juce::Label::textColourId, ivory);
        addAndMakeVisible(field);
        addAndMakeVisible(label);
    }
    for (auto* item : std::array<juce::Component*, 6>{&heading, &list, &layer, &zoom, &scroll, roll.get()})
        addAndMakeVisible(*item);
}

MidiNoteEditor::~MidiNoteEditor() { list.setModel(nullptr); }

const std::vector<MidiNoteEditor::Note>& MidiNoteEditor::notes() const { return edit ? *edit : original; }

void MidiNoteEditor::open(const juce::String& title, std::vector<Note> generated, Edit edited, History& nextHistory,
                          int resolution, int endTick, int limit, std::function<void(Edit)> commit)
{
    const bool sameLane = history == &nextHistory && heading.getText() == title;
    name(heading, title);
    heading.setText(title, juce::dontSendNotification);
    original = std::move(generated);
    edit = std::move(edited);
    quarter = resolution;
    tickLimit = limit;
    history = &nextHistory;
    save = std::move(commit);
    if (!sameLane)
    {
        selected = -1;
        zoom.setSelectedId(1, juce::dontSendNotification);
    }
    setTimelineEnd(endTick);
    refresh();
    setVisible(true);
}

void MidiNoteEditor::close()
{
    history = nullptr;
    selected = -1;
    setVisible(false);
    save = {};
    original.clear();
    edit.reset();
}

void MidiNoteEditor::setHasLayers(bool enabled, int index)
{
    layer.setVisible(enabled);
    layer.setSelectedId(index + 1, juce::dontSendNotification);
    resized();
}

void MidiNoteEditor::setTimelineEnd(int endTick)
{
    timelineEnd = std::clamp(endTick, 1, tickLimit);
    setView();
}

void MidiNoteEditor::setView()
{
    const int factor = zoomFactors[static_cast<std::size_t>(std::max(0, zoom.getSelectedId() - 1))];
    const int span = std::max(1, timelineEnd / factor);
    const int maxStart = timelineEnd - span;
    const auto start = std::clamp(juce::roundToInt(scroll.getValue()), 0, maxStart);
    scroll.setRange(0, std::max(1, maxStart), 1);
    scroll.setValue(start, juce::dontSendNotification);
    scroll.setEnabled(maxStart > 0);
    roll->setView(start, span);
}

void MidiNoteEditor::setPosition(preview::Position position) { roll->setPosition(position); }

void MidiNoteEditor::apply(Edit next, int row)
{
    if (!history || edit == next) return;
    history->record(edit);
    edit = std::move(next);
    selected = row;
    refresh();
    save(edit);
}

void MidiNoteEditor::changeNote(int row, Note note)
{
    if (!history || row < 0 || row >= getNumRows()) return;
    const auto& old = notes()[static_cast<std::size_t>(row)];
    if (old.start == note.start && old.end == note.end && old.pitch == note.pitch && old.velocity == note.velocity)
        return;
    auto next = std::make_shared<std::vector<Note>>(notes());
    (*next)[static_cast<std::size_t>(row)] = note;
    apply(next, row);
}

void MidiNoteEditor::addNote(Note note)
{
    if (!history || notes().size() >= khord::maxEditedNotes) return;
    auto next = std::make_shared<std::vector<Note>>(notes());
    next->push_back(note);
    apply(next, static_cast<int>(next->size()) - 1);
}

void MidiNoteEditor::commitField(std::size_t field)
{
    if (!history || selected < 0 || selected >= getNumRows()) return;
    const auto text = fields[field].getText();
    if (text.isEmpty()) { syncSelection(); return; }
    const int value = text.getIntValue();
    auto note = notes()[static_cast<std::size_t>(selected)];
    switch (field)
    {
        case 0: note.pitch = std::clamp(value, 0, 127); break;
        case 1:
        {
            const int length = note.end - note.start;
            note.start = std::clamp(value, 0, tickLimit - length);
            note.end = note.start + length;
            break;
        }
        case 2: note.end = note.start + std::clamp(value, 1, tickLimit - note.start); break;
        case 3: note.velocity = std::clamp(value, 1, 127); break;
    }
    changeNote(selected, note);
    syncSelection();
}

void MidiNoteEditor::select(int row)
{
    const juce::ScopedValueSetter<bool> guard(changingSelection, true);
    selected = row;
    if (selected >= 0) list.selectRow(selected);
    else list.deselectAllRows();
    syncSelection();
    roll->repaint();
}

void MidiNoteEditor::selectedRowsChanged(int row)
{
    if (changingSelection) return;
    selected = row;
    syncSelection();
    roll->repaint();
}

void MidiNoteEditor::syncSelection()
{
    const bool enabled = selected >= 0 && selected < getNumRows();
    remove.setEnabled(enabled);
    std::array<int, 4> values {};
    if (enabled)
    {
        const auto& note = notes()[static_cast<std::size_t>(selected)];
        values = {note.pitch, note.start, note.end - note.start, note.velocity};
    }
    for (std::size_t i = 0; i < fields.size(); ++i)
    {
        fields[i].setEnabled(enabled);
        const auto text = enabled ? juce::String(values[i]) : juce::String{};
        if (fields[i].getText() != text) fields[i].setText(text, false);
    }
}

void MidiNoteEditor::refresh()
{
    const auto row = selected < getNumRows() ? selected : getNumRows() - 1;
    {
        const juce::ScopedValueSetter<bool> guard(changingSelection, true);
        list.updateContent();
    }
    select(row);
    list.repaint();
    roll->fitPitch();
    reset.setEnabled(edit != nullptr);
    undo.setEnabled(history && !history->undo.empty());
    redo.setEnabled(history && !history->redo.empty());
    add.setEnabled(notes().size() < khord::maxEditedNotes);
}

int MidiNoteEditor::getNumRows() { return static_cast<int>(notes().size()); }

juce::String MidiNoteEditor::getNameForRow(int row)
{
    if (row < 0 || row >= getNumRows()) return {};
    const auto& note = notes()[static_cast<std::size_t>(row)];
    return "Pitch " + juce::String(note.pitch) + ", start " + juce::String(note.start)
        + ", length " + juce::String(note.end - note.start) + ", velocity " + juce::String(note.velocity);
}

void MidiNoteEditor::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool isSelected)
{
    if (row >= getNumRows()) return;
    if (isSelected)
    {
        g.fillAll(amber.withAlpha(0.18f));
        g.setColour(amber);
        g.drawRect(0, 0, width, height);
    }
    else if (row % 2) g.fillAll(charcoal);
    const auto& note = notes()[static_cast<std::size_t>(row)];
    g.setColour(ivory);
    g.setFont(juce::FontOptions(13));
    const std::array values {note.pitch, note.start, note.end - note.start, note.velocity};
    auto area = juce::Rectangle<int>(2, 0, width - 4, height);
    for (const auto value : values)
        g.drawText(juce::String(value), area.removeFromLeft(width / 4), juce::Justification::centred);
}

void MidiNoteEditor::paint(juce::Graphics& g)
{
    g.setColour(charcoal);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 5);
}

void MidiNoteEditor::resized()
{
    auto area = getLocalBounds().reduced(8);
    auto toolbar = area.removeFromTop(30).withTrimmedBottom(4);
    closeButton.setBounds(toolbar.removeFromRight(54));
    reset.setBounds(toolbar.removeFromRight(56).withTrimmedRight(4));
    redo.setBounds(toolbar.removeFromRight(55).withTrimmedRight(4));
    undo.setBounds(toolbar.removeFromRight(55).withTrimmedRight(4));
    remove.setBounds(toolbar.removeFromRight(62).withTrimmedRight(4));
    add.setBounds(toolbar.removeFromRight(74).withTrimmedRight(4));
    if (layer.isVisible()) layer.setBounds(toolbar.removeFromRight(105).withTrimmedRight(6));
    heading.setBounds(toolbar);
    auto right = area.removeFromRight(std::max(290, area.getWidth() * 45 / 100));
    auto columnBounds = right.removeFromTop(21).withTrimmedRight(12);
    for (std::size_t i = 0; i < columns.size(); ++i)
        columns[i].setBounds(columnBounds.removeFromLeft(columnBounds.getWidth() / static_cast<int>(columns.size() - i)));
    auto values = right.removeFromBottom(43);
    for (std::size_t i = 0; i < fields.size(); ++i)
    {
        auto cell = values.removeFromLeft(values.getWidth() / static_cast<int>(fields.size() - i)).reduced(3, 0);
        fieldLabels[i].setBounds(cell.removeFromTop(18));
        fields[i].setBounds(cell);
    }
    list.setBounds(right.withTrimmedBottom(2));
    area.removeFromRight(8);
    auto time = area.removeFromBottom(24);
    zoom.setBounds(time.removeFromLeft(106).withTrimmedRight(6));
    scroll.setBounds(time);
    roll->setBounds(area.withTrimmedBottom(4));
}

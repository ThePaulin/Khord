#include "MidiNoteEditor.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
namespace preview = khord::preview;
const juce::Colour ivory(0xffe6d9bd), charcoal(0xff292a2b), screen(0xff202223);
const juce::Colour amber(0xffffb340), teal(0xff49c5b1);
constexpr std::array<const char*, 4> fieldNames {"Pitch", "Start (ticks)", "Length (ticks)", "Velocity"};
constexpr std::array<const char*, 4> accessibleNames {"Note pitch", "Note start tick", "Note length ticks", "Note velocity"};
constexpr std::array zoomFactors {1, 2, 4, 8, 16, 32, 64};

void name(juce::Component& component, const juce::String& title)
{
    component.setName(title);
    component.setTitle(title);
}

bool blackKey(int pitch)
{
    return (0x54a & (1 << (pitch % 12))) != 0;
}
}

class MidiNoteEditor::Roll final : public juce::Component
{
public:
    explicit Roll(MidiNoteEditor& editor) : owner(editor)
    {
        name(*this, "Piano roll and velocity lane");
        setWantsKeyboardFocus(true);
        setDescription("Drag a note to move it. Drag its right edge to resize. Double-click empty space to add a note. Click or drag in the ruler to move the preview playhead.");
    }

    void setView(int start, int span)
    {
        viewStart = start;
        viewSpan = span;
        repaint();
    }

    void setMeters(std::vector<preview::Plan::Meter> next) { meters = std::move(next); repaint(); }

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
        auto area = getLocalBounds();
        keys = area.removeFromLeft(55);
        ruler = area.removeFromTop(28);
        keys.removeFromTop(28);
        velocity = area.removeFromBottom(39).withTrimmedTop(4);
        plot = area;
        keys = keys.withHeight(plot.getHeight());
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(screen);
        g.setColour(charcoal);
        g.fillRect(ruler);
        g.fillRect(velocity);
        for (int pitch = low; pitch <= high; ++pitch)
        {
            const auto y = pitchY(pitch);
            const auto height = pitchY(pitch - 1) - y;
            if (height == 0) continue;
            const bool black = blackKey(pitch);
            g.setColour(ivory.withAlpha(black ? 0.025f : 0.065f));
            g.fillRect(plot.getX(), y, plot.getWidth(), height - 1);
            g.setColour(black ? screen.brighter(0.09f) : ivory);
            const int keyWidth = black ? keys.getWidth() * 2 / 3 : keys.getWidth();
            g.fillRect(keys.getX(), y, keyWidth - 1, height - 1);
        }
        g.setFont(juce::FontOptions(10));
        for (int pitch = high - high % 12; pitch >= low; pitch -= 12)
        {
            const int y = std::clamp(pitchY(pitch) - 2, keys.getY(), std::max(keys.getY(), keys.getBottom() - 11));
            const auto octave = juce::Rectangle<int>(keys.getRight() - 19, y, 18, 11);
            g.setColour(charcoal);
            g.fillRect(octave);
            g.setColour(ivory);
            g.drawText("C" + juce::String(pitch / 12 - 1), octave, juce::Justification::centred);
        }
        paintRuler(g);

        {
            const juce::Graphics::ScopedSaveState clipped(g);
            g.reduceClipRegion(plot.getUnion(velocity));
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
                    if (bounds.getWidth() >= 8) g.fillRect(bounds.withX(bounds.getRight() - 3).withWidth(3));
                    g.drawRect(bar.expanded(1, 0), 1);
                }
            }
        }
        g.setColour(ivory);
        g.setFont(juce::FontOptions(11));
        g.drawText("Velocity", keys.withY(velocity.getY()).withHeight(velocity.getHeight()),
                   juce::Justification::centred);
        const double tick = seeking ? seekTick : position.tick;
        if (tick >= viewStart && tick <= viewStart + viewSpan)
        {
            const auto px = std::clamp(juce::roundToInt(x(tick)), plot.getX(), std::max(plot.getX(), plot.getRight() - 1));
            g.setColour(amber);
            g.drawVerticalLine(px, static_cast<float>(ruler.getBottom() - 8), static_cast<float>(velocity.getBottom()));
            juce::Path handle;
            handle.addTriangle(float(px - 5), float(ruler.getBottom() - 9), float(px + 5),
                               float(ruler.getBottom() - 9), float(px), float(ruler.getBottom() - 2));
            g.fillPath(handle);
        }
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (!event.mods.isLeftButtonDown()) return;
        if (ruler.contains(event.getPosition()) && owner.seek)
        {
            seeking = true;
            seekTick = tickAt(event.position.x);
            owner.seek(seekTick, false);
            repaint();
            return;
        }
        const bool inVelocity = velocity.contains(event.getPosition());
        if (!inVelocity && !plot.contains(event.getPosition())) return;
        if (isShowing()) grabKeyboardFocus();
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
        const auto bounds = noteBounds(initial);
        action = inVelocity ? Action::velocity
            : bounds.getWidth() >= 8 && event.position.x >= bounds.getRight() - 5 && x(initial.end) <= plot.getRight()
                ? Action::resize : Action::move;
    }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (seeking)
        {
            seekTick = tickAt(event.position.x);
            repaint();
            return;
        }
        if (dragging < 0) return;
        const auto delta = event.getDistanceFromDragStartX() * double(viewSpan) / std::max(1, plot.getWidth());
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
        if (std::exchange(seeking, false))
        {
            position.tick = seekTick = tickAt(event.position.x);
            if (owner.seek) owner.seek(seekTick, true);
            repaint();
            return;
        }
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
        const int start = std::min(owner.tickLimit - 1, tickAt(event.position.x));
        const int pitch = high - std::min(high - low,
            (event.y - plot.getY()) * (high - low + 1) / std::max(1, plot.getHeight()));
        owner.addNote({start, std::min(owner.tickLimit, start + std::max(1, owner.quarter / 2)), pitch, 96});
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
        {
            if (owner.remove.isEnabled()) owner.remove.onClick();
            return true;
        }
        if (key != juce::KeyPress::leftKey && key != juce::KeyPress::rightKey) return false;
        if (!owner.notes().empty())
        {
            const int direction = key == juce::KeyPress::rightKey ? 1 : -1;
            owner.select(std::clamp(owner.selected + direction, 0, static_cast<int>(owner.notes().size()) - 1));
        }
        return true;
    }

private:
    void paintRuler(juce::Graphics& g) const
    {
        const double viewEnd = double(viewStart) + viewSpan;
        for (std::size_t i = 0; i < meters.size(); ++i)
        {
            const auto& meter = meters[i];
            const double segmentEnd = i + 1 < meters.size() ? meters[i + 1].tick : viewEnd + 1;
            if (segmentEnd <= viewStart || meter.tick > viewEnd) continue;
            const double beatWidth = meter.beatTicks * plot.getWidth() / viewSpan;
            const int barsPerLabel = std::max(1, static_cast<int>(std::ceil(37.0 / std::max(0.0001, beatWidth * meter.beats))));
            const bool showBeats = beatWidth >= 18;
            const auto step = showBeats ? 1 : static_cast<std::int64_t>(meter.beats) * barsPerLabel;
            const auto first = static_cast<std::int64_t>(std::ceil(std::max(0.0, (viewStart - meter.tick) / meter.beatTicks) / step)) * step;
            for (auto beat = first; ; beat += step)
            {
                const double tick = meter.tick + beat * meter.beatTicks;
                if (tick > viewEnd || tick >= segmentEnd) break;
                const bool bar = beat % meter.beats == 0;
                const auto px = juce::roundToInt(x(tick));
                g.setColour(ivory.withAlpha(bar ? 0.27f : 0.12f));
                g.drawVerticalLine(px, static_cast<float>(ruler.getY() + (bar ? 0 : 16)), static_cast<float>(velocity.getBottom()));
                if (px + 15 >= ruler.getRight()) continue;
                g.setColour(ivory.withAlpha(bar ? 1.0f : 0.7f));
                g.setFont(juce::FontOptions(bar ? 12.0f : 10.0f));
                const auto label = bar ? juce::String(static_cast<juce::int64>(meter.bar + beat / meter.beats))
                                       : juce::String(1 + static_cast<int>(beat % meter.beats));
                g.drawText(label, px + 3, ruler.getY() + (bar ? 0 : 13),
                           std::min(48, ruler.getRight() - px - 3), 13, juce::Justification::centredLeft);
            }
        }
    }

    int tickAt(float px) const
    {
        const double proportion = std::clamp<double>((px - plot.getX()) / std::max(1, plot.getWidth()), 0, 1);
        return viewStart + juce::roundToInt(viewSpan * proportion);
    }

    enum class Action { move, resize, velocity };

    float x(double tick) const
    {
        return static_cast<float>(plot.getX() + (tick - viewStart) * plot.getWidth() / viewSpan);
    }

    int pitchY(int pitch) const
    {
        return plot.getY() + (high - pitch) * plot.getHeight() / (high - low + 1);
    }

    juce::Rectangle<float> noteBounds(const Note& note) const
    {
        const float left = x(note.start);
        return {left, static_cast<float>(pitchY(note.pitch)), std::max(3.0f, x(note.end) - left),
                static_cast<float>(std::max(2, pitchY(note.pitch - 1) - pitchY(note.pitch) - 1))};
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
    std::vector<preview::Plan::Meter> meters {{0, 480, 1, 4}};
    juce::Rectangle<int> keys, ruler, plot, velocity;
    bool seeking = false;
    int seekTick = 0;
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

MidiNoteEditor::MidiNoteEditor() : roll(std::make_unique<Roll>(*this))
{
    name(*this, "MIDI note editor");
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
        if (validateNote && !original.empty()) note.pitch = original.front().pitch;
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
        zoom.addItem("Zoom " + juce::String(zoomFactors[i]) + juce::String::fromUTF8(u8"\u00D7"),
                     static_cast<int>(i) + 1);
    zoom.setSelectedId(1, juce::dontSendNotification);
    zoom.onChange = [this] { setView(); };
    scroll.setSliderStyle(juce::Slider::LinearHorizontal);
    scroll.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    name(scroll, "Piano roll timeline scroll");
    scroll.onValueChange = [this] { setView(); };

    for (std::size_t i = 0; i < fields.size(); ++i)
    {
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
    for (auto* item : std::array<juce::Component*, 5>{&heading, &layer, &zoom, &scroll, roll.get()})
        addAndMakeVisible(*item);
}

MidiNoteEditor::~MidiNoteEditor() = default;

const std::vector<MidiNoteEditor::Note>& MidiNoteEditor::notes() const { return edit ? *edit : original; }

void MidiNoteEditor::open(const juce::String& title, std::vector<Note> generated, Edit edited, History& nextHistory,
                          int resolution, int endTick, int limit, std::function<void(Edit)> commit,
                          std::function<bool(const Note&, const std::vector<Note>&, int)> canPlace)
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
    validateNote = std::move(canPlace);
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
    validateNote = {};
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

void MidiNoteEditor::setMeters(std::vector<preview::Plan::Meter> meters) { roll->setMeters(std::move(meters)); }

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
    if (!history || row < 0 || row >= static_cast<int>(notes().size())) return;
    const auto& old = notes()[static_cast<std::size_t>(row)];
    if (old.start == note.start && old.end == note.end && old.pitch == note.pitch && old.velocity == note.velocity)
        return;
    if (validateNote && !validateNote(note, notes(), row)) return;
    auto next = std::make_shared<std::vector<Note>>(notes());
    (*next)[static_cast<std::size_t>(row)] = note;
    apply(next, row);
}

void MidiNoteEditor::addNote(Note note)
{
    if (!history || notes().size() >= khord::maxEditedNotes) return;
    if (validateNote && !validateNote(note, notes(), -1)) return;
    auto next = std::make_shared<std::vector<Note>>(notes());
    next->push_back(note);
    apply(next, static_cast<int>(next->size()) - 1);
}

void MidiNoteEditor::commitField(std::size_t field)
{
    if (!history || selected < 0 || selected >= static_cast<int>(notes().size())) return;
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
    selected = row;
    syncSelection();
    roll->repaint();
}

void MidiNoteEditor::syncSelection()
{
    const bool enabled = selected >= 0 && selected < static_cast<int>(notes().size());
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
    const auto row = selected < static_cast<int>(notes().size()) ? selected : static_cast<int>(notes().size()) - 1;
    select(row);
    roll->fitPitch();
    reset.setEnabled(edit != nullptr);
    undo.setEnabled(history && !history->undo.empty());
    redo.setEnabled(history && !history->redo.empty());
    add.setEnabled(notes().size() < khord::maxEditedNotes);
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
    auto values = area.removeFromTop(29).withTrimmedBottom(4);
    constexpr std::array widths {43, 68, 75, 58};
    for (std::size_t i = 0; i < fields.size(); ++i)
    {
        auto cell = values.removeFromLeft(std::min(152, values.getWidth() / static_cast<int>(fields.size() - i)));
        fieldLabels[i].setBounds(cell.removeFromLeft(widths[i]));
        fields[i].setBounds(cell.withTrimmedRight(8));
    }
    auto time = area.removeFromBottom(24);
    zoom.setBounds(time.removeFromLeft(106).withTrimmedRight(6));
    scroll.setBounds(time);
    roll->setBounds(area.withTrimmedBottom(4));
}

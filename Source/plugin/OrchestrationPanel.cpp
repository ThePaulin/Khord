#include "OrchestrationPanel.h"
#include "PerformanceProcessor.h"
#include "engine/MoodPlanner.h"

#include <algorithm>

namespace
{
namespace preview = khord::preview;
namespace orch = khord::orchestration;
const juce::Colour ivory(0xffe6d9bd), charcoal(0xff292a2b), amber(0xffffb340), teal(0xff49c5b1);
const juce::Colour violet(0xffbba0e8), blue(0xff9bc6fb), orange(0xffe77735);
constexpr int rowHeight = 40;

void label(juce::Label& item, const juce::String& text, float size = 14, bool bold = false)
{
    item.setText(text, juce::dontSendNotification);
    item.setFont(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
    item.setColour(juce::Label::textColourId, ivory);
    item.setBorderSize({0, 0, 0, 0});
    item.setMinimumHorizontalScale(1);
}

void identify(juce::Component& component, const juce::String& name, const juce::String& description)
{
    component.setName(name);
    component.setTitle(name);
    component.setDescription(description);
    if (auto* tooltip = dynamic_cast<juce::SettableTooltipClient*>(&component))
        tooltip->setTooltip(description);
}

void button(juce::TextButton& item, const char* name, const char* description, std::function<void()> action)
{
    item.setButtonText(name);
    identify(item, name, description);
    item.onClick = std::move(action);
}

bool midiExtension(const juce::File& file)
{
    return file.hasFileExtension(".mid;.midi");
}
}

class khord::orchestration::DragExports
{
public:
    DragExports() : directory(juce::File::createTempFile("khord-midi-drag")) {}
    ~DragExports() { directory.deleteRecursively(); }

    const juce::File directory;
};

void OrchestrationPanel::DragButton::mouseDown(const juce::MouseEvent& event)
{
    dragStarted = false;
    juce::TextButton::mouseDown(event);
}

void OrchestrationPanel::DragButton::mouseDrag(const juce::MouseEvent& event)
{
    juce::TextButton::mouseDrag(event);
    if (dragStarted || !isEnabled() || !event.mods.isLeftButtonDown() || !event.mouseWasDraggedSinceMouseDown())
        return;
    dragStarted = true;
    startDrag(*this);
}

class OrchestrationPanel::PartRow final : public juce::Component
{
public:
    PartRow(orch::Part& p, int quarter, std::function<void()> exportPart,
            std::function<void(juce::Component&)> dragPart, std::function<void()> soloPart,
            std::function<void(int)> changeChannel, std::function<void()> changeInstrument,
            std::function<void()> selectPart)
        : part(p), roll(p, quarter), select(std::move(selectPart))
    {
        const bool numbered = part.player > 0 && part.instrument > 4 && part.voice != orch::Voice::counter;
        if (part.player > 0)
            instrument.addItem(numbered ? orch::partName(part) : orch::instruments[part.instrument].name,
                               static_cast<int>(part.instrument) + 1);
        else
        {
            int id = 1;
            for (const auto& option : orch::instruments) instrument.addItem(option.name, id++);
        }
        instrument.setSelectedId(static_cast<int>(part.instrument) + 1, juce::dontSendNotification);
        instrument.setEnabled(part.player == 0);
        instrument.onChange = [this, changeInstrument]
        {
            const int selected = instrument.getSelectedId();
            if (selected > 0) part.instrument = static_cast<std::size_t>(selected - 1);
            updatePart();
            roll.repaint();
            changeInstrument();
        };
        button(role, numbered ? "Edit notes" : orch::roleName(part), "Open this part in the MIDI note editor.", select);
        button(save, "Export", "Export this part as a MIDI file.", std::move(exportPart));
        drag.setButtonText("Drag MIDI");
        drag.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        drag.startDrag = std::move(dragPart);
        button(solo, "Solo", "Preview only this part on the score timeline.", std::move(soloPart));
        const juce::String roleLabel = orch::roleName(part);
        PreviewControls::fillChannels(channel, (part.player > 0 ? orch::partName(part) : roleLabel) + " preview MIDI channel");
        channel.onChange = [this, changeChannel] { changeChannel(channel.getSelectedId()); };
        updatePart();
        addAndMakeVisible(solo);
        addAndMakeVisible(channel);
        addAndMakeVisible(instrument);
        addAndMakeVisible(role);
        addAndMakeVisible(roll);
        addAndMakeVisible(save);
        addAndMakeVisible(drag);
    }

    juce::Rectangle<int> channelBounds() const { return channel.getBounds().translated(getX(), getY()); }

    void setRouting(int midiChannel)
    {
        channel.setSelectedId(midiChannel, juce::dontSendNotification);
    }

    void setPosition(preview::Position next, bool soloed)
    {
        if (position.tick == next.tick && position.mode == next.mode && isSolo == soloed) return;
        position = next;
        isSolo = soloed;
        solo.setButtonText(isSolo ? "Solo on" : "Solo");
        repaint(roll.getBounds());
    }

    void setNotes(std::vector<orch::Note> notes, int end)
    {
        roll.notes = std::move(notes);
        roll.endTick = end;
        roll.repaint();
    }

    void setSelected(bool active)
    {
        selected = active;
        role.setToggleState(active, juce::dontSendNotification);
        repaint();
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        if (event.mods.isLeftButtonDown() && !event.mouseWasDraggedSinceMouseDown()) select();
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        if (selected)
        {
            g.setColour(ivory);
            g.drawRoundedRectangle(getLocalBounds().reduced(0, 2).toFloat(), 4, 1.5f);
        }
        if (position.mode == preview::Mode::stopped) return;
        const auto area = roll.getBounds();
        const auto x = juce::roundToInt(area.getX() + 2 + (area.getWidth() - 4)
            * std::clamp(position.tick / roll.endTick, 0.0, 1.0));
        g.setColour(amber);
        g.drawVerticalLine(x, static_cast<float>(area.getY()), static_cast<float>(area.getBottom()));
    }

    void resized() override
    {
        auto row = getLocalBounds().reduced(0, 5);
        instrument.setBounds(row.removeFromLeft(109).withTrimmedRight(8));
        role.setBounds(row.removeFromLeft(112).withTrimmedRight(6));
        drag.setBounds(row.removeFromRight(80).withTrimmedLeft(7));
        save.setBounds(row.removeFromRight(65).withTrimmedLeft(7));
        solo.setBounds(row.removeFromRight(62).withTrimmedLeft(6));
        channel.setBounds(row.removeFromRight(59).withTrimmedLeft(6));
        roll.setBounds(row);
    }

private:
    class Roll final : public juce::Component
    {
    public:
        Roll(const orch::Part& p, int beat) : part(p), ticksPerQuarter(beat)
        {
            setAccessible(false);
            setInterceptsMouseClicks(false, false);
            setBufferedToImage(true);
        }

        void paint(juce::Graphics& g) override
        {
            const auto area = getLocalBounds().toFloat();
            g.setColour(charcoal.darker(0.32f));
            g.fillRoundedRectangle(area, 3);
            const float scale = (area.getWidth() - 4) / static_cast<float>(endTick);
            const int grid = ticksPerQuarter * std::max(1, endTick / (ticksPerQuarter * 20));
            g.setColour(ivory.withAlpha(0.15f));
            for (int tick = grid; tick < endTick; tick += grid)
                g.drawVerticalLine(juce::roundToInt(2 + tick * scale), 2, area.getHeight() - 2);
            const auto colour = part.voice == orch::Voice::counter ? orange : part.doubling ? violet
                : part.voice == orch::Voice::bass ? blue : teal;
            g.setColour(colour);
            for (const auto& note : notes)
            {
                const float y = 2 + (area.getHeight() - 6) * static_cast<float>(127 - note.pitch) / 127;
                g.fillRect(2 + note.start * scale, y, std::max(1.0f, (note.end - note.start) * scale), 2.0f);
            }
        }

        const orch::Part& part;
        int endTick = 1, ticksPerQuarter;
        std::vector<orch::Note> notes;
    };

    void updatePart()
    {
        const juce::String name = orch::instruments[part.instrument].name;
        const auto editName = part.player > 0 ? orch::partName(part) : name + " " + orch::roleName(part);
        const auto controlName = part.player > 0 ? editName : name;
        const juce::String detail = (part.player > 0 ? editName : juce::String(orch::roleName(part))) + ", "
            + juce::String(static_cast<int>(part.notes.size())) + " notes";
        identify(instrument, controlName + " instrument", detail);
        identify(save, "Export " + controlName, "Export " + detail + " as a MIDI file.");
        identify(drag, "Drag MIDI for " + controlName, "Drag " + detail + " into your DAW as a MIDI file.");
        identify(solo, "Solo " + detail, "Preview only this part.");
        identify(role, "Edit " + editName, "Open " + detail + " in the MIDI note editor.");
    }

    orch::Part& part;
    Roll roll;
    juce::ComboBox instrument, channel;
    preview::Position position;
    bool isSolo = false, selected = false;
    juce::TextButton role, save, solo;
    std::function<void()> select;
    DragButton drag;
};

class OrchestrationPanel::ChordPlanEditor final : public juce::Component
{
public:
    explicit ChordPlanEditor(OrchestrationPanel& owner) : panel(owner)
    {
        setName("Chord plan editor");
        label(heading, "Chord plan", 21, true);
        label(instructions, "One chord per line. Try Cm 2, F#dim7 1.5, rest 1 or a scale degree.", 14);
        label(keyAndScale, {}, 14);
        label(tempoLabel, "Tempo (BPM)", 14);
        label(pedalLabel, "Bass pedal", 14);
        label(message, {}, 14);
        message.setColour(juce::Label::textColourId, amber);
        rows.setMultiLine(true);
        rows.setReturnKeyStartsNewLine(true);
        rows.setInputRestrictions(4096);
        rows.setFont(juce::FontOptions(16));
        rows.setColour(juce::TextEditor::backgroundColourId, charcoal.darker(0.28f));
        rows.setColour(juce::TextEditor::textColourId, ivory);
        identify(rows, "Chord plan rows", "Enter chord symbols, scale degrees or rests. Add a length in beats after each entry.");
        identify(tempo, "Chord plan tempo", "Tempo in beats per minute, between 20 and 300.");
        tempo.setInputRestrictions(3, "0123456789");
        identify(pedal, "Chord plan pedal", "Hold one bass pitch across the plan, including rests.");
        pedal.addItem("Off", 1);
        for (int note = 24; note <= 47; ++note)
            pedal.addItem(juce::String(khord::pitchNames[static_cast<std::size_t>(note % 12)])
                          + juce::String(note / 12 - 1), note - 22);

        rows.setText(panel.session.chordPlanRows, false);
        tempo.setText(panel.session.chordPlanBpm, false);
        pedal.setSelectedId(panel.session.chordPlanPedal < 0 ? 1 : panel.session.chordPlanPedal - 22,
                            juce::dontSendNotification);
        rows.onTextChange = [this] { panel.session.chordPlanRows = rows.getText(); };
        tempo.onTextChange = [this] { panel.session.chordPlanBpm = tempo.getText(); };
        pedal.onChange = [this] { panel.session.chordPlanPedal = pedalPitch(); };

        button(cancel, "Close plan", "Close the plan and keep the draft.", [this] { setVisible(false); });
        button(apply, "Use as source", "Replace the orchestration source with this plan.", [this] { submit(false); });
        button(save, "Save plan MIDI", "Save the chords and an optional sustained pedal as separate MIDI tracks.",
               [this] { submit(true); });
        apply.setColour(juce::TextButton::buttonColourId, teal.darker(0.56f));

        for (auto* item : std::array<juce::Component*, 12>{&heading, &instructions, &keyAndScale, &tempoLabel,
                 &pedalLabel, &message, &rows, &tempo, &pedal, &cancel, &apply, &save})
            addAndMakeVisible(*item);
    }

    void show()
    {
        const auto harmony = panel.processor.readSettings().harmony;
        const auto key = juce::String(khord::pitchNames[static_cast<std::size_t>(harmony.tonic)]);
        const auto scale = juce::String(khord::scaleNames[static_cast<std::size_t>(harmony.scale)]);
        const int degrees = static_cast<int>(khord::scaleIntervals(harmony.scale).size);
        keyAndScale.setText("Degrees 1 to " + juce::String(degrees) + " use " + key + " " + scale
                            + " triads. Default length is 4 beats.", juce::dontSendNotification);
        message.setText({}, juce::dontSendNotification);
        setVisible(true);
        toFront(false);
        if (isShowing()) rows.grabKeyboardFocus();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(16);
        auto title = area.removeFromTop(29);
        cancel.setBounds(title.removeFromRight(94));
        heading.setBounds(title);
        instructions.setBounds(area.removeFromTop(23));
        keyAndScale.setBounds(area.removeFromTop(22));
        area.removeFromTop(8);
        auto options = area.removeFromTop(27);
        tempoLabel.setBounds(options.removeFromLeft(92));
        tempo.setBounds(options.removeFromLeft(60));
        options.removeFromLeft(18);
        pedalLabel.setBounds(options.removeFromLeft(76));
        pedal.setBounds(options.removeFromLeft(104));
        area.removeFromTop(8);
        auto actions = area.removeFromBottom(30);
        apply.setBounds(actions.removeFromRight(126));
        actions.removeFromRight(8);
        save.setBounds(actions.removeFromRight(126));
        message.setBounds(area.removeFromBottom(34));
        rows.setBounds(area);
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(charcoal.brighter(0.1f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 5);
        g.setColour(ivory.withAlpha(0.45f));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 5, 1);
    }

private:
    int pedalPitch() const { return pedal.getSelectedId() > 1 ? pedal.getSelectedId() + 22 : -1; }

    void submit(bool exportPlan)
    {
        panel.session.chordPlanRows = rows.getText();
        panel.session.chordPlanBpm = tempo.getText();
        panel.session.chordPlanPedal = pedalPitch();
        orch::ChordPlan plan;
        const auto result = orch::prepareChordPlan(rows.getText(), panel.processor.readSettings().harmony,
                                                  tempo.getText().getIntValue(), pedalPitch(), plan);
        if (result.failed())
        {
            message.setText(result.getErrorMessage(), juce::dontSendNotification);
            return;
        }
        if (exportPlan)
        {
            juce::MemoryOutputStream data;
            if (orch::writeChordPlan(data, plan))
            {
                message.setText({}, juce::dontSendNotification);
                panel.saveMidi(data.getMemoryBlock(), "Khord chord plan.mid", "Save chord plan MIDI");
            }
            else message.setText("Could not prepare the plan MIDI.", juce::dontSendNotification);
            return;
        }
        setVisible(false);
        if (plan.pedal) plan.sketch.notes.insert(plan.sketch.notes.begin(), *plan.pedal);
        panel.applyGeneratedSource(std::move(plan.sketch), "Chord plan");
    }

    OrchestrationPanel& panel;
    juce::Label heading, instructions, keyAndScale, tempoLabel, pedalLabel, message;
    juce::TextEditor rows, tempo;
    juce::ComboBox pedal;
    juce::TextButton cancel, apply, save;
};

class OrchestrationPanel::RunsEditor final : public juce::Component
{
public:
    explicit RunsEditor(OrchestrationPanel& owner) : panel(owner)
    {
        setName("Runs builder editor");
        label(heading, "Runs builder", 21, true);
        label(instructions, "Choose pitches from the scale and a note count for the full run.", 14);
        label(resultLabel, {}, 14);
        identify(resultLabel, "Run preview", "Pitches in order, or a message explaining an invalid setting.");

        field(key, keyLabel, "Key", "Run key");
        field(scale, scaleLabel, "Mode", "Run mode");
        field(start, startLabel, "Starting note", "Run starting note");
        field(end, endLabel, "End note", "Run end note");
        field(turn, turnLabel, "Mid note", "Run mid note");
        field(direction, directionLabel, "Direction", "Run direction");
        field(count, countLabel, "Note count", "Run note count");
        field(rate, rateLabel, "Note value", "Run note value");
        count.setInputRestrictions(3, "0123456789");

        for (int pitch = 0; pitch < 12; ++pitch)
            key.addItem(khord::pitchNames[static_cast<std::size_t>(pitch)], pitch + 1);
        for (std::size_t i = 0; i < khord::scaleNames.size(); ++i)
            scale.addItem(khord::scaleNames[i], static_cast<int>(i) + 1);
        for (int pitch = 0; pitch < 128; ++pitch)
        {
            const auto name = pitchName(pitch) + " (" + juce::String(pitch) + ")";
            for (auto* menu : {&start, &end, &turn}) menu->addItem(name, pitch + 1);
        }
        direction.addItem("Up", 1);
        direction.addItem("Down", 2);
        direction.addItem("Up and down", 3);
        rate.addItem("Eighth notes", 2);
        rate.addItem("Sixteenth notes", 4);
        rate.addItem("Sixteenth triplets", 6);
        rate.addItem("Thirty-second notes", 8);

        for (auto* menu : {&key, &scale, &start, &end, &turn, &direction, &rate})
            menu->onChange = [this] { refresh(); };
        count.onTextChange = [this] { refresh(); };
        button(closeButton, "Close runs", "Close Runs builder and keep its settings.", [this] { refresh(); setVisible(false); });
        button(apply, "Use run as source", "Replace the orchestration source with this run.", [this] { submit(false); });
        button(save, "Save run MIDI", "Save the exact pitches and rhythm as MIDI.", [this] { submit(true); });
        apply.setColour(juce::TextButton::buttonColourId, teal.darker(0.56f));
        for (auto* child : std::array<juce::Component*, 6>{&heading, &instructions, &resultLabel, &closeButton, &apply, &save})
            addAndMakeVisible(*child);
    }

    void show()
    {
        if (!panel.session.runOptions)
        {
            const auto harmony = panel.processor.readSettings().harmony;
            const int tonic = 60 + harmony.tonic;
            panel.session.runOptions = khord::RunOptions{harmony.tonic, harmony.scale, tonic, tonic + 12, tonic + 24,
                                                        static_cast<int>(khord::scaleIntervals(harmony.scale).size) + 1};
        }
        const auto& options = *panel.session.runOptions;
        key.setSelectedId(options.tonic + 1, juce::dontSendNotification);
        scale.setSelectedId(static_cast<int>(options.scale) + 1, juce::dontSendNotification);
        start.setSelectedId(options.start + 1, juce::dontSendNotification);
        end.setSelectedId(options.end + 1, juce::dontSendNotification);
        turn.setSelectedId(options.turn + 1, juce::dontSendNotification);
        count.setText(juce::String(options.count), false);
        direction.setSelectedId(static_cast<int>(options.direction) + 1, juce::dontSendNotification);
        rate.setSelectedId(panel.session.runNotesPerQuarter, juce::dontSendNotification);
        refresh();
        setVisible(true);
        toFront(false);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(16);
        auto title = area.removeFromTop(29);
        closeButton.setBounds(title.removeFromRight(100));
        heading.setBounds(title);
        instructions.setBounds(area.removeFromTop(23));
        area.removeFromTop(8);
        const auto pair = [&](juce::Label& leftLabel, juce::Component& left, juce::Label& rightLabel, juce::Component& right)
        {
            auto row = area.removeFromTop(39).withTrimmedBottom(8);
            auto leftArea = row.removeFromLeft(row.getWidth() / 2).withTrimmedRight(12);
            leftLabel.setBounds(leftArea.removeFromLeft(91));
            left.setBounds(leftArea);
            rightLabel.setBounds(row.removeFromLeft(75));
            right.setBounds(row);
        };
        pair(keyLabel, key, scaleLabel, scale);
        pair(startLabel, start, endLabel, end);
        pair(directionLabel, direction, turnLabel, turn);
        pair(countLabel, count, rateLabel, rate);
        auto actions = area.removeFromBottom(30);
        apply.setBounds(actions.removeFromRight(148));
        actions.removeFromRight(8);
        save.setBounds(actions.removeFromRight(126));
        resultLabel.setBounds(area.reduced(0, 4));
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(charcoal.brighter(0.1f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 5);
        g.setColour(ivory.withAlpha(0.45f));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 5, 1);
    }

private:
    void field(juce::Component& control, juce::Label& caption, const char* title, const char* name)
    {
        label(caption, title, 14);
        identify(control, name, title);
        addAndMakeVisible(caption);
        addAndMakeVisible(control);
    }

    static juce::String pitchName(int pitch)
    {
        return juce::String(khord::pitchNames[static_cast<std::size_t>(pitch % 12)]) + juce::String(pitch / 12 - 1);
    }

    static juce::String runMessage(const khord::Run& run)
    {
        switch (run.error)
        {
            case khord::RunError::scale: return "Choose a key and mode.";
            case khord::RunError::endpoint: return "The starting note and end note must be in the selected scale.";
            case khord::RunError::turningNote: return "The mid note must be in the scale and above both endpoints.";
            case khord::RunError::direction: return "The end note must follow the selected direction.";
            case khord::RunError::count:
                return run.minimum == run.maximum ? "These pitches need " + juce::String(run.minimum) + " notes."
                    : "Choose " + juce::String(run.minimum) + " to " + juce::String(run.maximum) + " notes for these pitches.";
            case khord::RunError::none: break;
        }
        juce::StringArray names;
        for (std::size_t i = 0; i < std::min<std::size_t>(12, run.pitches.size()); ++i)
            names.add(pitchName(run.pitches[i]));
        if (run.pitches.size() > 12)
        {
            names.add("...");
            names.add(pitchName(run.pitches.back()));
        }
        return names.joinIntoString("  ");
    }

    khord::Run refresh()
    {
        const khord::RunOptions options {key.getSelectedId() - 1, static_cast<khord::Scale>(scale.getSelectedId() - 1),
            start.getSelectedId() - 1, end.getSelectedId() - 1, turn.getSelectedId() - 1, count.getText().getIntValue(),
            static_cast<khord::RunDirection>(direction.getSelectedId() - 1)};
        panel.session.runOptions = options;
        panel.session.runNotesPerQuarter = rate.getSelectedId();
        const bool useTurn = options.direction == khord::RunDirection::upAndDown;
        turn.setEnabled(useTurn);
        turnLabel.setEnabled(useTurn);
        auto run = khord::buildRun(options);
        const bool valid = run.error == khord::RunError::none;
        resultLabel.setColour(juce::Label::textColourId, valid ? ivory : amber);
        resultLabel.setText(runMessage(run), juce::dontSendNotification);
        apply.setEnabled(valid);
        save.setEnabled(valid);
        return run;
    }

    void submit(bool exportRun)
    {
        auto run = refresh();
        if (run.error != khord::RunError::none) return;
        auto sketch = orch::fromRun(run, panel.session.runNotesPerQuarter);
        if (exportRun)
        {
            juce::MemoryOutputStream data;
            if (orch::writeRun(data, sketch))
                panel.saveMidi(data.getMemoryBlock(), "Khord run.mid", "Save run MIDI");
            else resultLabel.setText("Could not prepare the run MIDI.", juce::dontSendNotification);
            return;
        }
        setVisible(false);
        panel.applyGeneratedSource(std::move(sketch), "Run");
    }

    OrchestrationPanel& panel;
    juce::Label heading, instructions, resultLabel, keyLabel, scaleLabel, startLabel, endLabel, turnLabel,
        directionLabel, countLabel, rateLabel;
    juce::ComboBox key, scale, start, end, turn, direction, rate;
    juce::TextEditor count;
    juce::TextButton closeButton, apply, save;
};

OrchestrationPanel::OrchestrationPanel(PerformanceProcessor& p)
    : processor(p), session(p.orchestrationSession()), playback(p.midiPreview())
{
    setName("Orchestration page");
    label(sourceHeading, "MIDI source", 18, true);
    label(sourceName, "Drop a MIDI file here", 15, true);
    sourceName.setJustificationType(juce::Justification::centred);
    label(moodHeading, "Orchestral mood", 18, true);
    label(moodDescription, orch::moodDescriptions.front(), 14);
    moodDescription.setJustificationType(juce::Justification::topLeft);
    label(partsHeading, "Instrument parts", 21, true);
    label(channelHeading, "MIDI ch", 12, true);
    channelHeading.setJustificationType(juce::Justification::centred);
    label(emptyScore, "Choose a MIDI source to generate instrument parts.", 15);
    emptyScore.setJustificationType(juce::Justification::centred);
    label(status, {}, 14);
    status.setName("Orchestration status");

    button(browse, "Browse MIDI", "Open a .mid or .midi file.", [this] { browseForMidi(); });
    button(useCaptured, "Use chord history", "Use Khord chord history as the MIDI sketch.", [this] { useHistory(); });
    button(planChords, "Plan chords", "Build an orchestration source from chord symbols or scale degrees.",
           [this] { runsEditor->setVisible(false); chordPlanEditor->show(); });
    button(buildRuns, "Runs builder", "Build an ascending, descending or up-and-down scale run.",
           [this] { chordPlanEditor->setVisible(false); runsEditor->show(); });
    button(exportScore, "Export full score", "Export every part in one multitrack MIDI file.", [this] { exportMidi(-1); });
    exportScore.setColour(juce::TextButton::buttonColourId, teal.darker(0.56f));
    dragScore.setButtonText("Drag MIDI");
    dragScore.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    identify(dragScore, "Drag full score MIDI", "Drag the full multitrack MIDI score into your DAW.");
    dragScore.startDrag = [this](juce::Component& source) { dragMidi(-1, source); };
    useCaptured.setEnabled(false);

    identify(mood, "Orchestral mood", "Choose an ensemble, register and texture.");
    int id = 1;
    for (const auto* name : orch::moodNames) mood.addItem(name, id++);
    const int moodCount = static_cast<int>(orch::moodNames.size());
    for (int mode : {1,2})
    {
        mood.addSectionHeading(juce::String::fromUTF8(
            mode == 1 ? u8"Planner \u00B7 Piano MIDI" : u8"Planner \u00B7 Block chords"));
        const auto prefix = juce::String::fromUTF8(mode == 1 ? u8"Piano \u00B7 " : u8"Chords \u00B7 ");
        for (int i = 0; i < moodCount; ++i)
            if (orch::supportsPlannerMood(static_cast<orch::Mood>(i)))
                mood.addItem(prefix + orch::moodNames[i],
                             mode*moodCount+i+1);
    }
    const auto initialMood = static_cast<std::size_t>(session.options.mood);
    mood.setSelectedId(session.generationMode*moodCount + static_cast<int>(initialMood) + 1, juce::dontSendNotification);
    moodDescription.setText(orch::moodDescriptions[initialMood], juce::dontSendNotification);
    mood.onChange = [this,moodCount]
    {
        const int selected = mood.getSelectedId();
        if (selected <= 0) return;
        const auto index = static_cast<std::size_t>((selected-1)%moodCount);
        const auto previousMood = session.options.mood;
        const int previousMode = session.generationMode;
        session.generationMode = (selected-1)/moodCount;
        individualPlayers.setVisible(session.generationMode != 0);
        session.options.mood = static_cast<orch::Mood>(index);
        if ((previousMode == 0) != (session.generationMode == 0))
        {
            std::swap(session.options.counter, session.plannerCounter);
            const auto classicMood = previousMode == 0 ? previousMood : session.options.mood;
            if (orch::pianoStyle(classicMood))
                std::swap(session.plannerCounter, session.otherCounter);
        }
        else if (previousMode == 0 && session.generationMode == 0
                 && orch::pianoStyle(previousMood) != orch::pianoStyle(session.options.mood))
            std::swap(session.options.counter, session.otherCounter);
        counter.setToggleState(session.options.counter, juce::dontSendNotification);
        session.options.doubling = session.generationMode != 0 || (session.options.mood != orch::Mood::thin
            && session.options.mood != orch::Mood::pastoral);
        moodDescription.setText(orch::moodDescriptions[index], juce::dontSendNotification);
        doubling.setToggleState(session.options.doubling, juce::dontSendNotification);
        regenerate();
    };

    doubling.setButtonText("Instrument doubling");
    identify(doubling, "Instrument doubling", "Layer another instrument at unison or at the octave.");
    doubling.setToggleState(session.options.doubling, juce::dontSendNotification);
    doubling.onClick = [this]
    {
        session.options.doubling = doubling.getToggleState();
        regenerate();
    };
    counter.setButtonText("Countermelody");
    identify(counter, "Countermelody", "Add an offbeat answer from the sketch's harmony.");
    counter.setToggleState(session.options.counter, juce::dontSendNotification);
    counter.onClick = [this]
    {
        session.options.counter = counter.getToggleState();
        regenerate();
    };
    individualPlayers.setButtonText("Individual players");
    identify(individualPlayers, "Individual players", "Give each player or string divisi an independent, single-note part.");
    individualPlayers.setToggleState(session.options.individualPlayers, juce::dontSendNotification);
    individualPlayers.onClick = [this]
    {
        session.options.individualPlayers = individualPlayers.getToggleState();
        regenerate();
    };

    for (auto* item : std::array<juce::Component*, 16>{&sourceHeading, &sourceName, &browse, &useCaptured, &planChords, &buildRuns, &moodHeading,
             &mood, &moodDescription, &doubling, &counter, &partsHeading, &emptyScore, &exportScore, &dragScore, &status})
        addAndMakeVisible(*item);
    addChildComponent(individualPlayers);
    individualPlayers.setVisible(session.generationMode != 0);
    button(playScore, "Play Score", "Preview the full score through the DAW's MIDI routing.", [this] { togglePlayback(); });
    addAndMakeVisible(playScore);
    addAndMakeVisible(playback);
    addAndMakeVisible(channelHeading);
    addChildComponent(noteEditor);
    chordPlanEditor = std::make_unique<ChordPlanEditor>(*this);
    addChildComponent(*chordPlanEditor);
    runsEditor = std::make_unique<RunsEditor>(*this);
    addChildComponent(*runsEditor);
    noteEditor.setHasLayers(false, 0);
    noteEditor.closed = [this] { selectPart(-1); };
    noteEditor.seek = [this](int tick, bool finished)
    {
        auto& player = processor.midiPreview();
        const auto current = player.intent();
        if (!finished)
        {
            resumeAfterSeek = current.source >= preview::score && current.mode == preview::Mode::playing;
            if (resumeAfterSeek) player.pause();
            return;
        }
        const int part = current.source >= preview::firstSolo ? current.source - preview::firstSolo : -1;
        play(part, false, tick, resumeAfterSeek && current.source >= preview::score
             ? preview::Mode::playing : preview::Mode::paused);
    };
    playback.routingChanged = [this](bool perVoice, int channel)
    {
        auto& routing = session.activeRouting();
        routing.perVoice = perVoice;
        routing.shared = channel;
        processor.midiPreview().stopPage(false);
        refreshRouting();
    };
    refreshScore();
    updateStatus();
    if (session.generating) regenerate();
}

OrchestrationPanel::~OrchestrationPanel() { ++*request; }

void OrchestrationPanel::setHistory(const khord::HistorySnapshot& snapshot)
{
    history = snapshot;
    useCaptured.setEnabled(history.count > 0);
}

void OrchestrationPanel::paint(juce::Graphics& g)
{
    g.setColour(charcoal);
    g.fillRoundedRectangle(sidebar.toFloat(), 5.0f);
    g.fillRoundedRectangle(scoreArea.toFloat(), 5.0f);
    g.setColour((dragOver ? teal : ivory).withAlpha(dragOver ? 0.2f : 0.045f));
    g.fillRoundedRectangle(dropZone.toFloat(), 4.0f);
    g.setColour((dragOver ? teal : ivory).withAlpha(dragOver ? 0.95f : 0.3f));
    g.drawRoundedRectangle(dropZone.toFloat().reduced(0.5f), 4.0f, dragOver ? 2.0f : 1.0f);
}

void OrchestrationPanel::resized()
{
    auto area = getLocalBounds();
    status.setBounds(area.removeFromBottom(30).reduced(3, 0));
    area.removeFromBottom(6);
    sidebar = area.removeFromLeft(210);
    area.removeFromLeft(12);
    scoreArea = area;
    auto left = sidebar.reduced(12);
    sourceHeading.setBounds(left.removeFromTop(25));
    left.removeFromTop(6);
    dropZone = left.removeFromTop(47);
    sourceName.setBounds(dropZone.reduced(6, 0));
    left.removeFromTop(7);
    browse.setBounds(left.removeFromTop(33));
    left.removeFromTop(5);
    useCaptured.setBounds(left.removeFromTop(33));
    left.removeFromTop(5);
    planChords.setBounds(left.removeFromTop(33));
    left.removeFromTop(5);
    buildRuns.setBounds(left.removeFromTop(33));
    left.removeFromTop(19);
    moodHeading.setBounds(left.removeFromTop(27));
    mood.setBounds(left.removeFromTop(33));
    left.removeFromTop(7);
    moodDescription.setBounds(left.removeFromTop(60));
    doubling.setBounds(left.removeFromTop(27));
    counter.setBounds(left.removeFromTop(27));
    individualPlayers.setBounds(left.removeFromTop(27));

    auto right = scoreArea.reduced(12);
    auto header = right.removeFromTop(34);
    dragScore.setBounds(header.removeFromRight(87).withTrimmedLeft(7));
    exportScore.setBounds(header.removeFromRight(137));
    partsHeading.setBounds(header.withTrimmedRight(6));
    auto transport = right.removeFromTop(37).reduced(0, 2);
    playScore.setBounds(transport.removeFromLeft(116).withTrimmedRight(8));
    playback.setBounds(transport);
    emptyScore.setBounds(right.removeFromTop(rows.empty() ? 64 : 0));
    const auto headings = right.removeFromTop(rows.empty() ? 0 : 17);
    for (auto& row : rows) row->setBounds(right.removeFromTop(rowHeight));
    if (!rows.empty())
        channelHeading.setBounds(rows.front()->channelBounds().withY(headings.getY()).withHeight(headings.getHeight()));
    if (session.selected >= 0) noteEditor.setBounds(right.withTrimmedTop(7));
    const auto builderBounds = scoreArea.reduced(12).withHeight(365);
    chordPlanEditor->setBounds(builderBounds);
    runsEditor->setBounds(builderBounds);
    repaint();
}

bool OrchestrationPanel::isInterestedInFileDrag(const juce::StringArray& files)
{
    if (files.size() != 1) return false;
    const juce::File file(files[0]);
    return midiExtension(file) && (!session.dragExports || !file.isAChildOf(session.dragExports->directory));
}

void OrchestrationPanel::fileDragEnter(const juce::StringArray& files, int, int)
{
    dragOver = isInterestedInFileDrag(files);
    repaint();
}

void OrchestrationPanel::fileDragExit(const juce::StringArray&)
{
    dragOver = false;
    repaint();
}

void OrchestrationPanel::filesDropped(const juce::StringArray& files, int, int)
{
    fileDragExit(files);
    if (isInterestedInFileDrag(files)) loadFile(juce::File(files[0]));
}

void OrchestrationPanel::browseForMidi()
{
    chooser = std::make_unique<juce::FileChooser>("Open MIDI sketch", juce::File{}, "*.mid;*.midi");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<OrchestrationPanel>(this)](const juce::FileChooser& selection)
        {
            if (safe != nullptr && selection.getResult() != juce::File{}) safe->loadFile(selection.getResult());
        });
}

void OrchestrationPanel::loadFile(const juce::File& file)
{
    auto stream = file.createInputStream();
    if (stream == nullptr)
    {
        report("Could not open " + file.getFileName() + ".", true);
        return;
    }
    orch::Sketch loaded;
    const auto result = orch::readSketch(*stream, loaded);
    if (result.failed())
    {
        report(result.getErrorMessage(), true);
        return;
    }
    replaceSource();
    session.sketch = std::move(loaded);
    session.sourceStem = file.getFileNameWithoutExtension();
    session.sourceName = file.getFileName();
    regenerate();
}

void OrchestrationPanel::useHistory()
{
    if (history.count == 0) return;
    replaceSource();
    session.sketch = orch::fromHistory(history);
    session.sourceName = session.sourceStem = "Khord history";
    regenerate();
}

void OrchestrationPanel::applyGeneratedSource(orch::Sketch sketch, const juce::String& name)
{
    replaceSource();
    session.sketch = std::move(sketch);
    session.sourceName = session.sourceStem = name;
    regenerate();
}

void OrchestrationPanel::replaceSource()
{
    chordPlanEditor->setVisible(false);
    runsEditor->setVisible(false);
    selectPart(-1);
    session.edits = {};
    session.sectionEdits = {};
    session.displayedBank = -1;
    sectionHistory = {};
    editHistory = {};
    if (session.generationMode != 0)
    {
        processor.midiPreview().stopPage(false);
        rows.clear();
        session.parts.clear();
    }
}

void OrchestrationPanel::regenerate()
{
    if (session.sketch.notes.empty()) return;
    const auto ticket = ++*request;
    const auto options = session.options;
    const int mode = session.generationMode;
    const int mood = static_cast<int>(options.mood);
    const int plannerBank = options.individualPlayers ? orch::Session::playerBankStart : 3;
    const int bank = mode != 0 ? plannerBank + (mode-1)*static_cast<int>(orch::moodNames.size()) + mood
        : orch::sectionStyle(options.mood) ? mood-static_cast<int>(orch::Mood::symphonic) : -1;
    if (mode == 0)
    {
        session.generating = false;
        applyScore(orch::arrange(session.sketch.notes, session.sketch.ticksPerQuarter, options),bank);
        return;
    }

    session.generating = true;
    if (session.parts.empty()) refreshScore();
    report(juce::String::fromUTF8(u8"Planning orchestration\u2026"));
    static juce::ThreadPool workers(2);
    workers.addJob([safe = juce::Component::SafePointer<OrchestrationPanel>(this),
                    revision = request, ticket, notes = session.sketch.notes,
                    quarter = session.sketch.ticksPerQuarter, options, mode, bank]
    {
        if (revision->load() != ticket) return;
        std::vector<orch::Part> parts;
        int omitted = 0;
        try { parts = orch::planMood(notes,quarter,options,mode==2,&omitted); }
        catch (const std::exception&) {}
        if (revision->load() != ticket) return;
        juce::MessageManager::callAsync([safe, revision, ticket, bank, omitted, parts = std::move(parts)]() mutable
        {
            if (revision->load() != ticket || safe == nullptr) return;
            safe->session.generating = false;
            if (parts.empty())
                safe->report("Planner could not arrange this source. Use up to 20,000 pitched notes.",true);
            else
                safe->applyScore(std::move(parts),bank,omitted);
        });
    });
}

void OrchestrationPanel::applyScore(std::vector<orch::Part> parts, int bank, int omitted)
{
    processor.midiPreview().stopPage(false);
    if (bank != session.displayedBank)
    {
        selectPart(-1);
        auto swapBank = [this](int index)
        {
            if (index < 0) return;
            session.edits.swap(session.sectionEdits[static_cast<std::size_t>(index)]);
            editHistory.swap(sectionHistory[static_cast<std::size_t>(index)]);
        };
        swapBank(session.displayedBank);
        swapBank(bank);
        session.displayedBank = bank;
    }
    const auto oldSlot = session.selected < 0 ? -1
        : static_cast<int>(orch::partSlot(session.parts, static_cast<std::size_t>(session.selected)));
    rows.clear();
    session.parts = std::move(parts);
    session.selected = -1;
    for (std::size_t i = 0; oldSlot >= 0 && i < session.parts.size(); ++i)
        if (orch::partSlot(session.parts, i) == static_cast<std::size_t>(oldSlot)) session.selected = static_cast<int>(i);
    refreshScore();
    const auto partCount = session.parts.size();
    const auto noteCount = session.sketch.notes.size();
    const bool retainsEdits = std::any_of(session.edits.begin(), session.edits.end(), [](const auto& edit) { return edit != nullptr; });
    report(juce::String(static_cast<int>(partCount)) + (partCount == 1 ? " instrument part" : " instrument parts")
           + " from " + juce::String(static_cast<int>(noteCount)) + (noteCount == 1 ? " source note." : " source notes.")
           + (omitted > 0 ? " Player limit omitted " + juce::String(omitted) + (omitted == 1 ? " note." : " notes.") : "")
           + (retainsEdits ? " Note edits kept." : ""));
}

void OrchestrationPanel::refreshScore()
{
    if (session.sourceName.isNotEmpty())
    {
        sourceName.setText(session.sourceName, juce::dontSendNotification);
        identify(sourceName, "MIDI source name", session.sourceName);
    }
    for (std::size_t index = 0; index < session.parts.size(); ++index)
    {
        const auto part = static_cast<int>(index);
        const auto slot = orch::partSlot(session.parts, index);
        auto row = std::make_unique<PartRow>(session.parts[index], session.sketch.ticksPerQuarter,
            [this, part] { exportMidi(part); },
            [this, part](juce::Component& source) { dragMidi(part, source); },
            [this, part]
            {
                const auto current = processor.midiPreview().intent();
                play(current.source == preview::firstSolo + part ? -1 : part, true);
            },
            [this, slot](int channel)
            {
                auto& routing = session.activeRouting();
                routing.perVoice = true;
                routing.channels[slot] = channel;
                processor.midiPreview().stopPage(false);
                refreshRouting();
            },
            [this]
            {
                processor.midiPreview().stopPage(false);
                updateTimeline();
                if (session.selected >= 0) openNoteEditor();
            },
            [this, part] { selectPart(part); });
        addAndMakeVisible(*row);
        rows.push_back(std::move(row));
    }
    updateTimeline();
    emptyScore.setVisible(rows.empty());
    exportScore.setEnabled(!rows.empty());
    dragScore.setEnabled(!rows.empty());
    channelHeading.setVisible(!rows.empty());
    playScore.setEnabled(!rows.empty());
    refreshRouting();
    selectPart(session.selected);
    if (chordPlanEditor->isVisible()) chordPlanEditor->toFront(false);
    if (runsEditor->isVisible()) runsEditor->toFront(false);
}

void OrchestrationPanel::refreshRouting()
{
    const auto& routing = session.activeRouting();
    playback.setRouting(routing);
    for (std::size_t i = 0; i < rows.size(); ++i)
        rows[i]->setRouting(routing.channel(orch::partSlot(session.parts, i)));
}

void OrchestrationPanel::togglePlayback()
{
    auto& player = processor.midiPreview();
    const auto current = player.intent();
    if (current.source < preview::score || current.mode == preview::Mode::stopped) play(-1);
    else if (current.mode == preview::Mode::playing) player.pause();
    else player.resume();
    updatePlayback(player.intent());
}

void OrchestrationPanel::play(int part, bool continueScore, int tick, preview::Mode mode)
{
    if (session.parts.empty()) return;
    const auto& routing = session.activeRouting();
    std::vector<std::vector<orch::Note>> notes;
    std::vector<preview::Lane> lanes;
    notes.reserve(session.parts.size());
    for (std::size_t i = 0; i < session.parts.size(); ++i)
        if (part < 0 || static_cast<int>(i) == part)
        {
            const auto slot = orch::partSlot(session.parts, i);
            notes.push_back(orch::soundingNotes(session.parts[i], session.edits[slot]));
            lanes.push_back({notes.back(), routing.channel(slot)});
        }
    processor.midiPreview().play(preview::prepare(session.sketch, session.sketch.ticksPerQuarter, endTick,
        part < 0 ? preview::score : preview::firstSolo + part, lanes), continueScore, tick, mode);
}

void OrchestrationPanel::updatePlayback(preview::Position next)
{
    position = next.source >= preview::score ? next : preview::Position{};
    playback.setPosition(position);
    const auto* caption = position.mode == preview::Mode::playing ? "Pause Score"
        : position.mode == preview::Mode::paused ? "Resume Score" : "Play Score";
    if (playScore.getButtonText() != caption)
    {
        playScore.setButtonText(caption);
        playScore.setTitle(caption);
    }
    noteEditor.setPosition(position);
    for (std::size_t i = 0; i < rows.size(); ++i)
        rows[i]->setPosition(position, position.source == preview::firstSolo + static_cast<int>(i));
}

int OrchestrationPanel::contentHeight() const
{
    return std::max(530, 155 + rowHeight * static_cast<int>(rows.size()) + (session.selected >= 0 ? 277 : 0));
}

void OrchestrationPanel::updateTimeline()
{
    endTick = std::max(1, session.sketch.endTick);
    for (const auto& note : session.sketch.notes) endTick = std::max(endTick, note.end);
    std::vector<std::vector<orch::Note>> notes;
    for (std::size_t i = 0; i < session.parts.size(); ++i)
    {
        notes.push_back(orch::soundingNotes(session.parts[i], session.edits[orch::partSlot(session.parts, i)]));
        for (const auto& note : notes.back()) endTick = std::max(endTick, note.end);
    }
    for (std::size_t i = 0; i < rows.size(); ++i) rows[i]->setNotes(std::move(notes[i]), endTick);
    noteEditor.setTimelineEnd(endTick);
}

void OrchestrationPanel::selectPart(int part)
{
    session.selected = part;
    for (std::size_t i = 0; i < rows.size(); ++i) rows[i]->setSelected(static_cast<int>(i) == part);
    if (part < 0) noteEditor.close();
    else openNoteEditor();
    resized();
    if (layoutChanged) layoutChanged();
}

void OrchestrationPanel::openNoteEditor()
{
    const auto index = static_cast<std::size_t>(session.selected);
    const auto& part = session.parts[index];
    const auto slot = orch::partSlot(session.parts, index);
    MidiNoteEditor::PlacementCheck canPlace;
    if (part.player > 0)
        canPlace = [this, instrument = orch::instruments[part.instrument]]
            (const std::vector<orch::Note>& notes, const std::set<int>& changedRows)
        {
            for (const int row : changedRows)
            {
                const auto pitch = notes[static_cast<std::size_t>(row)].pitch;
                if (pitch >= instrument.low && pitch <= instrument.high) continue;
                report(juce::String(instrument.name) + " range is MIDI " + juce::String(instrument.low)
                       + " to " + juce::String(instrument.high) + ".", true);
                return false;
            }
            std::vector<std::pair<int, int>> intervals;
            intervals.reserve(notes.size());
            for (const auto& note : notes) intervals.emplace_back(note.start, note.end);
            std::sort(intervals.begin(), intervals.end());
            int previousEnd = 0;
            for (const auto& [start, end] : intervals)
            {
                if (start < previousEnd)
                {
                    report("Individual players can play one note at a time.", true);
                    return false;
                }
                previousEnd = end;
            }
            return true;
        };
    noteEditor.setMeters(preview::prepare(session.sketch, session.sketch.ticksPerQuarter, 0, -1, {}).meters);
    const auto title = part.player > 0 ? orch::partName(part)
        : juce::String(orch::instruments[part.instrument].name) + juce::String::fromUTF8(u8" \u00B7 ") + orch::roleName(part);
    noteEditor.open(title,
                    orch::soundingNotes(part), session.edits[slot], editHistory[slot], session.sketch.ticksPerQuarter,
                    endTick, orch::maxTick,
        [this, slot](khord::NoteEdit edit)
        {
            processor.midiPreview().stopPage(false);
            session.edits[slot] = std::move(edit);
            updateTimeline();
        }, std::move(canPlace));
}

void OrchestrationPanel::exportMidi(int index)
{
    if (session.parts.empty()) return;
    // Capture the exact export before the chooser opens. Controls may change while it is open.
    juce::MemoryOutputStream data;
    if (!orch::writeScore(data, session.sketch, session.parts, index, session.edits))
    {
        report("Could not create the MIDI export.", true);
        return;
    }

    saveMidi(data.getMemoryBlock(), midiFilename(index), "Export orchestration MIDI");
}

void OrchestrationPanel::saveMidi(juce::MemoryBlock data, const juce::String& filename, const juce::String& title)
{
    const auto suggested = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(filename);
    chooser = std::make_unique<juce::FileChooser>(title, suggested, "*.mid;*.midi");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                         | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<OrchestrationPanel>(this), bytes = std::move(data)]
        (const juce::FileChooser& selection)
        {
            if (safe == nullptr) return;
            const auto file = selection.getResult();
            if (file == juce::File{}) return;
            if (file.replaceWithData(bytes.getData(), bytes.getSize()))
                safe->report("Exported " + file.getFileName() + ".");
            else
                safe->report("Could not write " + file.getFileName() + ".", true);
        });
}

juce::String OrchestrationPanel::midiFilename(int index) const
{
    if (index < 0) return juce::File::createLegalFileName(session.sourceStem + " - Orchestration") + ".mid";
    const auto& part = session.parts[static_cast<std::size_t>(index)];
    const juce::String suffix = part.player > 0 ? orch::partName(part) : orch::instruments[part.instrument].name;
    return juce::File::createLegalFileName(session.sourceStem + " - " + suffix) + ".mid";
}

void OrchestrationPanel::dragMidi(int index, juce::Component& source)
{
    if (!session.dragExports) session.dragExports = std::make_shared<orch::DragExports>();
    const auto exports = session.dragExports;
    if (exports->directory.createDirectory().failed())
    {
        report("Could not create a temporary folder for MIDI drag.", true);
        return;
    }
    const auto file = exports->directory.getNonexistentChildFile(midiFilename(index).dropLastCharacters(4), ".mid", false);
    juce::MemoryOutputStream bytes;
    if (!orch::writeScore(bytes, session.sketch, session.parts, index, session.edits)
        || !file.replaceWithData(bytes.getData(), bytes.getDataSize()))
    {
        report("Could not write the MIDI drag export.", true);
        return;
    }

    // Keep exports available for deferred host imports after the drag ends or the editor closes.
    if (!juce::DragAndDropContainer::performExternalDragDropOfFiles({file.getFullPathName()}, false, &source,
                                                                   [exports] { (void) exports; }))
    {
        file.deleteFile();
        report("Could not start the MIDI drag. Use Export to save the file.", true);
    }
}

void OrchestrationPanel::report(const juce::String& message, bool error)
{
    session.status = message;
    session.statusIsError = error;
    updateStatus();
}

void OrchestrationPanel::updateStatus()
{
    status.setText(session.status, juce::dontSendNotification);
    status.setColour(juce::Label::textColourId, session.statusIsError ? amber : ivory);
    status.setTooltip(session.status);
}

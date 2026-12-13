#include "OrchestrationPanel.h"

#include <algorithm>

namespace
{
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
    PartRow(orch::Part& p, int end, int quarter, int low, int high, std::function<void()> exportPart,
            std::function<void(juce::Component&)> dragPart)
        : part(p), roll(p, end, quarter, low, high)
    {
        int id = 1;
        for (const auto& option : orch::instruments) instrument.addItem(option.name, id++);
        instrument.setSelectedId(static_cast<int>(part.instrument) + 1, juce::dontSendNotification);
        instrument.onChange = [this]
        {
            const int selected = instrument.getSelectedId();
            if (selected > 0) part.instrument = static_cast<std::size_t>(selected - 1);
            updatePart();
            roll.repaint();
        };
        label(role, orch::roleName(part), 13);
        button(save, "Export", "Export this part as a MIDI file.", std::move(exportPart));
        drag.setButtonText("Drag MIDI");
        drag.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        drag.startDrag = std::move(dragPart);
        updatePart();
        addAndMakeVisible(instrument);
        addAndMakeVisible(role);
        addAndMakeVisible(roll);
        addAndMakeVisible(save);
        addAndMakeVisible(drag);
    }

    void resized() override
    {
        auto row = getLocalBounds().reduced(0, 5);
        instrument.setBounds(row.removeFromLeft(125).withTrimmedRight(8));
        role.setBounds(row.removeFromLeft(129).withTrimmedRight(6));
        drag.setBounds(row.removeFromRight(80).withTrimmedLeft(7));
        save.setBounds(row.removeFromRight(65).withTrimmedLeft(7));
        roll.setBounds(row);
    }

private:
    class Roll final : public juce::Component
    {
    public:
        Roll(const orch::Part& p, int end, int beat, int low, int high)
            : part(p), endTick(end), ticksPerQuarter(beat), lowest(low), highest(high)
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
            for (const auto& note : part.notes)
            {
                const int pitch = std::clamp(orch::voicedPitch(part, note.pitch), lowest, highest);
                const float y = 2 + (area.getHeight() - 6) * static_cast<float>(highest - pitch) / (highest - lowest);
                g.fillRect(2 + note.start * scale, y, std::max(1.0f, (note.end - note.start) * scale), 2.0f);
            }
        }

    private:
        const orch::Part& part;
        int endTick, ticksPerQuarter, lowest, highest;
    };

    void updatePart()
    {
        const juce::String name = orch::instruments[part.instrument].name;
        const juce::String detail = juce::String(orch::roleName(part)) + ", "
            + juce::String(static_cast<int>(part.notes.size())) + " notes";
        identify(instrument, name + " instrument", detail);
        identify(save, "Export " + name, "Export " + detail + " as a MIDI file.");
        identify(drag, "Drag MIDI for " + name, "Drag " + detail + " into your DAW as a MIDI file.");
    }

    orch::Part& part;
    Roll roll;
    juce::ComboBox instrument;
    juce::Label role;
    juce::TextButton save;
    DragButton drag;
};

OrchestrationPanel::OrchestrationPanel(orch::Session& s) : session(s)
{
    setName("Orchestration page");
    label(sourceHeading, "MIDI source", 18, true);
    label(sourceName, "Drop a MIDI file here", 15, true);
    sourceName.setJustificationType(juce::Justification::centred);
    label(moodHeading, "Orchestral mood", 18, true);
    label(moodDescription, orch::moodDescriptions.front(), 14);
    moodDescription.setJustificationType(juce::Justification::topLeft);
    label(partsHeading, "Instrument parts", 21, true);
    label(emptyScore, "Drop a MIDI sketch or use chord history to generate parts.", 15);
    emptyScore.setJustificationType(juce::Justification::centred);
    label(status, {}, 14);
    status.setName("Orchestration status");

    button(browse, "Browse MIDI", "Open a .mid or .midi file.", [this] { browseForMidi(); });
    button(useCaptured, "Use chord history", "Use Khord chord history as the MIDI sketch.", [this] { useHistory(); });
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
    const auto initialMood = static_cast<std::size_t>(session.options.mood);
    mood.setSelectedId(static_cast<int>(initialMood) + 1, juce::dontSendNotification);
    moodDescription.setText(orch::moodDescriptions[initialMood], juce::dontSendNotification);
    mood.onChange = [this]
    {
        const int selected = mood.getSelectedId();
        if (selected <= 0) return;
        const auto index = static_cast<std::size_t>(selected - 1);
        session.options.mood = static_cast<orch::Mood>(index);
        session.options.doubling = session.options.mood != orch::Mood::thin;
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

    for (auto* item : std::array<juce::Component*, 14>{&sourceHeading, &sourceName, &browse, &useCaptured, &moodHeading,
             &mood, &moodDescription, &doubling, &counter, &partsHeading, &emptyScore, &exportScore, &dragScore, &status})
        addAndMakeVisible(*item);
    refreshScore();
    updateStatus();
}

OrchestrationPanel::~OrchestrationPanel() = default;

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
    left.removeFromTop(19);
    moodHeading.setBounds(left.removeFromTop(27));
    mood.setBounds(left.removeFromTop(33));
    left.removeFromTop(7);
    moodDescription.setBounds(left.removeFromTop(60));
    doubling.setBounds(left.removeFromTop(27));
    counter.setBounds(left.removeFromTop(27));

    auto right = scoreArea.reduced(12);
    auto header = right.removeFromTop(34);
    dragScore.setBounds(header.removeFromRight(87).withTrimmedLeft(7));
    exportScore.setBounds(header.removeFromRight(137));
    partsHeading.setBounds(header.withTrimmedRight(6));
    right.removeFromTop(9);
    emptyScore.setBounds(right.removeFromTop(rows.empty() ? 64 : 0));
    for (auto& row : rows) row->setBounds(right.removeFromTop(rowHeight));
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
    const auto result = orch::readSketch(*stream, session.sketch);
    if (result.failed())
    {
        report(result.getErrorMessage(), true);
        return;
    }
    session.sourceStem = file.getFileNameWithoutExtension();
    session.sourceName = file.getFileName();
    regenerate();
}

void OrchestrationPanel::useHistory()
{
    if (history.count == 0) return;
    session.sketch = orch::fromHistory(history);
    session.sourceName = session.sourceStem = "Khord history";
    regenerate();
}

void OrchestrationPanel::regenerate()
{
    if (session.sketch.notes.empty()) return;
    rows.clear();
    session.parts = orch::arrange(session.sketch.notes, session.sketch.ticksPerQuarter, session.options);
    refreshScore();
    const auto partCount = session.parts.size();
    const auto noteCount = session.sketch.notes.size();
    report(juce::String(static_cast<int>(partCount)) + (partCount == 1 ? " instrument part" : " instrument parts")
           + " from " + juce::String(static_cast<int>(noteCount)) + (noteCount == 1 ? " source note" : " source notes") + ".");
}

void OrchestrationPanel::refreshScore()
{
    if (session.sourceName.isNotEmpty())
    {
        sourceName.setText(session.sourceName, juce::dontSendNotification);
        identify(sourceName, "MIDI source name", session.sourceName);
    }
    const auto& sketch = session.sketch;
    int end = 1;
    for (const auto& note : sketch.notes) end = std::max(end, note.end);
    for (std::size_t index = 0; index < session.parts.size(); ++index)
    {
        const auto part = static_cast<int>(index);
        auto row = std::make_unique<PartRow>(session.parts[index], end, sketch.ticksPerQuarter, 24, 108,
            [this, part] { exportMidi(part); },
            [this, part](juce::Component& source) { dragMidi(part, source); });
        addAndMakeVisible(*row);
        rows.push_back(std::move(row));
    }
    emptyScore.setVisible(rows.empty());
    exportScore.setEnabled(!rows.empty());
    dragScore.setEnabled(!rows.empty());
    resized();
}

void OrchestrationPanel::exportMidi(int index)
{
    if (session.parts.empty()) return;
    // Capture the exact export before the chooser opens. Controls may change while it is open.
    juce::MemoryOutputStream data;
    if (!orch::writeScore(data, session.sketch, session.parts, index))
    {
        report("Could not create the MIDI export.", true);
        return;
    }

    const auto suggested = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile(midiFilename(index));
    chooser = std::make_unique<juce::FileChooser>("Export orchestration MIDI", suggested, "*.mid;*.midi");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                         | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<OrchestrationPanel>(this), bytes = data.getMemoryBlock()]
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
    const juce::String suffix = index < 0 ? "Orchestration"
        : orch::instruments[session.parts[static_cast<std::size_t>(index)].instrument].name;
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
    if (!orch::writeScore(bytes, session.sketch, session.parts, index)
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

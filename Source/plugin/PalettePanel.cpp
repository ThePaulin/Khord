#include "PalettePanel.h"
#include "PerformanceProcessor.h"

#include <algorithm>
#include <numeric>

namespace
{
namespace preview = khord::preview;
namespace palette = khord::palette;
const juce::Colour ivory(0xffe6d9bd), charcoal(0xff292a2b), teal(0xff49c5b1), amber(0xffffb340);
const juce::Colour violet(0xffbba0e8), muted(0xffc3b9a7), screen(0xff202223);
constexpr std::array descriptions {
    "Reverse note order and rhythm", "Mirror the pitch intervals", "Double notes and rests", "Halve notes and rests",
    "Open fifths and bold arrivals", "Tonic pedal and dark tension", "Diatonic major harmony", "Minor with a major dominant"
};
constexpr int gap = 10;

void label(juce::Label& item, const juce::String& text, float size = 13, bool bold = false)
{
    item.setText(text, juce::dontSendNotification);
    item.setFont(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
    item.setColour(juce::Label::textColourId, ivory);
    item.setBorderSize({0, 0, 0, 0});
}

void identify(juce::Component& item, const juce::String& name, const juce::String& description)
{
    item.setName(name);
    item.setTitle(name);
    item.setDescription(description);
    if (auto* tooltip = dynamic_cast<juce::SettableTooltipClient*>(&item)) tooltip->setTooltip(description);
}

void button(juce::TextButton& item, const juce::String& name, const juce::String& caption,
            const juce::String& description, std::function<void()> onClick = {})
{
    item.setButtonText(caption);
    identify(item, name, description);
    item.onClick = std::move(onClick);
}

int noteEnd(const std::vector<palette::Note>& notes)
{
    return std::accumulate(notes.begin(), notes.end(), 0, [](int end, const auto& note) { return std::max(end, note.end); });
}

class CardActionButton : public juce::TextButton
{
    void paintButton(juce::Graphics& g, bool hovered, bool down) override
    {
        auto& look = getLookAndFeel();
        look.drawButtonBackground(g, *this, findColour(buttonColourId), hovered, down);
        g.setColour(findColour(textColourOffId).withMultipliedAlpha(isEnabled() ? 1.0f : 0.5f));
        g.setFont(look.getTextButtonFont(*this, getHeight()).withHeight(14.0f));
        g.drawFittedText(getButtonText(), getLocalBounds().reduced(4, 2), juce::Justification::centred, 1, 0.8f);
    }
};

class DragButton final : public CardActionButton
{
public:
    std::function<void()> start;

    void mouseDown(const juce::MouseEvent& event) override
    {
        started = false;
        juce::TextButton::mouseDown(event);
    }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        juce::TextButton::mouseDrag(event);
        if (started || !isEnabled() || !event.mods.isLeftButtonDown() || !event.mouseWasDraggedSinceMouseDown()) return;
        started = true;
        start();
    }

private:
    bool started = false;
};
}

class PalettePanel::Card final : public juce::Component
{
public:
    Card(PalettePanel& owner, std::size_t index) : select([&owner, index] { owner.selectCard(static_cast<int>(index)); }), accent(index >= 4 ? violet : teal), harmonized(index >= 4)
    {
        const juce::String name(palette::names[index]);
        button(title, "Edit " + name + " notes", name, "Open this variation in the MIDI note editor.", select);
        title.setColour(juce::TextButton::textColourOffId, accent);
        label(description, descriptions[index], 12);
        description.setColour(juce::Label::textColourId, muted);
        label(length, {}, 12);
        length.setJustificationType(juce::Justification::centredRight);
        length.setColour(juce::Label::textColourId, muted);
        length.setTooltip("Length from clip start, in quarter notes.");
        description.setInterceptsMouseClicks(false, false);
        length.setInterceptsMouseClicks(false, false);
        button(save, "Save " + name, "Save", "Save " + name + " as a MIDI file.",
            [&owner, index] { owner.save(index); });
        button(drag, "Drag " + name + " MIDI", "Drag MIDI", "Drag " + name + " onto a track that accepts MIDI files.");
        drag.start = [&owner, index, this] { owner.drag(index, drag); };
        drag.setWantsKeyboardFocus(false); // Save provides the equivalent keyboard-accessible export.
        drag.setColour(juce::TextButton::buttonColourId, accent.withMultipliedBrightness(0.36f));
        button(play, "Play " + name, "Play", "Preview " + name + " through the DAW's MIDI routing.",
            [&owner, index] { owner.togglePlayback(index); });
        label(melodyLabel, harmonized ? "Mel" : "MIDI ch", 12);
        label(harmonyLabel, "Harm", 12);
        const auto addChannel = [&](juce::ComboBox& menu, juce::Label& caption, int layer)
        {
            const auto channelName = name + (layer == 0 && !harmonized ? "" : layer == 0 ? " melody" : " harmony")
                + " MIDI channel";
            PreviewControls::fillChannels(menu, channelName);
            menu.setTooltip(channelName);
            menu.getProperties().set("compactMidiChannel", true);
            menu.onChange = [&owner, index, layer, &menu]
            {
                owner.changeRouting([&](auto& state)
                {
                    state.routing.perVoice = true;
                    state.clipChannels[palette::layerSlot(index, layer)] = menu.getSelectedId();
                });
            };
            addAndMakeVisible(caption);
            addAndMakeVisible(menu);
        };
        addChannel(melodyChannel, melodyLabel, 0);
        if (harmonized) addChannel(harmonyChannel, harmonyLabel, 1);
        for (auto* item : std::array<juce::Component*, 6>{&title, &description, &length, &drag, &save, &play})
            addAndMakeVisible(*item);
    }

    void setClip(palette::Clip next, double viewBeats, bool editable)
    {
        clip = std::move(next);
        exportFile = juce::File{};
        timelineEnd = std::max(1.0, viewBeats * clip.ticksPerQuarter);
        title.setEnabled(editable);
        melodyChannel.setEnabled(editable);
        harmonyChannel.setEnabled(editable);
        const bool available = !clip.melody.empty() || !clip.harmony.empty();
        play.setEnabled(available);
        drag.setEnabled(editable);
        save.setEnabled(editable);
        const auto beats = std::max(noteEnd(clip.melody), noteEnd(clip.harmony)) / static_cast<double>(clip.ticksPerQuarter);
        length.setText(available ? juce::String(beats, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".") + " qn" : "",
                       juce::dontSendNotification);

        // Bin the piano roll once per edit. Dense MIDI stays cheap to repaint during a drag.
        melodyImage = juce::Image{};
        if (available)
        {
            constexpr int pixels = 384, pitches = 128;
            melodyImage = juce::Image(juce::Image::ARGB, pixels, pitches, true);
            juce::Graphics draw(melodyImage);
            const float scale = pixels / timelineEnd;
            auto show = [&](const auto& notes, juce::Colour colour)
            {
                draw.setColour(colour);
                for (const auto& note : notes)
                {
                    const int x = static_cast<int>(note.start * scale);
                    draw.fillRect(x, 126 - note.pitch, std::max(1, static_cast<int>(note.end * scale) - x), 2);
                }
            };
            show(clip.harmony, violet.withAlpha(0.75f));
            show(clip.melody, teal);
            int low = 127, high = 0;
            for (const auto* part : {&clip.melody, &clip.harmony})
                for (const auto& note : *part)
                {
                    low = std::min(low, note.pitch);
                    high = std::max(high, note.pitch);
                }
            const int top = std::max(0, 127 - high - 5);
            const int bottom = std::min(128, 127 - low + 6);
            melodyImage = melodyImage.getClippedImage({0, top, pixels, bottom - top});
        }
        repaint();
    }

    void setRouting(int melody, int harmony)
    {
        melodyChannel.setSelectedId(melody, juce::dontSendNotification);
        if (harmonized) harmonyChannel.setSelectedId(harmony, juce::dontSendNotification);
    }

    void setPosition(preview::Position next)
    {
        if (position.source == next.source && position.mode == next.mode && position.tick == next.tick
            && position.bar == next.bar && position.beat == next.beat) return;
        if (position.mode != next.mode)
        {
            const auto* action = next.mode == preview::Mode::playing ? "Pause"
                : next.mode == preview::Mode::paused ? "Resume" : "Play";
            play.setButtonText(action);
            play.setTitle(juce::String(action) + " " + title.getButtonText());
        }
        position = next;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(charcoal);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 6);
        g.setColour(selected ? ivory : accent.withAlpha(0.30f));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(selected ? 1.0f : 0.5f), 6, selected ? 2.0f : 1.0f);
        g.setColour(screen);
        g.fillRect(graph);
        g.setColour(ivory.withAlpha(0.09f));
        for (int i = 1; i < 8; ++i)
            g.drawVerticalLine(graph.getX() + i * graph.getWidth() / 8,
                               static_cast<float>(graph.getY()), static_cast<float>(graph.getBottom()));
        if (melodyImage.isValid())
        {
            g.setOpacity(1.0f);
            g.drawImage(melodyImage, graph.toFloat(), juce::RectanglePlacement::stretchToFit);
        }
        if (position.mode != preview::Mode::stopped)
        {
            const auto x = graph.getX() + juce::roundToInt((graph.getWidth() - 1)
                * std::clamp(position.tick / timelineEnd, 0.0, 1.0));
            g.setColour(amber);
            g.drawVerticalLine(x, static_cast<float>(graph.getY()), static_cast<float>(graph.getBottom()));
            const auto caption = graph.withHeight(16);
            g.setColour(screen.withAlpha(0.88f));
            g.fillRect(caption.withWidth(104));
            g.setColour(amber);
            g.setFont(juce::FontOptions(12));
            g.drawText(preview::positionText(position), caption.reduced(3, 0), juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(10, 8);
        auto top = area.removeFromTop(23);
        length.setBounds(top.removeFromRight(61));
        title.setBounds(top);
        description.setBounds(area.removeFromTop(18));
        auto actions = area.removeFromBottom(28);
        play.setBounds(actions.removeFromLeft(61).withTrimmedRight(4));
        save.setBounds(actions.removeFromRight(44).withTrimmedLeft(4));
        drag.setBounds(actions);
        auto channels = area.removeFromBottom(24).reduced(0, 2);
        auto melody = channels.removeFromLeft(harmonized ? std::min(83, channels.getWidth() / 2) : 100);
        melodyLabel.setBounds(melody.removeFromLeft(harmonized ? 24 : 45));
        melodyChannel.setBounds(melody.removeFromLeft(55).withTrimmedRight(2));
        if (harmonized)
        {
            harmonyLabel.setBounds(channels.removeFromLeft(29));
            harmonyChannel.setBounds(channels.removeFromLeft(53));
        }
        graph = area.reduced(0, 3);
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        if (event.mods.isLeftButtonDown() && title.isEnabled() && !event.mouseWasDraggedSinceMouseDown()) select();
    }

    void setSelected(bool active)
    {
        selected = active;
        title.setToggleState(active, juce::dontSendNotification);
        repaint();
    }

    palette::Clip clip {480, {}, {}};
    juce::File exportFile;

private:
    std::function<void()> select;
    juce::Label description, length, melodyLabel, harmonyLabel;
    juce::ComboBox melodyChannel, harmonyChannel;
    juce::TextButton title;
    CardActionButton save, play;
    bool selected = false;
    preview::Position position;
    double timelineEnd = 1;
    DragButton drag;
    const juce::Colour accent;
    const bool harmonized;
    juce::Rectangle<int> graph;
    juce::Image melodyImage;
};

PalettePanel::PalettePanel(PerformanceProcessor& p) : processor(p), playback(p.midiPreview())
{
    setName("Palette page");
    label(title, "Melody Palette", 24, true);
    label(summary, {});
    summary.setColour(juce::Label::textColourId, muted);
    label(status, {});
    status.setName("Palette status");
    label(tonicLabel, "Harmony tonic", 13, true);
    label(chordLabel, "Chord changes", 13, true);
    label(pivotLabel, "Inversion pivot", 13, true);
    label(transformsLabel, "Melodic transformations", 15, true);
    label(harmoniesLabel, "Harmonizations", 15, true);
    button(browseButton, "Browse Palette MIDI", "Browse MIDI", "Choose a Standard MIDI file.", [this] { browse(); });
    button(clear, "Clear Palette MIDI", "Clear", "Remove the source and its variations.", [this]
    {
        const auto result = processor.changePalette([](auto& state) { state.source.reset(); state.edits = {}; });
        refresh(processor.readPalette());
        report(result.getErrorMessage(), result.failed());
    });
    tonic.addItem("Auto", 1);
    for (std::size_t i = 0; i < khord::pitchNames.size(); ++i)
        tonic.addItem(khord::pitchNames[i], static_cast<int>(i) + 2);
    for (const int beats : {1, 2, 4})
        chordBeats.addItem(juce::String(beats) + (beats == 1 ? " quarter note" : " quarter notes"), beats);
    pivot.addItem("First note", 1);
    pivot.addItem("Pitch range centre", 2);
    identify(tonic, "Palette harmony tonic", "Choose a shared tonic for the four harmonizations.");
    identify(chordBeats, "Palette chord changes", "Choose how often Khord considers a new chord.");
    identify(pivot, "Palette inversion pivot", "Choose the pitch that anchors melodic inversion.");
    for (auto* item : {&tonic, &chordBeats, &pivot})
    {
        item->onChange = [this] { changeSettings(); };
        addAndMakeVisible(*item);
    }
    for (auto* item : {&title, &summary, &status, &tonicLabel, &chordLabel, &pivotLabel, &transformsLabel, &harmoniesLabel})
        addAndMakeVisible(*item);
    addAndMakeVisible(browseButton);
    addAndMakeVisible(clear);
    for (std::size_t i = 0; i < cards.size(); ++i)
    {
        cards[i] = std::make_unique<Card>(*this, i);
        addAndMakeVisible(*cards[i]);
    }
    playback.routingChanged = [this](bool perVoice, int channel)
    {
        changeRouting([&](auto& state) { state.routing.perVoice = perVoice; state.routing.shared = channel; });
    };
    addAndMakeVisible(playback);
    addChildComponent(noteEditor);
    noteEditor.layerChanged = [this](int layer)
    {
        selectedLayer = layer;
        openNoteEditor();
    };
    noteEditor.closed = [this] { selectCard(-1); };
    noteEditor.seek = [this](int tick, bool finished)
    {
        if (selected < 0) return;
        auto& player = processor.midiPreview();
        const auto current = player.intent();
        if (!finished)
        {
            resumeAfterSeek = current.source == selected && current.mode == preview::Mode::playing;
            if (resumeAfterSeek) player.pause();
            return;
        }
        play(static_cast<std::size_t>(selected), tick, resumeAfterSeek && current.source == selected
             ? preview::Mode::playing : preview::Mode::paused);
    };

    // Initialise the controls even when the default workspace is empty.
    refresh(processor.readPalette());
}

PalettePanel::~PalettePanel() = default;

void PalettePanel::refresh(const palette::State& state, bool updateEditor)
{
    const bool sourceChanged = state.source != shown.source;
    const bool regenerate = sourceChanged || state.options.tonic != shown.options.tonic
        || state.options.chordBeats != shown.options.chordBeats
        || state.options.centreInversion != shown.options.centreInversion || tonic.getSelectedId() == 0;
    const bool editsChanged = state.edits != shown.edits;
    const bool routingChanged = !(state.routing == shown.routing) || state.clipChannels != shown.clipChannels;
    if (!regenerate && !editsChanged && !routingChanged) return;

    processor.midiPreview().stopPage(true);
    if (sourceChanged)
    {
        selectCard(-1);
        editHistory = {};
    }
    const auto previous = shown.edits;
    shown = state;
    refreshRouting();
    if (!regenerate && !editsChanged) return;
    report({});
    const auto source = shown.source;
    if (regenerate)
    {
        const auto autoTonic = source ? "Auto (" + juce::String(khord::pitchNames[static_cast<std::size_t>(source->tonic)]) + ")" : "Auto";
        tonic.changeItemText(1, autoTonic);
        tonic.setSelectedId(shown.options.tonic + 2, juce::dontSendNotification);
        chordBeats.setSelectedId(shown.options.chordBeats, juce::dontSendNotification);
        pivot.setSelectedId(shown.options.centreInversion ? 2 : 1, juce::dontSendNotification);
        clear.setEnabled(source != nullptr);
        const juce::String detail = source
            ? source->name + "  |  " + juce::String(static_cast<int>(source->sketch.notes.size())) + " notes"
            : "Drop a .mid or .midi file anywhere on this page.";
        summary.setText(detail, juce::dontSendNotification);
        summary.setTooltip(detail);
        auto options = shown.options;
        if (source && options.tonic == -1) options.tonic = source->tonic;
        for (std::size_t i = 0; i < cards.size(); ++i)
            generated[i] = source ? palette::generate(source->sketch.notes, source->sketch.ticksPerQuarter,
                                                       palette::variations[i], options) : palette::Clip{480, {}, {}};
    }
    double beats = source ? 2.0 * noteEnd(source->sketch.notes) / source->sketch.ticksPerQuarter : 1.0;
    for (std::size_t i = 0; i < cards.size(); ++i)
    {
        const auto& melody = shown.edits[palette::layerSlot(i, 0)];
        const auto& harmony = i >= 4 ? shown.edits[palette::layerSlot(i, 1)] : khord::NoteEdit{};
        beats = std::max(beats, noteEnd(melody ? *melody : generated[i].melody) / double(generated[i].ticksPerQuarter));
        beats = std::max(beats, noteEnd(harmony ? *harmony : generated[i].harmony) / double(generated[i].ticksPerQuarter));
    }
    for (std::size_t i = 0; i < cards.size(); ++i)
    {
        const auto melody = palette::layerSlot(i, 0);
        const auto harmony = i >= 4 ? palette::layerSlot(i, 1) : melody;
        const auto hasEdits = shown.edits[melody] || shown.edits[harmony];
        if (regenerate || viewBeats != beats || shown.edits[melody] != previous[melody]
            || shown.edits[harmony] != previous[harmony])
        {
            auto clip = generated[i];
            if (shown.edits[melody]) clip.melody = *shown.edits[melody];
            if (i >= 4 && shown.edits[harmony]) clip.harmony = *shown.edits[harmony];
            cards[i]->setClip(std::move(clip), beats, source != nullptr);
        }
        cards[i]->setDescription(hasEdits ? "Edited variation" : descriptions[i]);
    }
    viewBeats = beats;
    if (selected >= 0 && updateEditor) openNoteEditor();
}

void PalettePanel::selectCard(int index)
{
    if (index >= 0 && !shown.source) return;
    if (index != selected) selectedLayer = 0;
    selected = index;
    for (std::size_t i = 0; i < cards.size(); ++i) cards[i]->setSelected(static_cast<int>(i) == selected);
    if (selected < 0) noteEditor.close();
    else openNoteEditor();
    noteEditor.setPosition(position.source == selected ? position : preview::Position{});
    resized();
    if (layoutChanged) layoutChanged();
}

void PalettePanel::openNoteEditor()
{
    const auto index = static_cast<std::size_t>(selected);
    const auto slot = palette::layerSlot(index, selectedLayer);
    const auto& base = generated[index];
    const int limit = (index == 2 ? 2 : 1) * khord::orchestration::maxTick;
    const auto& clip = cards[index]->clip;
    const int endTick = std::max({1, noteEnd(clip.melody), noteEnd(clip.harmony)});
    noteEditor.setMeters(preview::prepare(shown.source->sketch, base.ticksPerQuarter, 0, -1, {}).meters);
    noteEditor.setHasLayers(index >= 4, selectedLayer);
    noteEditor.open(palette::names[index], selectedLayer == 0 ? base.melody : base.harmony, shown.edits[slot],
                    editHistory[slot], base.ticksPerQuarter, endTick, limit,
        [this, slot, index](khord::NoteEdit edit)
        {
            const auto result = processor.changePalette([&](auto& state) { state.edits[slot] = std::move(edit); });
            refresh(processor.readPalette(), false);
            const auto& edited = cards[index]->clip;
            noteEditor.setTimelineEnd(std::max({1, noteEnd(edited.melody), noteEnd(edited.harmony)}));
            if (result.failed()) report(result.getErrorMessage(), true);
        });
}

void PalettePanel::paint(juce::Graphics& g)
{
    g.setColour(screen);
    g.fillRoundedRectangle(dropBounds.toFloat(), 6);
    g.setColour(dragOver ? teal : ivory.withAlpha(0.23f));
    g.drawRoundedRectangle(dropBounds.toFloat().reduced(0.5f), 6, dragOver ? 2.0f : 1.0f);
}

void PalettePanel::resized()
{
    auto area = getLocalBounds();
    dropBounds = area.removeFromTop(80);
    auto source = dropBounds.reduced(14, 12);
    auto actions = source.removeFromRight(190).withSizeKeepingCentre(190, 32);
    clear.setBounds(actions.removeFromRight(58));
    actions.removeFromRight(gap);
    browseButton.setBounds(actions);
    title.setBounds(source.removeFromTop(32));
    summary.setBounds(source.withTrimmedRight(gap));
    area.removeFromTop(12);
    auto fields = area.removeFromTop(54);
    const auto distribute = [](juce::Rectangle<int> field, juce::Label& caption, juce::ComboBox& menu)
    {
        caption.setBounds(field.removeFromTop(20));
        menu.setBounds(field.removeFromTop(30));
    };
    const int fieldWidth = std::min(230, (fields.getWidth() - 2 * gap) / 3);
    distribute(fields.removeFromLeft(fieldWidth), tonicLabel, tonic);
    fields.removeFromLeft(gap);
    distribute(fields.removeFromLeft(fieldWidth), chordLabel, chordBeats);
    fields.removeFromLeft(gap);
    distribute(fields.removeFromLeft(fieldWidth), pivotLabel, pivot);

    auto transport = area.removeFromTop(32);
    playback.setBounds(transport);
    status.setBounds(area.removeFromBottom(24));
    if (selected >= 0) noteEditor.setBounds(area.removeFromBottom(270).withTrimmedTop(8));
    const int rowHeight = (area.getHeight() - 2 * 26 - gap) / 2;
    for (std::size_t row = 0; row < 2; ++row)
    {
        (row == 0 ? transformsLabel : harmoniesLabel).setBounds(area.removeFromTop(26));
        auto rowBounds = area.removeFromTop(rowHeight);
        for (std::size_t column = 0; column < 4; ++column)
        {
            const auto columnsLeft = static_cast<int>(4 - column);
            const auto width = (rowBounds.getWidth() - (columnsLeft - 1) * gap) / columnsLeft;
            cards[row * 4 + column]->setBounds(rowBounds.removeFromLeft(width));
            rowBounds.removeFromLeft(gap);
        }
        if (row == 0) area.removeFromTop(gap);
    }
}

bool PalettePanel::isInterestedInFileDrag(const juce::StringArray& files)
{
    if (files.size() != 1) return false;
    const juce::File file(files[0]);
    const auto dir = dragDirectory.lock();
    return file.hasFileExtension(".mid;.midi") && (!dir || !file.isAChildOf(dir->file));
}

void PalettePanel::fileDragEnter(const juce::StringArray& files, int, int)
{
    dragOver = isInterestedInFileDrag(files);
    repaint();
}

void PalettePanel::fileDragExit(const juce::StringArray&)
{
    dragOver = false;
    repaint();
}

void PalettePanel::filesDropped(const juce::StringArray& files, int, int)
{
    fileDragExit(files);
    if (isInterestedInFileDrag(files)) load(juce::File(files[0]));
}

void PalettePanel::browse()
{
    chooser = std::make_unique<juce::FileChooser>("Open a MIDI melody", juce::File{}, "*.mid;*.midi");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<PalettePanel>(this)](const juce::FileChooser& selection)
        {
            if (safe && selection.getResult() != juce::File{}) safe->load(selection.getResult());
        });
}

void PalettePanel::load(const juce::File& file)
{
    std::shared_ptr<const palette::Source> source;
    if (const auto result = palette::loadSource(file, source); result.failed())
    {
        report(result.getErrorMessage(), true);
        return;
    }
    const auto result = processor.changePalette([&](auto& state) { state.source = std::move(source); state.edits = {}; });
    refresh(processor.readPalette());
    if (result.failed()) report(result.getErrorMessage(), true);
}

void PalettePanel::changeSettings()
{
    const auto result = processor.changePalette([&](auto& state)
    {
        state.options = {tonic.getSelectedId() - 2, chordBeats.getSelectedId(), pivot.getSelectedId() == 2};
    });
    refresh(processor.readPalette());
    if (result.failed()) report(result.getErrorMessage(), true);
}

juce::String PalettePanel::filename(std::size_t index) const
{
    const auto stem = shown.source->name.upToLastOccurrenceOf(".", false, false).substring(0, 140);
    return juce::File::createLegalFileName(stem + " - " + palette::names[index]) + ".mid";
}

bool PalettePanel::write(std::size_t index, juce::MemoryOutputStream& bytes)
{
    if (!shown.source) return false;
    const int root = shown.options.tonic < 0 ? shown.source->tonic : shown.options.tonic;
    return palette::writeClip(bytes, *shown.source, cards[index]->clip, palette::variations[index], root);
}

void PalettePanel::refreshRouting()
{
    playback.setRouting(shown.routing);
    for (std::size_t i = 0; i < cards.size(); ++i)
        cards[i]->setRouting(shown.channel(i, 0), i >= 4 ? shown.channel(i, 1) : 0);
}

void PalettePanel::changeRouting(const std::function<void(palette::State&)>& change)
{
    const auto result = processor.changePalette(change);
    refresh(processor.readPalette());
    if (result.failed()) report(result.getErrorMessage(), true);
}

void PalettePanel::togglePlayback(std::size_t index)
{
    auto& player = processor.midiPreview();
    const auto current = player.intent();
    if (current.source != static_cast<int>(index) || current.mode == preview::Mode::stopped)
        play(index);
    else if (current.mode == preview::Mode::playing) player.pause();
    else player.resume();
    updatePlayback(player.intent());
}

void PalettePanel::play(std::size_t index, int tick, preview::Mode mode)
{
    const auto& clip = cards[index]->clip;
    if (!shown.source || (clip.melody.empty() && clip.harmony.empty())) return;
    processor.midiPreview().play(preview::prepare(shown.source->sketch, clip.ticksPerQuarter, 0,
        static_cast<int>(index), {{clip.melody, shown.channel(index, 0)}, {clip.harmony, shown.channel(index, 1)}}),
        false, tick, mode);
}

void PalettePanel::updatePlayback(preview::Position next)
{
    position = next.source >= 0 && next.source < static_cast<int>(cards.size()) ? next : preview::Position{};
    playback.setPosition(position);
    noteEditor.setPosition(position.source == selected ? position : preview::Position{});
    for (std::size_t i = 0; i < cards.size(); ++i)
        cards[i]->setPosition(position.source == static_cast<int>(i) ? position : preview::Position{});
}

void PalettePanel::save(std::size_t index)
{
    juce::MemoryOutputStream bytes;
    if (!write(index, bytes))
    {
        report("Could not create the MIDI export.", true);
        return;
    }
    const auto target = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(filename(index));
    chooser = std::make_unique<juce::FileChooser>("Save variation MIDI", target, "*.mid;*.midi");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                         | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<PalettePanel>(this), data = bytes.getMemoryBlock()]
        (const juce::FileChooser& selection)
        {
            if (!safe) return;
            auto file = selection.getResult();
            if (file == juce::File{}) return;
            if (!file.hasFileExtension(".mid;.midi")) file = file.withFileExtension(".mid");
            if (file.replaceWithData(data.getData(), data.getSize())) safe->report("Saved " + file.getFileName() + ".");
            else safe->report("Could not write " + file.getFileName() + ".", true);
        });
}

void PalettePanel::drag(std::size_t index, juce::Component& source)
{
    if (!shown.source) return;
    const auto dir = processor.paletteDragDirectory();
    dragDirectory = dir;
    auto& file = cards[index]->exportFile;
    if (!file.existsAsFile())
    {
        juce::MemoryOutputStream bytes;
        if (dir->file.createDirectory().failed() || !write(index, bytes))
        {
            report("Could not prepare the MIDI drag file. Use Save to export it.", true);
            return;
        }
        auto next = dir->file.getNonexistentChildFile(filename(index).dropLastCharacters(4), ".mid", false);
        if (!next.replaceWithData(bytes.getData(), bytes.getDataSize()))
        {
            report("Could not write the MIDI drag file. Use Save to export it.", true);
            return;
        }
        file = std::move(next);
    }
    if (!source.getPeer() || !juce::DragAndDropContainer::performExternalDragDropOfFiles({file.getFullPathName()}, false, &source,
                                                                   [dir] { (void) dir; }))
        report("Could not start the MIDI drag. Use Save to export it.", true);
}

void PalettePanel::report(const juce::String& text, bool error)
{
    status.setText(text, juce::dontSendNotification);
    status.setTooltip(text);
    status.setColour(juce::Label::textColourId, error ? amber : ivory);
}

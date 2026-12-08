#include "PresetPanel.h"

PresetPanel::PresetPanel(PerformanceProcessor& p) : processor(p)
{
    const juce::Colour text(0xffe6d9bd);
    for (auto* field : {&filter, &name})
    {
        field->setColour(juce::TextEditor::textColourId, text);
        field->setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff1e2021));
        field->setColour(juce::TextEditor::outlineColourId, text.withAlpha(0.45f));
        addAndMakeVisible(*field);
    }
    filter.setName("Search presets");
    filter.setTextToShowWhenEmpty("Search presets", text.withAlpha(0.7f));
    filter.onTextChange = [this] { applyFilter(); };
    name.setName("Preset name");
    name.setInputRestrictions(64);
    name.setTextToShowWhenEmpty("Preset name", text.withAlpha(0.7f));
    name.setText(processor.presetState().preset.name, false);
    list.setName("Saved presets");
    list.setModel(this);
    list.setRowHeight(31);
    list.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff252728));
    addAndMakeVisible(list);
    status.setColour(juce::Label::textColourId, text);
    addAndMakeVisible(status);

    setup(recallButton, "Recall", "Load the selected preset.", [this] { requestRecall(); });
    setup(saveButton, "Save", "Overwrite the current preset with the current settings.", [this] { save(false); });
    setup(copyButton, "Save as", "Create a preset with the entered name.", [this] { save(true); });
    setup(renameButton, "Rename", "Rename the selected preset without changing its saved settings.", [this] { rename(); });
    setup(deleteButton, "Delete", "Delete the selected preset after confirmation.", [this] { requestDelete(); });
    setup(importButton, "Import", "Import a Khord preset file.", [this] { importFile(); });
    setup(exportButton, "Export", "Export the current settings to a Khord preset file.", [this] { exportFile(); });
}

PresetPanel::~PresetPanel() { list.setModel(nullptr); }

void PresetPanel::setup(juce::TextButton& button, const char* label, const char* help, std::function<void()> action)
{
    button.setButtonText(label);
    button.setName(label);
    button.setTooltip(help);
    button.onClick = std::move(action);
    addAndMakeVisible(button);
}

void PresetPanel::refresh()
{
    const auto active = processor.presetState();
    filter.clear();
    applyFilter(active.id);
    name.setText(active.preset.name, false);
    status.setText(shown.empty() ? "No saved presets. Enter a name and choose Save as." : juce::String{},
                   juce::dontSendNotification);
}

void PresetPanel::applyFilter(const juce::String& select)
{
    shown.clear();
    const auto search = filter.getText().trim();
    for (auto& record : library.list())
        if (record.preset.name.containsIgnoreCase(search)) shown.push_back(std::move(record));
    list.deselectAllRows();
    list.updateContent();
    for (std::size_t row = 0; row < shown.size(); ++row)
        if (shown[row].id == select) list.selectRow(static_cast<int>(row));
    selectedRowsChanged(list.getSelectedRow());
}

int PresetPanel::getNumRows() { return static_cast<int>(shown.size()); }

const khord::presets::Record* PresetPanel::selected() const noexcept
{
    const int row = list.getSelectedRow();
    return row >= 0 && static_cast<std::size_t>(row) < shown.size() ? &shown[static_cast<std::size_t>(row)] : nullptr;
}

void PresetPanel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool active)
{
    if (row < 0 || row >= getNumRows()) return;
    g.fillAll(active ? juce::Colour(0xff1b5149) : juce::Colour(row % 2 == 0 ? 0xff353637 : 0xff292a2b));
    g.setColour(juce::Colour(0xffe6d9bd));
    g.setFont(juce::Font(juce::FontOptions(15.0f)));
    g.drawFittedText(shown[static_cast<std::size_t>(row)].preset.name, 10, 0, width - 20, height,
                     juce::Justification::centredLeft, 1);
}

void PresetPanel::selectedRowsChanged(int)
{
    const auto* record = selected();
    const bool found = record != nullptr;
    for (auto* button : {&recallButton, &renameButton, &deleteButton}) button->setEnabled(found);
    if (found) name.setText(record->preset.name, false);
}

void PresetPanel::listBoxItemDoubleClicked(int, const juce::MouseEvent&) { requestRecall(); }

void PresetPanel::resized()
{
    auto area = getLocalBounds();
    filter.setBounds(area.removeFromTop(34));
    area.removeFromTop(8);
    list.setBounds(area.removeFromTop(std::max(80, area.getHeight() - 123)));
    area.removeFromTop(8);
    name.setBounds(area.removeFromTop(34));
    area.removeFromTop(6);
    auto buttons = area.removeFromTop(32);
    const auto width = buttons.getWidth() / 7;
    for (auto* button : {&recallButton, &saveButton, &copyButton, &renameButton, &deleteButton, &importButton, &exportButton})
        button->setBounds(buttons.removeFromLeft(width).withTrimmedRight(6));
    status.setBounds(area.removeFromTop(36));
}

void PresetPanel::report(const juce::Result& result, const juce::String& success)
{
    status.setText(result.wasOk() ? success : result.getErrorMessage(), juce::dontSendNotification);
}

void PresetPanel::save(bool copy)
{
    const auto state = processor.presetState();
    const bool creating = copy || state.id.isEmpty();
    khord::presets::Record record {creating ? juce::Uuid().toString() : state.id, state.preset};
    if (creating) record.preset.name = name.getText().trim();
    const auto result = library.save(record, creating);
    if (result.wasOk())
    {
        processor.markSaved(record);
        filter.clear();
        applyFilter(record.id);
    }
    report(result, "Preset saved.");
}

void PresetPanel::rename()
{
    const auto* item = selected();
    if (item == nullptr) return;
    auto record = *item;
    record.preset.name = name.getText().trim();
    const auto result = library.save(record, false);
    if (result.wasOk())
    {
        const auto state = processor.presetState();
        if (state.id == record.id)
        {
            // Update the display name without replacing the current in-memory edits.
            processor.markSaved(record);
        }
        filter.clear();
        applyFilter(record.id);
    }
    report(result, "Preset renamed.");
}

void PresetPanel::confirm(const juce::String& title, const juce::String& prompt, std::function<void()> action)
{
    juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::WarningIcon)
        .withTitle(title).withMessage(prompt).withButton("Continue").withButton("Cancel").withAssociatedComponent(this),
        [safe = juce::Component::SafePointer<PresetPanel>(this), action = std::move(action)](int button)
        { if (safe != nullptr && button == 1) action(); });
}

void PresetPanel::requestDelete()
{
    const auto* item = selected();
    if (item == nullptr) return;
    confirm("Delete preset", "Delete " + item->preset.name + " from the library?", [this, id = item->id]
    {
        const auto result = library.remove(id);
        if (result.wasOk())
        {
            processor.detachPreset(id);
            applyFilter();
        }
        report(result, "Preset deleted.");
    });
}

void PresetPanel::requestRecall()
{
    const auto* item = selected();
    if (item == nullptr) return;
    auto action = [this, record = *item]
    {
        processor.recallPreset(record);
        name.setText(record.preset.name, false);
        report(juce::Result::ok(), "Recall complete.");
    };
    if (processor.presetState().dirty)
        confirm("Unsaved preset edits", "Discard the current edits and recall the selected preset?", std::move(action));
    else action();
}

void PresetPanel::importFile()
{
    chooser = std::make_unique<juce::FileChooser>("Import Khord preset", juce::File{}, "*.khord");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<PresetPanel>(this)](const juce::FileChooser& selection)
        {
            if (safe == nullptr || selection.getResult() == juce::File{}) return;
            khord::presets::Record record {juce::Uuid().toString(), {}};
            auto result = khord::presets::readPreset(selection.getResult(), record.preset);
            if (result.wasOk()) result = safe->library.save(record, true);
            if (result.wasOk())
            {
                safe->filter.clear();
                safe->applyFilter(record.id);
            }
            safe->report(result, "Preset imported. Choose Recall to load it.");
        });
}

void PresetPanel::exportFile()
{
    const auto preset = processor.presetState().preset;
    const auto shortName = juce::File::createLegalFileName(preset.name).trim();
    const auto suggested = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile((shortName.isNotEmpty() ? shortName : "Khord") + ".khord");
    chooser = std::make_unique<juce::FileChooser>("Export Khord preset", suggested, "*.khord");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<PresetPanel>(this), preset](const juce::FileChooser& selection)
        {
            if (safe == nullptr || selection.getResult() == juce::File{}) return;
            auto file = selection.getResult();
            if (!file.hasFileExtension("khord")) file = file.withFileExtension("khord");
            safe->report(khord::presets::writePreset(file, preset), "Preset exported.");
        });
}

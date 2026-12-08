#pragma once

#include "PerformanceProcessor.h"

class PresetPanel final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetPanel(PerformanceProcessor&);
    ~PresetPanel() override;
    void refresh();
    void resized() override;

private:
    int getNumRows() override;
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void selectedRowsChanged(int) override;
    void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override;
    void setup(juce::TextButton&, const char*, const char*, std::function<void()>);
    void report(const juce::Result&, const juce::String&);
    const khord::presets::Record* selected() const noexcept;
    void applyFilter(const juce::String& select = {});
    void save(bool copy);
    void rename();
    void requestDelete();
    void requestRecall();
    void importFile();
    void exportFile();
    void confirm(const juce::String& title, const juce::String& prompt, std::function<void()>);

    PerformanceProcessor& processor;
    khord::presets::Library library;
    std::vector<khord::presets::Record> shown;
    juce::TextEditor filter, name;
    juce::ListBox list;
    juce::Label status;
    juce::TextButton recallButton, saveButton, copyButton, renameButton, deleteButton, importButton, exportButton;
    std::unique_ptr<juce::FileChooser> chooser;
};

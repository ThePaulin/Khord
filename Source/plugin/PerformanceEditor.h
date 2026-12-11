#pragma once

#include "PerformanceProcessor.h"

class PerformanceEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PerformanceEditor(PerformanceProcessor&);
    ~PerformanceEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

private:
    void timerCallback() override;
    void savePendingSize();
    class Interface;
    PerformanceProcessor& khordProcessor;
    std::unique_ptr<Interface> ui;
    juce::Point<int> lastSize;
    juce::Optional<juce::uint32> lastResizeTime;
};

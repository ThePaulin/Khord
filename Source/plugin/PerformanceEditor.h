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
    class Interface;
    std::unique_ptr<Interface> ui;
};

#pragma once

#include "MidiPreview.h"
#include <juce_gui_basics/juce_gui_basics.h>

class PreviewControls final : public juce::Component
{
public:
    explicit PreviewControls(khord::preview::Player&);
    void setRouting(const khord::preview::Routing&);
    void setPosition(khord::preview::Position);
    void resized() override;
    std::function<void(bool perVoice, int channel)> routingChanged;

    static void fillChannels(juce::ComboBox&, const juce::String& name);

private:
    khord::preview::Player& player;
    juce::ComboBox routing, shared;
    juce::TextButton pause, stop;
    juce::Label sharedLabel, position;
};

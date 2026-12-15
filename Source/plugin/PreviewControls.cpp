#include "PreviewControls.h"

namespace preview = khord::preview;

PreviewControls::PreviewControls(preview::Player& p) : player(p)
{
    routing.addItem("Shared Preview", 1);
    routing.addItem("Per-Voice Routing", 2);
    routing.setTitle("Preview routing");
    routing.setName("Preview routing");
    fillChannels(shared, "Shared preview MIDI channel");
    sharedLabel.setText("Ch", juce::dontSendNotification);
    sharedLabel.setColour(juce::Label::textColourId, juce::Colour(0xffe6d9bd));
    sharedLabel.setJustificationType(juce::Justification::centred);
    sharedLabel.setBorderSize({0, 0, 0, 0});
    const auto changed = [this]
    {
        if (routingChanged) routingChanged(routing.getSelectedId() == 2, shared.getSelectedId());
    };
    routing.onChange = changed;
    shared.onChange = changed;
    stop.setName("Stop MIDI preview");
    stop.setButtonText("Stop");
    stop.onClick = [this] { player.stop(); };
    position.setName("Preview bar and beat");
    position.setColour(juce::Label::textColourId, juce::Colour(0xffffb340));
    position.setJustificationType(juce::Justification::centredLeft);
    for (auto* control : std::array<juce::Component*, 5>{&routing, &sharedLabel, &shared, &stop, &position})
        addAndMakeVisible(*control);
    setPosition({});
}

void PreviewControls::fillChannels(juce::ComboBox& menu, const juce::String& name)
{
    menu.setName(name);
    menu.setTitle(name);
    for (int channel = 1; channel <= 16; ++channel)
        menu.addItem(juce::String(channel), channel);
}

void PreviewControls::setRouting(const preview::Routing& value)
{
    routing.setSelectedId(value.perVoice ? 2 : 1, juce::dontSendNotification);
    shared.setSelectedId(value.shared, juce::dontSendNotification);
    shared.setVisible(!value.perVoice);
    sharedLabel.setVisible(!value.perVoice);
    resized();
}

void PreviewControls::setPosition(preview::Position value)
{
    const bool active = value.mode != preview::Mode::stopped;
    stop.setEnabled(active);
    position.setText(active ? preview::positionText(value) : juce::String{}, juce::dontSendNotification);
}

void PreviewControls::resized()
{
    auto area = getLocalBounds().reduced(0, 2);
    routing.setBounds(area.removeFromLeft(145).withTrimmedRight(5));
    if (shared.isVisible())
    {
        sharedLabel.setBounds(area.removeFromLeft(22));
        shared.setBounds(area.removeFromLeft(58).withTrimmedRight(4));
    }
    stop.setBounds(area.removeFromLeft(56).withTrimmedRight(6));
    position.setBounds(area);
}

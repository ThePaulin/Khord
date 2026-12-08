#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "engine/TriadProbe.h"
#include <atomic>

class KhordProcessor final : public juce::AudioProcessor
{
public:
    KhordProcessor();
    const juce::String getName() const override { return "Khord Routing Probe"; }
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Routing probe"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

private:
    void writeOutput(juce::MidiBuffer&);
    khord::TriadProbe engine;
    khord::TriadProbe::Output output;
    std::atomic<bool> panicPending { false };
    bool wasPlaying = false;
    static_assert(std::atomic<bool>::is_always_lock_free);
};

#include "PluginProcessor.h"
#include <cstring>

KhordProcessor::KhordProcessor()
    : AudioProcessor(BusesProperties().withOutput("Silent output", juce::AudioChannelSet::stereo(), true))
{}

void KhordProcessor::prepareToPlay(double, int) { panicPending.store(true); }
void KhordProcessor::releaseResources() { panicPending.store(true); }
void KhordProcessor::reset() { panicPending.store(true); }

bool KhordProcessor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    return layout.getMainInputChannelSet().isDisabled()
        && layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void KhordProcessor::writeOutput(juce::MidiBuffer& midi)
{
    // Pinned JUCE VST3 wrapper reserves 2048 bytes before processing. Our maximum
    // 195 short events occupy 1755 bytes. No swap transfers that capacity away.
    midi.clear();
    for (std::size_t i = 0; i < output.size; ++i)
    {
        const auto& e = output.events[i];
        const std::uint8_t bytes[] { e.status, e.note, e.velocity };
        midi.addEvent(bytes, 3, e.sample);
    }
}

void KhordProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    audio.clear();
    bool panic = panicPending.exchange(false);
    if (auto* playhead = getPlayHead())
        if (const auto position = playhead->getPosition())
        {
            const auto playing = position->getIsPlaying();
            panic = panic || (wasPlaying && !playing);
            wasPlaying = playing;
        }

    // No event can be returned in a zero-length block. Preserve a pending flush.
    if (audio.getNumSamples() == 0)
    {
        midi.clear();
        panicPending.store(true);
        return;
    }
    std::array<khord::Event, khord::TriadProbe::maxInputEvents> input {};
    std::size_t count = 0;
    for (const auto metadata : midi)
    {
        if (count == input.size()) { ++count; break; }
        // Read metadata directly: constructing a MidiMessage for SysEx can allocate.
        khord::Event event;
        event.sample = juce::jlimit(0, audio.getNumSamples() - 1, metadata.samplePosition);
        if (metadata.numBytes == 3)
            event = { event.sample, metadata.data[0], metadata.data[1], metadata.data[2] };
        input[count++] = event;
    }
    engine.process(input.data(), count, output, panic);
    writeOutput(midi);
}

void KhordProcessor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    audio.clear();
    if (audio.getNumSamples() == 0) { midi.clear(); panicPending.store(true); return; }
    engine.process(nullptr, 0, output, true);
    writeOutput(midi);
}

void KhordProcessor::getStateInformation(juce::MemoryBlock& state)
{
    // Probe version marker only: never persist held triggers or sounding notes.
    const char marker[] = "KHR1";
    state.replaceAll(marker, 4);
}

void KhordProcessor::setStateInformation(const void* data, int size)
{
    if (size == 4 && data != nullptr && std::memcmp(data, "KHR1", 4) == 0)
        panicPending.store(true);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KhordProcessor(); }

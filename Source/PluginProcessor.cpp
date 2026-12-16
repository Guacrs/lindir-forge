// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

namespace lindirf
{

LindirForgeAudioProcessor::LindirForgeAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this)
{
    // Report a latency before the host prepares us, so a host that reads it
    // early still sees the right figure at 48 kHz.
    engine.prepare(48000.0, 2);
    setLatencySamples(engine.getLatencySamples());
}

ForgeSettings LindirForgeAudioProcessor::settingsFromState() const noexcept
{
    ForgeSettings settings;
    settings.style = state.getStyle();
    settings.drive = state.getDrive();
    settings.punish = state.isPunish();
    settings.lowCutHz = state.getLowCutHz();
    settings.thump = state.isThump();
    settings.tone = state.getTone();
    settings.highCutHz = state.getHighCutHz();
    settings.steep = state.isSteep();
    settings.outputDb = state.getOutputDb();
    settings.autoGain = state.isAutoGain();
    settings.mix = state.getMix();
    settings.quality = state.getQualityIndex();
    settings.bypass = state.isBypassed();
    return settings;
}

void LindirForgeAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    // The engine works in fixed 32-sample steps, so the block size does not
    // matter to it. Filters are redesigned for the rate here, off the audio
    // thread.
    engine.setSettings(settingsFromState(), true);
    engine.prepare(sampleRate, juce::jmax(1, getTotalNumOutputChannels()));
    engine.setSettings(settingsFromState(), true);
    snapPending.store(false);
    setLatencySamples(engine.getLatencySamples());
}

void LindirForgeAudioProcessor::releaseResources() {}

void LindirForgeAudioProcessor::reset()
{
    engine.reset();
}

bool LindirForgeAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();

    if (input != output)
        return false;

    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

void LindirForgeAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ignoreUnused(midi);
    juce::ScopedNoDenormals noDenormals;

    const int channels = juce::jmin(buffer.getNumChannels(), getTotalNumOutputChannels(), ForgeEngine::maxChannels);

    for (int channel = getTotalNumInputChannels(); channel < buffer.getNumChannels(); ++channel)
        buffer.clear(channel, 0, buffer.getNumSamples());

    engine.setSettings(settingsFromState(), snapPending.exchange(false));
    engine.process(buffer.getArrayOfWritePointers(), channels, buffer.getNumSamples());
}

juce::AudioProcessorEditor* LindirForgeAudioProcessor::createEditor()
{
    return new PluginEditor(*this);
}

void LindirForgeAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void LindirForgeAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        state.replaceState(juce::ValueTree::fromXml(*xml));
        snapPending.store(true);
    }
}

juce::AudioProcessorParameter* LindirForgeAudioProcessor::getBypassParameter() const
{
    return state.apvts.getParameter(ParameterIDs::bypass);
}

} // namespace lindirf

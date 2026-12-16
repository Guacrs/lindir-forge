// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "DSP/ForgeEngine.h"
#include "State/PluginState.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace lindirf
{

class LindirForgeAudioProcessor : public juce::AudioProcessor
{
public:
    LindirForgeAudioProcessor();
    ~LindirForgeAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Lindir Forge"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    PluginState& getState() noexcept { return state; }
    const PluginState& getState() const noexcept { return state; }
    ForgeEngine& getEngine() noexcept { return engine; }

    ForgeSettings settingsFromState() const noexcept;

private:
    PluginState state;
    ForgeEngine engine;

    // Set by setStateInformation on the message thread; the audio thread
    // jumps to the loaded settings at the start of its next block.
    std::atomic<bool> snapPending { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LindirForgeAudioProcessor)
};

} // namespace lindirf

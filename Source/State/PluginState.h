// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ParameterIDs.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace lindirf
{

// Parameters and the session tree. Reads are lock-free atomics, safe on the
// audio thread.
class PluginState
{
public:
    explicit PluginState(juce::AudioProcessor& processor);

    juce::AudioProcessorValueTreeState apvts;

    Style getStyle() const noexcept;
    float getDrive() const noexcept;      // 0..10
    bool isPunish() const noexcept;
    float getLowCutHz() const noexcept;   // 0 when off
    bool isThump() const noexcept;
    float getTone() const noexcept;       // -10..10
    float getHighCutHz() const noexcept;  // 0 when off
    bool isSteep() const noexcept;
    float getOutputDb() const noexcept;
    bool isAutoGain() const noexcept;
    float getMix() const noexcept;        // 0..1
    int getQualityIndex() const noexcept; // 0: 2x, 1: 4x, 2: 8x
    bool isBypassed() const noexcept;

    juce::ValueTree copyState();
    void replaceState(const juce::ValueTree& state);

    static juce::String lowCutText(float hz);
    static juce::String highCutText(float hz);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static int choiceIndex(const std::atomic<float>* value, int count) noexcept;
    static bool flag(const std::atomic<float>* value) noexcept;

    std::atomic<float>* style = nullptr;
    std::atomic<float>* drive = nullptr;
    std::atomic<float>* punish = nullptr;
    std::atomic<float>* lowCut = nullptr;
    std::atomic<float>* thump = nullptr;
    std::atomic<float>* tone = nullptr;
    std::atomic<float>* highCut = nullptr;
    std::atomic<float>* steep = nullptr;
    std::atomic<float>* output = nullptr;
    std::atomic<float>* autoGain = nullptr;
    std::atomic<float>* mix = nullptr;
    std::atomic<float>* quality = nullptr;
    std::atomic<float>* bypass = nullptr;
};

} // namespace lindirf

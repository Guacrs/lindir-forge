// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "PluginState.h"

#include <cmath>

namespace lindirf
{
namespace
{
juce::StringArray names(const char* const* list, int count)
{
    juce::StringArray result;

    for (int index = 0; index < count; ++index)
        result.add(list[index]);

    return result;
}

juce::String decimals(float value, int places)
{
    return juce::String(value, places);
}
} // namespace

PluginState::PluginState(juce::AudioProcessor& processor)
    : apvts(processor, nullptr, "LindirForge", createParameterLayout())
{
    style = apvts.getRawParameterValue(ParameterIDs::style);
    drive = apvts.getRawParameterValue(ParameterIDs::drive);
    punish = apvts.getRawParameterValue(ParameterIDs::punish);
    lowCut = apvts.getRawParameterValue(ParameterIDs::lowCut);
    thump = apvts.getRawParameterValue(ParameterIDs::thump);
    tone = apvts.getRawParameterValue(ParameterIDs::tone);
    highCut = apvts.getRawParameterValue(ParameterIDs::highCut);
    steep = apvts.getRawParameterValue(ParameterIDs::steep);
    output = apvts.getRawParameterValue(ParameterIDs::output);
    autoGain = apvts.getRawParameterValue(ParameterIDs::autoGain);
    mix = apvts.getRawParameterValue(ParameterIDs::mix);
    quality = apvts.getRawParameterValue(ParameterIDs::quality);
    bypass = apvts.getRawParameterValue(ParameterIDs::bypass);

    apvts.state.setProperty("schemaVersion", schemaVersion, nullptr);
}

juce::String PluginState::lowCutText(float hz)
{
    if (hz < lowCutOffBelow)
        return "Off";

    return hz < 100.0f ? decimals(hz, 0) + " Hz" : juce::String(juce::roundToInt(hz)) + " Hz";
}

juce::String PluginState::highCutText(float hz)
{
    if (hz > highCutOffAbove)
        return "Off";

    return hz < 10000.0f ? decimals(hz / 1000.0f, 1) + " kHz" : decimals(hz / 1000.0f, 1) + " kHz";
}

juce::AudioProcessorValueTreeState::ParameterLayout PluginState::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> parameters;

    parameters.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { ParameterIDs::style, 1 }, "Style", names(styleNames, styleCount), styleDefaultIndex));

    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { ParameterIDs::drive, 1 }, "Drive",
        juce::NormalisableRange<float> { driveMin, driveMax, 0.01f }, driveDefault,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(
            [](float value, int) { return juce::String(value, 1); })));

    parameters.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { ParameterIDs::punish, 1 }, "Punish", false));

    juce::NormalisableRange<float> lowRange { lowCutMin, lowCutMax, 0.1f };
    lowRange.setSkewForCentre(120.0f);
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { ParameterIDs::lowCut, 1 }, "Low Cut", lowRange, lowCutDefault,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float value, int) { return lowCutText(value); })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.trim().equalsIgnoreCase("off") ? lowCutMin : text.getFloatValue();
            })));

    parameters.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { ParameterIDs::thump, 1 }, "Thump", false));

    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { ParameterIDs::tone, 1 }, "Tone",
        juce::NormalisableRange<float> { toneMin, toneMax, 0.01f }, 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float value, int) {
            if (std::abs(value) < 0.05f)
                return juce::String("Flat");
            return (value < 0.0f ? "Dark " : "Bright ") + juce::String(std::abs(value), 1);
        })));

    juce::NormalisableRange<float> highRange { highCutMin, highCutMax, 1.0f };
    highRange.setSkewForCentre(5000.0f);
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { ParameterIDs::highCut, 1 }, "High Cut", highRange, highCutDefault,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float value, int) { return highCutText(value); })
            .withValueFromStringFunction([](const juce::String& text) {
                if (text.trim().equalsIgnoreCase("off"))
                    return highCutMax;
                const float number = text.getFloatValue();
                return text.containsIgnoreCase("k") ? number * 1000.0f : number;
            })));

    parameters.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { ParameterIDs::steep, 1 }, "Steep", false));

    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { ParameterIDs::output, 1 }, "Output",
        juce::NormalisableRange<float> { outputMin, outputMax, 0.1f }, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    parameters.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { ParameterIDs::autoGain, 1 }, "Auto", true));

    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { ParameterIDs::mix, 1 }, "Mix",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    parameters.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { ParameterIDs::quality, 1 }, "Quality", names(qualityNames, qualityCount),
        qualityDefaultIndex));

    parameters.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { ParameterIDs::bypass, 1 }, "Bypass", false));

    return { parameters.begin(), parameters.end() };
}

int PluginState::choiceIndex(const std::atomic<float>* value, int count) noexcept
{
    const int index = static_cast<int>(std::lround(value->load(std::memory_order_relaxed)));
    return juce::jlimit(0, count - 1, index);
}

bool PluginState::flag(const std::atomic<float>* value) noexcept
{
    return value->load(std::memory_order_relaxed) >= 0.5f;
}

Style PluginState::getStyle() const noexcept { return static_cast<Style>(choiceIndex(style, styleCount)); }
float PluginState::getDrive() const noexcept { return juce::jlimit(driveMin, driveMax, drive->load(std::memory_order_relaxed)); }
bool PluginState::isPunish() const noexcept { return flag(punish); }

float PluginState::getLowCutHz() const noexcept
{
    const float hz = lowCut->load(std::memory_order_relaxed);
    return hz < lowCutOffBelow ? 0.0f : juce::jmin(hz, lowCutMax);
}

bool PluginState::isThump() const noexcept { return flag(thump); }
float PluginState::getTone() const noexcept
{
    // Rounded to 0.01 so the centre reads exactly 0 after the host's
    // normalised round trip, whatever the platform's float rounding.
    const float value = std::round(tone->load(std::memory_order_relaxed) * 100.0f) / 100.0f;
    return juce::jlimit(toneMin, toneMax, value);
}

float PluginState::getHighCutHz() const noexcept
{
    const float hz = highCut->load(std::memory_order_relaxed);
    return hz > highCutOffAbove ? 0.0f : juce::jmax(hz, highCutMin);
}

bool PluginState::isSteep() const noexcept { return flag(steep); }

// Output moves in 0.1 dB steps. Rounding the value read back to that step
// removes the float error of the range's snapping, so 0 dB is exactly 0.
float PluginState::getOutputDb() const noexcept
{
    return std::round(output->load(std::memory_order_relaxed) * 10.0f) / 10.0f;
}

bool PluginState::isAutoGain() const noexcept { return flag(autoGain); }

float PluginState::getMix() const noexcept
{
    const float percent = std::round(mix->load(std::memory_order_relaxed) * 10.0f) / 10.0f;
    return juce::jlimit(0.0f, 1.0f, percent / 100.0f);
}

int PluginState::getQualityIndex() const noexcept { return choiceIndex(quality, qualityCount); }
bool PluginState::isBypassed() const noexcept { return flag(bypass); }

juce::ValueTree PluginState::copyState()
{
    auto copy = apvts.copyState();
    copy.setProperty("schemaVersion", schemaVersion, nullptr);
    return copy;
}

void PluginState::replaceState(const juce::ValueTree& state)
{
    if (! state.isValid() || ! state.hasType(apvts.state.getType()))
        return;

    apvts.replaceState(state);
    apvts.state.setProperty("schemaVersion", schemaVersion, nullptr);
}

} // namespace lindirf

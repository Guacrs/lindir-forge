// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ForgeLook.h"
#include "PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace lindirf
{

// The forge window: the current style's curve, the band of it the signal is
// using right now, and coals that brighten with the heat.
class ForgeWindow : public juce::Component
{
public:
    void setState(Style style, float heatDb, float driveDb) noexcept;
    void paint(juce::Graphics&) override;

private:
    Style style = Style::reel;
    float heat = -100.0f;
    float drive = 0.0f;
};

// Harmonics 2 to 8 for the level the curve is seeing.
class HarmonicStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setState(Style style, float heatDb);
    void paint(juce::Graphics&) override;
    const std::array<float, 7>& getLevels() const noexcept { return levels; }

private:
    std::array<float, 7> levels {};
};

// Horizontal panel: Drive and Punish on the left with a heat ring, the forge
// window and harmonic strip in the middle, the filters and output section on
// the right, the five styles across the top. Vector drawn, scales with the
// window.
class PluginEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int baseWidth = 820;
    static constexpr int baseHeight = 470;
    static constexpr int frameRate = 30;

    explicit PluginEditor(LindirForgeAudioProcessor&);
    ~PluginEditor() override;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

    // Pull the latest meter reading. snap jumps straight to it (screenshot).
    void refreshMeters(bool snap = false);

    juce::Slider* findKnob(const juce::String& parameterId) noexcept;
    juce::Button* findButton(const juce::String& name) noexcept;
    float getDisplayedHeatDb() const noexcept { return displayedHeat; }
    const HarmonicStrip& getHarmonics() const noexcept { return harmonics; }

private:
    struct Knob
    {
        juce::String parameterId;
        juce::String caption;
        juce::Point<float> centre; // base units
        float radius = 30.0f;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct Toggle
    {
        juce::String parameterId;
        juce::Rectangle<float> area; // base units
        std::unique_ptr<juce::TextButton> button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    void timerCallback() override;
    void addKnob(const char* parameterId, const juce::String& caption, juce::Point<float> centre, float radius,
                 const juce::String& tooltip, bool bipolar = false);
    void addToggle(const char* parameterId, const juce::String& text, juce::Rectangle<float> area, const juce::String& tooltip);
    void paintKnobCaption(juce::Graphics&, const Knob&) const;
    void paintHeatRing(juce::Graphics&) const;
    void updateStyleButtons();
    void updateQualityButtons();
    float scale() const noexcept { return static_cast<float>(getWidth()) / static_cast<float>(baseWidth); }

    LindirForgeAudioProcessor& processor;
    ForgeLook look;
    juce::TooltipWindow tooltips { this, 700 };
    std::vector<Knob> knobs;
    std::vector<Toggle> toggles;
    std::array<std::unique_ptr<juce::TextButton>, styleCount> styleButtons;
    std::array<std::unique_ptr<juce::TextButton>, qualityCount> qualityButtons;
    std::unique_ptr<juce::ParameterAttachment> styleAttachment, qualityAttachment, bypassAttachment;
    juce::TextButton inButton { "IN" };
    ForgeWindow window;
    HarmonicStrip harmonics;
    int styleIndex = 0, qualityIndex = 0;
    float displayedHeat = -100.0f;
    bool sizeReady = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};

} // namespace lindirf

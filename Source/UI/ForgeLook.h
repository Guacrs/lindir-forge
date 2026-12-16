// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace lindirf
{

namespace Palette
{
const juce::Colour background { 0xff151517 };
const juce::Colour panel { 0xff1d1d20 };
const juce::Colour well { 0xff0b0b0c };
const juce::Colour hairline { 0xff313136 };
const juce::Colour text { 0xffded8cf };
const juce::Colour dimText { 0xff8d8880 };
const juce::Colour ember { 0xffff6a1f };
const juce::Colour glow { 0xffffb347 };
const juce::Colour ash { 0xff4a4a50 };
} // namespace Palette

// Charcoal knobs with an ember arc for the value, and dark keys that glow when
// lit. Original artwork.
class ForgeLook : public juce::LookAndFeel_V4
{
public:
    ForgeLook();

    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height, float position,
                          float startAngle, float endAngle, juce::Slider&) override;

    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour& background,
                              bool highlighted, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

    // Slider property: draw the arc from the middle (for bipolar controls).
    static constexpr const char* bipolarProperty = "bipolar";
};

} // namespace lindirf

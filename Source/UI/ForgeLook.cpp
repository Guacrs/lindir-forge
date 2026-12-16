// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ForgeLook.h"

namespace lindirf
{

ForgeLook::ForgeLook()
{
    setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xf0101011));
    setColour(juce::TooltipWindow::textColourId, Palette::text);
    setColour(juce::TooltipWindow::outlineColourId, Palette::hairline);
    setColour(juce::BubbleComponent::backgroundColourId, juce::Colour(0xf0101011));
    setColour(juce::BubbleComponent::outlineColourId, Palette::hairline);
    setColour(juce::Slider::textBoxTextColourId, Palette::text);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
}

void ForgeLook::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float position,
                                 float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height));
    const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f - 2.0f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + position * (endAngle - startAngle);
    const float track = std::max(2.0f, radius * 0.09f);
    const float arcRadius = radius - track * 0.5f;
    const auto disc = [&centre](float r) { return juce::Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(centre); };

    // Track and value arc.
    juce::Path background;
    background.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour(Palette::ash.withAlpha(0.55f));
    g.strokePath(background, juce::PathStrokeType(track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bipolar = static_cast<bool>(slider.getProperties().getWithDefault(bipolarProperty, false));
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    juce::Path value;
    value.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, std::min(from, angle), std::max(from, angle), true);
    const auto lit = slider.isEnabled() ? Palette::ember : Palette::ash;
    g.setColour(lit.withAlpha(0.25f));
    g.strokePath(value, juce::PathStrokeType(track * 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(lit);
    g.strokePath(value, juce::PathStrokeType(track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Body.
    const float body = radius - track * 2.2f;
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillEllipse(disc(body).translated(0.0f, body * 0.07f));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff34343a), centre.x, centre.y - body,
                                           juce::Colour(0xff17171a), centre.x, centre.y + body, false));
    g.fillEllipse(disc(body));
    g.setColour(juce::Colours::white.withAlpha(0.07f));
    g.drawEllipse(disc(body * 0.97f), 1.0f);

    // Notch.
    g.setColour(Palette::text);
    g.drawLine({ centre.getPointOnCircumference(body * 0.45f, angle), centre.getPointOnCircumference(body * 0.92f, angle) },
               std::max(1.6f, body * 0.07f));
}

void ForgeLook::drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour&, bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
    const float corner = std::min(6.0f, bounds.getHeight() * 0.25f);
    const bool lit = button.getToggleState();

    if (down)
        bounds = bounds.translated(0.0f, 0.6f);

    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.fillRoundedRectangle(bounds.translated(0.0f, 1.2f), corner);

    if (lit)
    {
        g.setGradientFill(juce::ColourGradient(Palette::glow, bounds.getCentreX(), bounds.getY(),
                                               Palette::ember.darker(0.25f), bounds.getCentreX(), bounds.getBottom(), false));
        g.fillRoundedRectangle(bounds, corner);
        g.setColour(Palette::ember.withAlpha(0.35f));
        g.drawRoundedRectangle(bounds.expanded(1.5f), corner + 1.5f, 2.0f);
    }
    else
    {
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2b2b30), bounds.getCentreX(), bounds.getY(),
                                               juce::Colour(0xff1a1a1d), bounds.getCentreX(), bounds.getBottom(), false));
        g.fillRoundedRectangle(bounds, corner);
    }

    if (highlighted && ! lit)
    {
        g.setColour(juce::Colours::white.withAlpha(0.05f));
        g.fillRoundedRectangle(bounds, corner);
    }

    g.setColour(lit ? Palette::glow.withAlpha(0.8f) : Palette::hairline);
    g.drawRoundedRectangle(bounds, corner, 1.0f);
}

void ForgeLook::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const bool lit = button.getToggleState();
    g.setColour(lit ? juce::Colour(0xff1a0d05) : Palette::text.withAlpha(button.isEnabled() ? 0.9f : 0.4f));
    g.setFont(juce::Font(std::max(8.0f, button.getHeight() * 0.42f), juce::Font::bold));
    g.drawText(button.getButtonText(), button.getLocalBounds(), juce::Justification::centred, false);
}

} // namespace lindirf

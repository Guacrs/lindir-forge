// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "TestHelpers.h"
#include "UI/PluginEditor.h"

#include <catch2/catch_test_macros.hpp>

using namespace lindirf;
using namespace testing;

TEST_CASE("Editor builds with every control and draws something", "[ui]")
{
    LindirForgeAudioProcessor processor;
    prepare(processor, 2, 48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> base(processor.createEditor());
    auto* editor = dynamic_cast<PluginEditor*>(base.get());
    REQUIRE(editor != nullptr);

    CHECK(editor->getWidth() == PluginEditor::baseWidth);
    CHECK(editor->getHeight() == PluginEditor::baseHeight);

    for (const char* id : { ParameterIDs::drive, ParameterIDs::lowCut, ParameterIDs::highCut, ParameterIDs::tone,
                            ParameterIDs::mix, ParameterIDs::output })
    {
        INFO(id);
        CHECK(editor->findKnob(id) != nullptr);
    }

    for (const char* name : { "Reel", "Console", "Germanium", "Triode", "Pentode", "PUNISH", "THUMP", "STEEP", "AUTO", "2x", "4x", "8x" })
    {
        INFO(name);
        CHECK(editor->findButton(name) != nullptr);
    }

    const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.0f);
    juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);
    bool varied = false;
    const auto first = image.getPixelAt(0, 0);
    for (int y = 0; y < image.getHeight() && ! varied; y += 7)
        for (int x = 0; x < image.getWidth(); x += 7)
            if (image.getPixelAt(x, y) != first)
            {
                varied = true;
                break;
            }
    CHECK(varied);
}

TEST_CASE("Clicking a style button changes the style parameter", "[ui]")
{
    LindirForgeAudioProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> base(processor.createEditor());
    auto* editor = dynamic_cast<PluginEditor*>(base.get());
    REQUIRE(editor != nullptr);

    auto* pentode = editor->findButton("Pentode");
    REQUIRE(pentode != nullptr);
    REQUIRE(pentode->onClick != nullptr);
    pentode->onClick();
    CHECK(processor.getState().getStyle() == Style::pentode);
}

TEST_CASE("Resizing keeps the shape", "[ui]")
{
    LindirForgeAudioProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> base(processor.createEditor());
    base->setSize(PluginEditor::baseWidth * 3 / 2, PluginEditor::baseHeight * 3 / 2);
    CHECK(std::abs(static_cast<double>(base->getWidth()) / base->getHeight()
                   - static_cast<double>(PluginEditor::baseWidth) / PluginEditor::baseHeight) < 0.01);
}

// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "TestHelpers.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace lindirf;
using namespace testing;
using Catch::Approx;

TEST_CASE("Defaults match the spec", "[plugin]")
{
    LindirForgeAudioProcessor processor;
    const auto& state = processor.getState();
    CHECK(state.getStyle() == Style::reel);
    CHECK(state.getDrive() == Approx(driveDefault));
    CHECK(state.getLowCutHz() == 0.0f);
    CHECK(state.getHighCutHz() == 0.0f);
    CHECK(state.getTone() == 0.0f);
    CHECK(state.getMix() == Approx(1.0f));
    CHECK(state.getOutputDb() == 0.0f);
    CHECK(state.getQualityIndex() == qualityDefaultIndex);
    CHECK(processor.settingsFromState().autoGain);
}

TEST_CASE("Filters read Off at the ends of their ranges", "[plugin]")
{
    CHECK(PluginState::lowCutText(15.0f) == "Off");
    CHECK(PluginState::lowCutText(80.0f).contains("80"));
    CHECK(PluginState::highCutText(22000.0f) == "Off");
    CHECK(PluginState::highCutText(8000.0f).contains("8"));
}

TEST_CASE("The host sees the latency after prepare", "[plugin]")
{
    LindirForgeAudioProcessor processor;
    prepare(processor, 2, 44100.0, 256);
    CHECK(processor.getLatencySamples() == processor.getEngine().getLatencySamples());
    CHECK(processor.getLatencySamples() > 0);

    setParameter(processor, ParameterIDs::quality, 2.0f);
    juce::AudioBuffer<float> buffer(2, 256);
    buffer.clear();
    juce::MidiBuffer midi;
    processor.processBlock(buffer, midi);
    CHECK(processor.getLatencySamples() == processor.getEngine().getLatencySamples());
}

TEST_CASE("State round-trips through the host's save and load", "[plugin]")
{
    LindirForgeAudioProcessor a;
    setParameter(a, ParameterIDs::style, 3.0f);
    setParameter(a, ParameterIDs::drive, 7.5f);
    setParameter(a, ParameterIDs::punish, 1.0f);
    setParameter(a, ParameterIDs::lowCut, 120.0f);
    setParameter(a, ParameterIDs::thump, 1.0f);
    setParameter(a, ParameterIDs::tone, -4.0f);
    setParameter(a, ParameterIDs::highCut, 6000.0f);
    setParameter(a, ParameterIDs::steep, 1.0f);
    setParameter(a, ParameterIDs::output, -3.5f);
    setParameter(a, ParameterIDs::autoGain, 0.0f);
    setParameter(a, ParameterIDs::mix, 42.0f);
    setParameter(a, ParameterIDs::quality, 1.0f);

    juce::MemoryBlock block;
    a.getStateInformation(block);

    LindirForgeAudioProcessor b;
    b.setStateInformation(block.getData(), static_cast<int>(block.getSize()));

    const auto sa = a.settingsFromState();
    const auto sb = b.settingsFromState();
    CHECK(sb.style == Style::triode);
    CHECK(sb.style == sa.style);
    CHECK(sb.drive == Approx(sa.drive).margin(0.01));
    CHECK(sb.punish);
    CHECK(sb.lowCutHz == Approx(sa.lowCutHz).margin(0.5));
    CHECK(sb.thump);
    CHECK(sb.tone == Approx(-4.0f).margin(0.01));
    CHECK(sb.highCutHz == Approx(sa.highCutHz).margin(1.0));
    CHECK(sb.steep);
    CHECK(sb.outputDb == Approx(-3.5f).margin(0.01));
    CHECK_FALSE(sb.autoGain);
    CHECK(sb.mix == Approx(0.42f).margin(0.001));
    CHECK(sb.quality == 1);
}

TEST_CASE("Mono and stereo both process and stay finite", "[plugin]")
{
    for (int channels : { 1, 2 })
    {
        LindirForgeAudioProcessor processor;
        prepare(processor, channels, 48000.0, 512);
        setParameter(processor, ParameterIDs::drive, 9.0f);

        juce::AudioBuffer<float> buffer(channels, 512);
        juce::MidiBuffer midi;
        const auto input = noise(512, 0.8);
        for (int block = 0; block < 20; ++block)
        {
            for (int c = 0; c < channels; ++c)
                buffer.copyFrom(c, 0, input.data(), 512);
            processor.processBlock(buffer, midi);
            for (int c = 0; c < channels; ++c)
                for (int i = 0; i < 512; ++i)
                    REQUIRE(std::isfinite(buffer.getSample(c, i)));
        }
        CHECK(buffer.getMagnitude(0, 512) > 0.0f);
    }
}

TEST_CASE("The bypass parameter is the host's bypass", "[plugin]")
{
    LindirForgeAudioProcessor processor;
    REQUIRE(processor.getBypassParameter() != nullptr);
    CHECK(processor.getBypassParameter() == processor.getState().apvts.getParameter(ParameterIDs::bypass));
}

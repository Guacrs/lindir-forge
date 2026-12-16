// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

// Headless editor render: plays a drum-and-bass-like signal through the
// processor so the heat ring and harmonic strip show a real reading, then
// writes the editor to a PNG.

#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <iostream>

namespace
{
int fail(const char* message)
{
    std::cerr << "LindirForgeScreenshot: " << message << '\n';
    return 1;
}

void setParameter(lindirf::LindirForgeAudioProcessor& processor, const char* id, float value)
{
    if (auto* parameter = processor.getState().apvts.getParameter(id))
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}
} // namespace

int main(int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI initialiser;

    if (argc < 2)
        return fail("usage: LindirForgeScreenshot output.png");

    lindirf::LindirForgeAudioProcessor processor;
    setParameter(processor, lindirf::ParameterIDs::style, static_cast<float>(lindirf::Style::triode));
    setParameter(processor, lindirf::ParameterIDs::drive, 6.0f);
    setParameter(processor, lindirf::ParameterIDs::lowCut, 40.0f);
    setParameter(processor, lindirf::ParameterIDs::highCut, 12000.0f);
    setParameter(processor, lindirf::ParameterIDs::tone, 2.0f);

    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add(juce::AudioChannelSet::stereo());
    layout.outputBuses.add(juce::AudioChannelSet::stereo());

    if (! processor.setBusesLayout(layout))
        return fail("could not set the stereo layout");

    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;
    processor.setRateAndBufferSizeDetails(sampleRate, blockSize);
    processor.prepareToPlay(sampleRate, blockSize);

    std::unique_ptr<juce::AudioProcessorEditor> base(processor.createEditor());
    auto* editor = dynamic_cast<lindirf::PluginEditor*>(base.get());

    if (editor == nullptr)
        return fail("the editor is not a Lindir Forge editor");

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> block(2, blockSize);
    long long position = 0;
    constexpr double twoPi = 6.283185307179586;

    for (int index = 0; index < 60; ++index)
    {
        for (int sample = 0; sample < blockSize; ++sample, ++position)
        {
            const double time = static_cast<double>(position) / sampleRate;
            const double beat = std::fmod(time, 0.5);
            const double kick = 0.45 * std::exp(-beat * 18.0) * std::sin(twoPi * (55.0 + 90.0 * std::exp(-beat * 30.0)) * beat);
            const double bass = 0.25 * std::sin(twoPi * 82.4 * time);
            block.setSample(0, sample, static_cast<float>(kick + bass));
            block.setSample(1, sample, static_cast<float>(kick + 0.9 * bass));
        }

        processor.processBlock(block, midi);
        editor->refreshMeters(index == 0);
    }

    const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 2.0f);
    juce::File output = juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]);
    output.deleteFile();
    juce::FileOutputStream stream(output);

    if (! stream.openedOk())
        return fail("could not open the output file");

    juce::PNGImageFormat png;

    if (! png.writeImageToStream(image, stream))
        return fail("could not write the PNG");

    std::cout << "Wrote " << output.getFullPathName() << " (" << image.getWidth() << "x" << image.getHeight()
              << "), heat " << editor->getDisplayedHeatDb() << " dB\n";
    return 0;
}

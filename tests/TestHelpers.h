// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "DSP/ForgeEngine.h"
#include "PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <complex>
#include <random>
#include <vector>

namespace testing
{
constexpr double twoPi = 6.283185307179586;

inline double toDb(double gain) { return 20.0 * std::log10(std::max(gain, 1.0e-15)); }
inline double fromDb(double db) { return std::pow(10.0, db / 20.0); }

inline void prepare(lindirf::LindirForgeAudioProcessor& processor, int channels, double sampleRate, int blockSize)
{
    juce::AudioProcessor::BusesLayout layout;
    const auto set = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    layout.inputBuses.add(set);
    layout.outputBuses.add(set);
    REQUIRE(processor.setBusesLayout(layout));
    processor.setRateAndBufferSizeDetails(sampleRate, blockSize);
    processor.prepareToPlay(sampleRate, blockSize);
}

inline void setParameter(lindirf::LindirForgeAudioProcessor& processor, const char* id, float value)
{
    auto* parameter = processor.getState().apvts.getParameter(id);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

// Engine on its own, one channel unless told otherwise.
struct Rig
{
    lindirf::ForgeEngine engine;
    lindirf::ForgeSettings settings;
    double sampleRate = 48000.0;

    explicit Rig(double rate = 48000.0, int channels = 1) : sampleRate(rate)
    {
        engine.prepare(rate, channels);
    }

    void apply(bool snap = true) { engine.setSettings(settings, snap); }

    std::vector<float> run(const std::vector<float>& input, int blockSize = 256)
    {
        std::vector<float> data = input;
        for (size_t start = 0; start < data.size(); start += static_cast<size_t>(blockSize))
        {
            const int n = static_cast<int>(std::min<size_t>(static_cast<size_t>(blockSize), data.size() - start));
            float* channels[1] = { data.data() + start };
            engine.process(channels, 1, n);
        }
        return data;
    }
};

inline std::vector<float> sine(double hz, double amplitude, double sampleRate, int samples, double phase = 0.0)
{
    std::vector<float> data(static_cast<size_t>(samples));
    for (int i = 0; i < samples; ++i)
        data[static_cast<size_t>(i)] = static_cast<float>(amplitude * std::sin(twoPi * hz * i / sampleRate + phase));
    return data;
}

inline std::vector<float> noise(int samples, double amplitude, unsigned seed = 7)
{
    std::mt19937 generator(seed);
    std::uniform_real_distribution<float> distribution(-1.0f, 1.0f);
    std::vector<float> data(static_cast<size_t>(samples));
    for (auto& value : data)
        value = static_cast<float>(amplitude) * distribution(generator);
    return data;
}

// Complex amplitude of one frequency over [start, start + length), with a
// Hann window; length should hold whole cycles of nothing in particular.
inline std::complex<double> tone(const std::vector<float>& data, double hz, double sampleRate, int start, int length)
{
    std::complex<double> sum = 0.0;
    double windowSum = 0.0;
    for (int i = 0; i < length; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(twoPi * (i + 0.5) / length);
        const double phase = twoPi * hz * (start + i) / sampleRate;
        sum += w * static_cast<double>(data[static_cast<size_t>(start + i)]) * std::polar(1.0, -phase);
        windowSum += w;
    }
    return 2.0 * sum / windowSum;
}

inline double rms(const std::vector<float>& data, int start, int length)
{
    double sum = 0.0;
    for (int i = start; i < start + length; ++i)
        sum += static_cast<double>(data[static_cast<size_t>(i)]) * data[static_cast<size_t>(i)];
    return std::sqrt(sum / length);
}

// Magnitude spectrum (linear, normalised so a full-scale sine is about 1),
// 4-term Blackman-Harris window. order: log2 of the length.
inline std::vector<double> spectrum(const std::vector<float>& data, int start, int order)
{
    const int length = 1 << order;
    juce::dsp::FFT fft(order);
    std::vector<float> work(static_cast<size_t>(2 * length), 0.0f);
    double windowSum = 0.0;

    for (int i = 0; i < length; ++i)
    {
        const double x = twoPi * i / (length - 1);
        const double w = 0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2.0 * x) - 0.01168 * std::cos(3.0 * x);
        work[static_cast<size_t>(i)] = static_cast<float>(w * data[static_cast<size_t>(start + i)]);
        windowSum += w;
    }

    fft.performFrequencyOnlyForwardTransform(work.data());
    std::vector<double> magnitude(static_cast<size_t>(length / 2));
    for (int i = 0; i < length / 2; ++i)
        magnitude[static_cast<size_t>(i)] = 2.0 * work[static_cast<size_t>(i)] / windowSum;
    return magnitude;
}
} // namespace testing

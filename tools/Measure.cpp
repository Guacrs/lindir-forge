// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

// Prints the measurements in docs/measurements.md: harmonics per style,
// aliasing per quality, Auto level against Drive, Drive-0 tone, latency.

#include "DSP/ForgeEngine.h"

#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>

using namespace lindirf;

namespace
{
constexpr double twoPi = 6.283185307179586;

double toDb(double v) { return 20.0 * std::log10(std::max(v, 1.0e-15)); }

std::vector<float> render(ForgeSettings settings, double rate, const std::vector<float>& input)
{
    ForgeEngine engine;
    engine.prepare(rate, 1);
    engine.setSettings(settings, true);
    std::vector<float> data = input;
    for (size_t start = 0; start < data.size(); start += 256)
    {
        const int n = static_cast<int>(std::min<size_t>(256, data.size() - start));
        float* channels[1] = { data.data() + start };
        engine.process(channels, 1, n);
    }
    return data;
}

std::vector<float> sine(double hz, double amplitude, double rate, int samples)
{
    std::vector<float> data(static_cast<size_t>(samples));
    for (int i = 0; i < samples; ++i)
        data[static_cast<size_t>(i)] = static_cast<float>(amplitude * std::sin(twoPi * hz * i / rate));
    return data;
}

std::vector<double> spectrum(const std::vector<float>& data, int start, int order)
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

double peakNear(const std::vector<double>& magnitude, double hz, double rate, int length)
{
    const int bin = static_cast<int>(std::lround(hz * length / rate));
    double best = 0.0;
    for (int b = std::max(1, bin - 3); b <= std::min(static_cast<int>(magnitude.size()) - 1, bin + 3); ++b)
        best = std::max(best, magnitude[static_cast<size_t>(b)]);
    return best;
}
} // namespace

int main()
{
    const double rate = 48000.0;
    const int order = 15, length = 1 << order;

    std::printf("Harmonics, 1 kHz at -12 dBFS, Drive 3, Auto on, 4x (dB relative to the fundamental)\n");
    std::printf("%-10s %7s %7s %7s %7s %7s\n", "style", "H2", "H3", "H4", "H5", "lead");
    for (int s = 0; s < styleCount; ++s)
    {
        ForgeSettings settings;
        settings.style = static_cast<Style>(s);
        settings.drive = 3.0f;
        const auto out = render(settings, rate, sine(1000.0, std::pow(10.0, -12.0 / 20.0), rate, length + 8192));
        const auto mag = spectrum(out, 8192, order);
        const double f = peakNear(mag, 1000.0, rate, length);
        double h[6] {};
        for (int k = 2; k <= 5; ++k)
            h[k] = toDb(peakNear(mag, 1000.0 * k, rate, length) / f);
        std::printf("%-10s %7.1f %7.1f %7.1f %7.1f %7s\n", styleNames[s], h[2], h[3], h[4], h[5], h[2] > h[3] ? "H2" : "H3");
    }

    struct AliasCase { const char* name; Style style; float drive; double levelDb; };
    const AliasCase aliasCases[] = { { "Pentode, Drive 10, -1 dBFS", Style::pentode, 10.0f, -1.0 },
                                     { "Triode, Drive 5, -12 dBFS", Style::triode, 5.0f, -12.0 },
                                     { "Reel, Drive 7, -12 dBFS", Style::reel, 7.0f, -12.0 } };
    for (const auto& c : aliasCases)
    {
    std::printf("\nWorst alias, 5 kHz sine, 44.1 kHz, %s (dB relative to the fundamental)\n", c.name);
    for (int q = 0; q < qualityCount; ++q)
    {
        const double r = 44100.0;
        ForgeSettings settings;
        settings.style = c.style;
        settings.drive = c.drive;
        settings.quality = q;
        const auto out = render(settings, r, sine(5000.0, std::pow(10.0, c.levelDb / 20.0), r, length + 8192));
        const auto mag = spectrum(out, 8192, order);
        const double f = peakNear(mag, 5000.0, r, length);
        double worst = 0.0, worstHz = 0.0;
        for (size_t b = 20; b < mag.size(); ++b)
        {
            const double hz = static_cast<double>(b) * r / length;
            const double nearest = std::round(hz / 5000.0) * 5000.0;
            if (std::abs(hz - nearest) < 60.0)
                continue; // a harmonic
            if (mag[b] > worst)
            {
                worst = mag[b];
                worstHz = hz;
            }
        }
        std::printf("  %s: %.1f dB at %.0f Hz\n", qualityNames[q], toDb(worst / f), worstHz);
    }
    }

    std::printf("\nAuto: output level for a 220 Hz sine at -15 dBFS against Drive 0 to 10 (dB)\n");
    for (int s = 0; s < styleCount; ++s)
    {
        std::printf("%-10s", styleNames[s]);
        for (int d = 0; d <= 10; d += 1)
        {
            ForgeSettings settings;
            settings.style = static_cast<Style>(s);
            settings.drive = static_cast<float>(d);
            const auto in = sine(220.0, std::pow(10.0, -15.0 / 20.0), rate, 48000);
            const auto out = render(settings, rate, in);
            double a = 0.0, b = 0.0;
            for (size_t i = 12000; i < out.size(); ++i)
            {
                a += static_cast<double>(in[i - 12000]) * in[i - 12000];
                b += static_cast<double>(out[i]) * out[i];
            }
            std::printf(" %5.1f", 10.0 * std::log10(b / a));
        }
        std::printf("\n");
    }

    std::printf("\nDrive 0 tone (dB at 20 Hz, 100 Hz, 1 kHz, 10 kHz, 16 kHz; -30 dBFS)\n");
    for (int s = 0; s < styleCount; ++s)
    {
        std::printf("%-10s", styleNames[s]);
        for (double hz : { 20.0, 100.0, 1000.0, 10000.0, 16000.0 })
        {
            ForgeSettings settings;
            settings.style = static_cast<Style>(s);
            settings.drive = 0.0f;
            const double amplitude = std::pow(10.0, -30.0 / 20.0);
            const auto out = render(settings, rate, sine(hz, amplitude, rate, length + 24000));
            const auto mag = spectrum(out, 24000, order);
            std::printf(" %6.2f", toDb(peakNear(mag, hz, rate, length) / amplitude));
        }
        std::printf("\n");
    }

    ForgeEngine engine;
    for (double r : { 44100.0, 48000.0, 96000.0 })
    {
        engine.prepare(r, 2);
        std::printf("\nLatency at %.0f Hz: %d samples (natural 2x %d, 4x %d, 8x %d)", r, engine.getLatencySamples(),
                    engine.naturalLatency(0), engine.naturalLatency(1), engine.naturalLatency(2));
    }
    std::printf("\n");
    return 0;
}

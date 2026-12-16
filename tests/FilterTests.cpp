// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DSP/Filters.h"
#include "DSP/Oversampler.h"
#include "DSP/Shaper.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <complex>

using namespace lindirf;
using Catch::Approx;

namespace
{
double responseDb(const std::vector<double>& taps, double normalisedHz)
{
    std::complex<double> sum = 0.0;
    for (size_t i = 0; i < taps.size(); ++i)
        sum += taps[i] * std::polar(1.0, -6.283185307179586 * normalisedHz * static_cast<double>(i));
    return 20.0 * std::log10(std::max(std::abs(sum), 1.0e-15));
}
} // namespace

TEST_CASE("Biquad designs land on their corner gains", "[filters]")
{
    const double rate = 48000.0;
    CHECK(BiquadCoefficients::highPass(rate, 1000.0, 0.70710678).magnitudeDb(rate, 1000.0) == Approx(-3.01).margin(0.02));
    CHECK(BiquadCoefficients::lowPass(rate, 1000.0, 0.70710678).magnitudeDb(rate, 1000.0) == Approx(-3.01).margin(0.02));
    CHECK(BiquadCoefficients::lowShelf(rate, 800.0, 0.5, 6.0).magnitudeDb(rate, 10.0) == Approx(6.0).margin(0.1));
    CHECK(BiquadCoefficients::highShelf(rate, 800.0, 0.5, -6.0).magnitudeDb(rate, 20000.0) == Approx(-6.0).margin(0.3));
    CHECK(BiquadCoefficients::peak(rate, 3000.0, 1.0, 4.0).magnitudeDb(rate, 3000.0) == Approx(4.0).margin(0.01));
    CHECK(BiquadCoefficients::onePoleLowPass(rate, 1000.0).magnitudeDb(rate, 1000.0) == Approx(-3.01).margin(0.05));
    CHECK(BiquadCoefficients::onePoleHighPass(rate, 100.0).magnitudeDb(rate, 100.0) == Approx(-3.01).margin(0.05));
}

TEST_CASE("Biquad processing matches its design", "[filters]")
{
    const double rate = 48000.0;
    const double hz = 4000.0;
    Biquad filter;
    const auto coefficients = BiquadCoefficients::lowPass(rate, 2000.0, 0.70710678);
    filter.setCoefficients(coefficients);

    // 4 kHz is 12 samples a cycle; RMS over whole cycles after the start.
    double sum = 0.0;
    int count = 0;
    for (int i = 0; i < 48000; ++i)
    {
        const float y = filter.process(static_cast<float>(std::sin(6.283185307179586 * hz * i / rate)));
        if (i >= 24000)
        {
            sum += static_cast<double>(y) * y;
            ++count;
        }
    }
    const double peak = std::sqrt(2.0 * sum / count);

    CHECK(20.0 * std::log10(peak) == Approx(coefficients.magnitudeDb(rate, hz)).margin(0.05));
}

TEST_CASE("Half-band filter passes the audio band and stops its image", "[oversampling]")
{
    const auto taps = FirDesign::halfBand(100.0, 0.5 - 2.0 * 0.2268);
    REQUIRE(taps.size() % 4 == 3);

    // Pass band up to 20 kHz at 44.1 kHz is 0.2268 of the 2x rate.
    for (double f : { 0.01, 0.1, 0.2, 0.2268 })
        CHECK(std::abs(responseDb(taps, f)) < 0.01);

    for (double f : { 0.2732, 0.3, 0.4, 0.5 })
        CHECK(responseDb(taps, f) < -95.0);
}

TEST_CASE("Top decimator keeps the audio band flat once the ADAA droop is folded in", "[oversampling]")
{
    const auto taps = FirDesign::topDecimator(100.0, 0.2268);
    REQUIRE(taps.size() % 2 == 0);

    // The droop of a two-point average is cos(pi f); the decimator should
    // undo it across the pass band.
    for (double f : { 0.01, 0.1, 0.2, 0.2268 })
    {
        const double droop = 20.0 * std::log10(std::cos(3.141592653589793 * f));
        CHECK(std::abs(responseDb(taps, f) + droop) < 0.05);
    }

    for (double f : { 0.2732, 0.35, 0.5 })
        CHECK(responseDb(taps, f) < -90.0);
}

TEST_CASE("Up then down through a half-band pair is a clean delay", "[oversampling]")
{
    const auto taps = FirDesign::halfBand(100.0, 0.5 - 2.0 * 0.2268);
    HalfBandUp up;
    HalfBandDown down;
    up.setTaps(taps);
    down.setTaps(taps);

    const int n = 4096;
    std::vector<float> input(n), upsampled(2 * n), output(n);
    for (int i = 0; i < n; ++i)
        input[static_cast<size_t>(i)] = static_cast<float>(0.5 * std::sin(6.283185307179586 * 0.05 * i));

    up.process(input.data(), upsampled.data(), n);
    down.process(upsampled.data(), output.data(), n);

    // Find the delay by correlation, then check the error.
    int bestDelay = 0;
    double bestError = 1.0e9;
    for (int d = 0; d < static_cast<int>(taps.size()); ++d)
    {
        double error = 0.0;
        for (int i = 1024; i < n; ++i)
            error += std::abs(output[static_cast<size_t>(i)] - input[static_cast<size_t>(i - d)]);
        if (error < bestError)
        {
            bestError = error;
            bestDelay = d;
        }
    }

    double worst = 0.0;
    for (int i = 1024; i < n; ++i)
        worst = std::max(worst, static_cast<double>(std::abs(output[static_cast<size_t>(i)] - input[static_cast<size_t>(i - bestDelay)])));
    CHECK(worst < 1.0e-4);
}

TEST_CASE("Delay line delays by whole samples", "[oversampling]")
{
    DelayLine line;
    line.setDelay(5);
    std::vector<float> data(32, 0.0f);
    data[0] = 1.0f;
    line.process(data.data(), 32);
    CHECK(data[5] == 1.0f);
    CHECK(data[0] == 0.0f);
}

TEST_CASE("Each style's curve leads with the harmonic the original shows", "[curves]")
{
    const double amplitude = std::pow(10.0, -1.2 / 20.0);
    const bool evenLeads[] = { false, true, false, true, true }; // Reel, Console, Germanium, Triode, Pentode

    for (int s = 0; s < styleCount; ++s)
    {
        const auto voicing = Voicing::forStyle(static_cast<Style>(s));
        const auto h = Curve::harmonicsDb(voicing, amplitude);
        INFO(styleNames[s] << " H2 " << h[0] << " H3 " << h[1]);
        CHECK((h[0] > h[1]) == evenLeads[s]);
    }
}

TEST_CASE("ADAA antiderivative matches the curve's integral", "[curves]")
{
    for (int s = 0; s < styleCount; ++s)
    {
        const auto voicing = Voicing::forStyle(static_cast<Style>(s));
        for (double x = -3.0; x < 3.0; x += 0.37)
        {
            const double h = 1.0e-4;
            const double numeric = (Curve::antiderivative(voicing, x + h) - Curve::antiderivative(voicing, x - h)) / (2.0 * h);
            CHECK(numeric == Approx(Curve::value(voicing, x)).margin(1.0e-5));
        }
    }
}

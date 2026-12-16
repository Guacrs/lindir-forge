// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Filters.h"

#include <algorithm>
#include <complex>

namespace lindirf
{
namespace
{
constexpr double pi = 3.141592653589793;

double clampHz(double sampleRate, double hz) noexcept
{
    return std::clamp(hz, 1.0, sampleRate * 0.49);
}

BiquadCoefficients normalise(double b0, double b1, double b2, double a0, double a1, double a2) noexcept
{
    BiquadCoefficients c;
    c.b0 = b0 / a0;
    c.b1 = b1 / a0;
    c.b2 = b2 / a0;
    c.a1 = a1 / a0;
    c.a2 = a2 / a0;
    return c;
}
} // namespace

BiquadCoefficients BiquadCoefficients::highPass(double sampleRate, double hz, double q) noexcept
{
    const double w = 2.0 * pi * clampHz(sampleRate, hz) / sampleRate;
    const double cosw = std::cos(w), alpha = std::sin(w) / (2.0 * q);
    return normalise((1.0 + cosw) / 2.0, -(1.0 + cosw), (1.0 + cosw) / 2.0, 1.0 + alpha, -2.0 * cosw, 1.0 - alpha);
}

BiquadCoefficients BiquadCoefficients::lowPass(double sampleRate, double hz, double q) noexcept
{
    const double w = 2.0 * pi * clampHz(sampleRate, hz) / sampleRate;
    const double cosw = std::cos(w), alpha = std::sin(w) / (2.0 * q);
    return normalise((1.0 - cosw) / 2.0, 1.0 - cosw, (1.0 - cosw) / 2.0, 1.0 + alpha, -2.0 * cosw, 1.0 - alpha);
}

BiquadCoefficients BiquadCoefficients::lowShelf(double sampleRate, double hz, double q, double gainDb) noexcept
{
    const double a = std::pow(10.0, gainDb / 40.0);
    const double w = 2.0 * pi * clampHz(sampleRate, hz) / sampleRate;
    const double cosw = std::cos(w), alpha = std::sin(w) / (2.0 * q);
    const double root = 2.0 * std::sqrt(a) * alpha;
    return normalise(a * ((a + 1.0) - (a - 1.0) * cosw + root),
                     2.0 * a * ((a - 1.0) - (a + 1.0) * cosw),
                     a * ((a + 1.0) - (a - 1.0) * cosw - root),
                     (a + 1.0) + (a - 1.0) * cosw + root,
                     -2.0 * ((a - 1.0) + (a + 1.0) * cosw),
                     (a + 1.0) + (a - 1.0) * cosw - root);
}

BiquadCoefficients BiquadCoefficients::highShelf(double sampleRate, double hz, double q, double gainDb) noexcept
{
    const double a = std::pow(10.0, gainDb / 40.0);
    const double w = 2.0 * pi * clampHz(sampleRate, hz) / sampleRate;
    const double cosw = std::cos(w), alpha = std::sin(w) / (2.0 * q);
    const double root = 2.0 * std::sqrt(a) * alpha;
    return normalise(a * ((a + 1.0) + (a - 1.0) * cosw + root),
                     -2.0 * a * ((a - 1.0) + (a + 1.0) * cosw),
                     a * ((a + 1.0) + (a - 1.0) * cosw - root),
                     (a + 1.0) - (a - 1.0) * cosw + root,
                     2.0 * ((a - 1.0) - (a + 1.0) * cosw),
                     (a + 1.0) - (a - 1.0) * cosw - root);
}

BiquadCoefficients BiquadCoefficients::peak(double sampleRate, double hz, double q, double gainDb) noexcept
{
    const double a = std::pow(10.0, gainDb / 40.0);
    const double w = 2.0 * pi * clampHz(sampleRate, hz) / sampleRate;
    const double cosw = std::cos(w), alpha = std::sin(w) / (2.0 * q);
    return normalise(1.0 + alpha * a, -2.0 * cosw, 1.0 - alpha * a, 1.0 + alpha / a, -2.0 * cosw, 1.0 - alpha / a);
}

BiquadCoefficients BiquadCoefficients::onePoleLowPass(double sampleRate, double hz) noexcept
{
    const double k = std::tan(pi * clampHz(sampleRate, hz) / sampleRate);
    return normalise(k, k, 0.0, 1.0 + k, k - 1.0, 0.0);
}

BiquadCoefficients BiquadCoefficients::onePoleHighPass(double sampleRate, double hz) noexcept
{
    const double k = std::tan(pi * clampHz(sampleRate, hz) / sampleRate);
    return normalise(1.0, -1.0, 0.0, 1.0 + k, k - 1.0, 0.0);
}

double BiquadCoefficients::magnitudeDb(double sampleRate, double hz) const noexcept
{
    const std::complex<double> z1 = std::polar(1.0, -2.0 * pi * hz / sampleRate);
    const std::complex<double> z2 = z1 * z1;
    const auto numerator = b0 + b1 * z1 + b2 * z2;
    const auto denominator = 1.0 + a1 * z1 + a2 * z2;
    return 20.0 * std::log10(std::max(1.0e-12, std::abs(numerator / denominator)));
}

} // namespace lindirf

// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Shaper.h"

#include <algorithm>

namespace lindirf
{

const Voicing& Voicing::forStyle(Style style) noexcept
{
    // Targets from the research doc (third-party bench figures, unconfirmed):
    // Reel and Germanium lead with the 3rd harmonic, the other three with the
    // 2nd. At Drive 0, Console is about +2.6 dB at 16 kHz, Germanium -2.6 dB,
    // Triode +1.9 dB, and Pentode about -6.6 dB at 20 Hz.
    static const Voicing reel { 1.0, 1.0, 0.0, 0.05, 0.0, 4.0, 90.0, 0.0, 8000.0, 0.0 };
    static const Voicing console { 1.25, 0.8, 0.0, 0.05, 0.12, 3.0, 100.0, 2.8, 8000.0, 0.0 };
    static const Voicing germanium { 1.15, 0.85, 0.2, 0.0, 0.015, 3.0, 80.0, -2.8, 8000.0, 0.0 };
    static const Voicing triode { 1.0, 0.5, 0.0, 0.12, 0.15, 0.0, 90.0, 2.0, 8000.0, 0.0 };
    static const Voicing pentode { 1.5, 0.7, 0.35, 0.06, 0.18, 0.0, 90.0, 0.0, 8000.0, 38.0 };

    switch (style)
    {
        case Style::console: return console;
        case Style::germanium: return germanium;
        case Style::triode: return triode;
        case Style::pentode: return pentode;
        case Style::reel:
        default: return reel;
    }
}

std::array<float, 7> Curve::harmonicsDb(const Voicing& v, double amplitude) noexcept
{
    constexpr int points = 256;
    constexpr double twoPi = 6.283185307179586;
    const double bias = v.bias + v.biasTracking * amplitude;
    double samples[points];

    for (int i = 0; i < points; ++i)
        samples[i] = value(v, amplitude * std::sin(twoPi * i / points) + bias);

    auto magnitude = [&samples](int harmonic) {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < points; ++i)
        {
            const double phase = twoPi * harmonic * i / points;
            re += samples[i] * std::cos(phase);
            im -= samples[i] * std::sin(phase);
        }
        return std::sqrt(re * re + im * im);
    };

    const double fundamental = std::max(1.0e-12, magnitude(1));
    std::array<float, 7> result {};

    for (int h = 2; h <= 8; ++h)
        result[static_cast<size_t>(h - 2)] = static_cast<float>(20.0 * std::log10(std::max(1.0e-12, magnitude(h) / fundamental)));

    return result;
}

} // namespace lindirf

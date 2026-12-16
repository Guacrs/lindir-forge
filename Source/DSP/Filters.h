// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cmath>

namespace lindirf
{

// Biquad coefficients, normalised so a0 is 1. Designs follow the RBJ audio
// EQ cookbook, computed in double.
struct BiquadCoefficients
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

    static BiquadCoefficients identity() noexcept { return {}; }
    static BiquadCoefficients highPass(double sampleRate, double hz, double q) noexcept;
    static BiquadCoefficients lowPass(double sampleRate, double hz, double q) noexcept;
    static BiquadCoefficients lowShelf(double sampleRate, double hz, double q, double gainDb) noexcept;
    static BiquadCoefficients highShelf(double sampleRate, double hz, double q, double gainDb) noexcept;
    static BiquadCoefficients peak(double sampleRate, double hz, double q, double gainDb) noexcept;
    // First-order sections, as biquads with b2 = a2 = 0 (bilinear, prewarped).
    static BiquadCoefficients onePoleLowPass(double sampleRate, double hz) noexcept;
    static BiquadCoefficients onePoleHighPass(double sampleRate, double hz) noexcept;

    // Magnitude response in dB at a frequency, for tests and the editor.
    double magnitudeDb(double sampleRate, double hz) const noexcept;
};

// Transposed direct form II. Coefficients can change between samples.
class Biquad
{
public:
    void setCoefficients(const BiquadCoefficients& c) noexcept { coefficients = c; }
    const BiquadCoefficients& getCoefficients() const noexcept { return coefficients; }
    void reset() noexcept { s1 = s2 = 0.0; }

    inline float process(float input) noexcept
    {
        const double x = input;
        const double y = coefficients.b0 * x + s1;
        s1 = coefficients.b1 * x - coefficients.a1 * y + s2;
        s2 = coefficients.b2 * x - coefficients.a2 * y;
        return static_cast<float>(y);
    }

private:
    BiquadCoefficients coefficients;
    double s1 = 0.0, s2 = 0.0;
};

// One-pole DC blocker.
class DcBlocker
{
public:
    void prepare(double sampleRate, double hz) noexcept
    {
        coefficient = std::exp(-2.0 * 3.141592653589793 * hz / sampleRate);
        reset();
    }

    void reset() noexcept { x1 = y1 = 0.0; }

    inline float process(float input) noexcept
    {
        const double y = input - x1 + coefficient * y1;
        x1 = input;
        y1 = y;
        return static_cast<float>(y);
    }

private:
    double coefficient = 0.9995, x1 = 0.0, y1 = 0.0;
};

} // namespace lindirf

// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "State/ParameterIDs.h"

#include <array>
#include <cmath>

namespace lindirf
{

// One style's voicing: the static curve, its bias, and the fixed filters
// around it (a Wiener-Hammerstein layout). These are first estimates from the
// research doc; they get refitted once reference renders exist.
struct Voicing
{
    // Curve: a blend of an asymmetric tanh (separate knee for each polarity)
    // and a hard clip.
    double kneePositive = 1.0;
    double kneeNegative = 1.0;
    double hardness = 0.0; // 0 soft, 1 hard clip
    // Bias: static offset plus a share of the signal's own peak level, so the
    // asymmetry holds as the drive rises (valve grid-bias shift).
    double bias = 0.0;
    double biasTracking = 0.0;
    // Transformer: lows hit the curve this much harder, then come back down
    // by the same amount after it.
    double fluxDb = 0.0;
    double fluxHz = 90.0;
    // Fixed tone after the curve.
    double highShelfDb = 0.0;
    double highShelfHz = 8000.0;
    double lowCutHz = 0.0; // first-order, 0 for none

    static const Voicing& forStyle(Style style) noexcept;
};

// The static curve and its antiderivative, for first-order antiderivative
// anti-aliasing (ADAA).
struct Curve
{
    static double logCosh(double x) noexcept
    {
        const double a = std::abs(x);
        return a + std::log1p(std::exp(-2.0 * a)) - 0.6931471805599453;
    }

    static double value(const Voicing& v, double u) noexcept
    {
        const double k = u >= 0.0 ? v.kneePositive : v.kneeNegative;
        const double soft = std::tanh(k * u) / k;
        const double hard = u > 1.0 ? 1.0 : (u < -1.0 ? -1.0 : u);
        return (1.0 - v.hardness) * soft + v.hardness * hard;
    }

    static double antiderivative(const Voicing& v, double u) noexcept
    {
        const double k = u >= 0.0 ? v.kneePositive : v.kneeNegative;
        const double soft = logCosh(k * u) / (k * k);
        const double a = std::abs(u);
        const double hard = a <= 1.0 ? 0.5 * u * u : a - 0.5;
        return (1.0 - v.hardness) * soft + v.hardness * hard;
    }

    // Slope at u, for the level trim that cancels the static bias's gain loss.
    static double slope(const Voicing& v, double u) noexcept
    {
        const double k = u >= 0.0 ? v.kneePositive : v.kneeNegative;
        const double t = std::tanh(k * u);
        const double hard = std::abs(u) < 1.0 ? 1.0 : 0.0;
        return (1.0 - v.hardness) * (1.0 - t * t) + v.hardness * hard;
    }

    // Static picture of the curve for a steady sine of this peak amplitude
    // (in curve units): harmonics 2 to 8 in dB against the fundamental. The
    // bias tracks the level as it does in the engine. Not for the audio thread.
    static std::array<float, 7> harmonicsDb(const Voicing& v, double amplitude) noexcept;
};

// First-order ADAA on the curve. Its output stands for the curve half a sample
// back; the top decimator's even length puts that half sample back.
class AdaaShaper
{
public:
    void reset() noexcept { previous = 0.0; previousIntegral = 0.0; primed = false; }

    // input: drive-scaled signal at the top rate; bias: one value per base
    // sample, repeated across factor top-rate samples.
    void process(const Voicing& voicing, float* data, int n, const float* bias, int factorShift) noexcept
    {
        for (int index = 0; index < n; ++index)
        {
            const double u = static_cast<double>(data[index]) + bias[index >> factorShift];
            const double integral = Curve::antiderivative(voicing, u);

            if (! primed)
            {
                previous = u;
                previousIntegral = integral;
                primed = true;
            }

            const double difference = u - previous;
            double y;

            if (std::abs(difference) > 1.0e-5)
                y = (integral - previousIntegral) / difference;
            else
                y = Curve::value(voicing, 0.5 * (u + previous));

            previous = u;
            previousIntegral = integral;
            data[index] = static_cast<float>(y);
        }
    }

private:
    double previous = 0.0, previousIntegral = 0.0;
    bool primed = false;
};

} // namespace lindirf

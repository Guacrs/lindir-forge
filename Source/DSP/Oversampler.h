// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <vector>

namespace lindirf
{

// Linear-phase filters for the oversampled curve. Everything here allocates in
// prepare() only.
namespace FirDesign
{
// Kaiser-windowed half-band low-pass of length 4k + 3: every second tap
// except the centre is exactly zero. Stopband attenuation in dB, transition
// width as a fraction of the stage's high rate.
std::vector<double> halfBand(double attenuationDb, double transition);

// Even-length low-pass for the top decimation stage, with a correction folded
// in for the first-order antiderivative curve's two-point average, so the
// path stays flat to passEdge (a fraction of the top rate). The even length
// adds the half sample the averaging takes away, so the whole path lands on a
// whole number of samples.
std::vector<double> topDecimator(double attenuationDb, double passEdge);

// Correction taps alone (odd length, symmetric), exposed for tests.
std::vector<double> averagingCorrection(double passEdge, int halfLength);
} // namespace FirDesign

class HalfBandUp
{
public:
    void setTaps(const std::vector<double>& halfBandTaps);
    void reset();
    // n input samples in, 2n out.
    void process(const float* input, float* output, int n) noexcept;
    int centre() const noexcept { return c; }

private:
    std::vector<float> evenTaps; // h[0], h[2], ...
    std::vector<float> history;  // double-length ring
    int length = 0, position = 0, k = 0, c = 0;
};

class HalfBandDown
{
public:
    void setTaps(const std::vector<double>& halfBandTaps);
    void reset();
    // 2n input samples in, n out.
    void process(const float* input, float* output, int n) noexcept;
    int centre() const noexcept { return c; }

private:
    std::vector<float> evenTaps;
    std::vector<float> evens; // double-length ring of v[2m]
    std::vector<float> odds;  // ring of v[2m + 1]
    int evenLength = 0, evenPosition = 0, oddLength = 0, oddPosition = 0, k = 0, c = 0;
};

class FirDecimator
{
public:
    void setTaps(const std::vector<double>& taps);
    void reset();
    // 2n input samples in, n out.
    void process(const float* input, float* output, int n) noexcept;
    // Group delay at the input rate (a whole number plus one half).
    double delay() const noexcept { return (static_cast<double>(taps.size()) - 1.0) * 0.5; }

private:
    std::vector<float> taps; // reversed, for a forward dot product
    std::vector<float> history;
    int length = 0, position = 0;
};

// Integer delay line with a fixed capacity.
class DelayLine
{
public:
    void setDelay(int samples);
    void reset();
    void process(float* data, int n) noexcept;
    int getDelay() const noexcept { return delaySamples; }

private:
    std::vector<float> buffer;
    int delaySamples = 0, position = 0;
};

} // namespace lindirf

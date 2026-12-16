// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Oversampler.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace lindirf
{
namespace
{
constexpr double pi = 3.141592653589793;

double besselI0(double x)
{
    double sum = 1.0, term = 1.0;
    const double half = x * 0.5;

    for (int index = 1; index < 60; ++index)
    {
        term *= (half / index) * (half / index);
        sum += term;

        if (term < sum * 1.0e-17)
            break;
    }

    return sum;
}

double kaiserBeta(double attenuationDb)
{
    if (attenuationDb > 50.0)
        return 0.1102 * (attenuationDb - 8.7);
    if (attenuationDb >= 21.0)
        return 0.5842 * std::pow(attenuationDb - 21.0, 0.4) + 0.07886 * (attenuationDb - 21.0);
    return 0.0;
}

int kaiserLength(double attenuationDb, double transition)
{
    return static_cast<int>(std::ceil((attenuationDb - 7.95) / (14.36 * transition))) + 1;
}

double kaiser(int index, int length, double beta)
{
    if (length <= 1)
        return 1.0;

    const double ratio = 2.0 * index / (length - 1.0) - 1.0;
    return besselI0(beta * std::sqrt(std::max(0.0, 1.0 - ratio * ratio))) / besselI0(beta);
}

double sinc(double x)
{
    return std::abs(x) < 1.0e-12 ? 1.0 : std::sin(pi * x) / (pi * x);
}

// Gaussian elimination with partial pivoting; small systems only.
std::vector<double> solve(std::vector<std::vector<double>> a, std::vector<double> b)
{
    const int n = static_cast<int>(b.size());

    for (int col = 0; col < n; ++col)
    {
        int pivot = col;
        for (int row = col + 1; row < n; ++row)
            if (std::abs(a[row][col]) > std::abs(a[pivot][col]))
                pivot = row;

        std::swap(a[col], a[pivot]);
        std::swap(b[col], b[pivot]);

        for (int row = col + 1; row < n; ++row)
        {
            const double factor = a[row][col] / a[col][col];
            for (int k = col; k < n; ++k)
                a[row][k] -= factor * a[col][k];
            b[row] -= factor * b[col];
        }
    }

    std::vector<double> x(n, 0.0);
    for (int row = n - 1; row >= 0; --row)
    {
        double sum = b[row];
        for (int k = row + 1; k < n; ++k)
            sum -= a[row][k] * x[k];
        x[row] = sum / a[row][row];
    }

    return x;
}
} // namespace

namespace FirDesign
{
std::vector<double> halfBand(double attenuationDb, double transition)
{
    int length = kaiserLength(attenuationDb, transition);
    while ((length - 3) % 4 != 0)
        ++length;

    const int centre = (length - 1) / 2;
    const double beta = kaiserBeta(attenuationDb);
    std::vector<double> taps(static_cast<size_t>(length), 0.0);
    double oddSum = 0.0;

    for (int index = 0; index < length; ++index)
    {
        const int offset = index - centre;

        if (offset == 0)
            taps[static_cast<size_t>(index)] = 0.5;
        else if (offset % 2 != 0)
        {
            taps[static_cast<size_t>(index)] = 0.5 * sinc(0.5 * offset) * kaiser(index, length, beta);
            oddSum += taps[static_cast<size_t>(index)];
        }
    }

    // Exact unity at DC: the side taps sum to one half.
    for (int index = 0; index < length; ++index)
        if ((index - centre) % 2 != 0)
            taps[static_cast<size_t>(index)] *= 0.5 / oddSum;

    return taps;
}

std::vector<double> averagingCorrection(double passEdge, int halfLength)
{
    // Least squares on a grid: cos(w/2) * G(w) = 1 across the passband, and
    // G held near its band-edge value above the stopband edge so it does not
    // eat into the low-pass's attenuation.
    const int unknowns = halfLength + 1;
    std::vector<std::vector<double>> normal(static_cast<size_t>(unknowns), std::vector<double>(static_cast<size_t>(unknowns), 0.0));
    std::vector<double> right(static_cast<size_t>(unknowns), 0.0);
    const double edgeGain = 1.0 / std::cos(pi * passEdge);
    const double stopEdge = 0.5 - passEdge;

    auto addRow = [&](double w, double scale, double target, double weight) {
        std::vector<double> row(static_cast<size_t>(unknowns));
        row[0] = scale;
        for (int k = 1; k < unknowns; ++k)
            row[static_cast<size_t>(k)] = 2.0 * std::cos(k * w) * scale;

        for (int i = 0; i < unknowns; ++i)
        {
            for (int j = 0; j < unknowns; ++j)
                normal[static_cast<size_t>(i)][static_cast<size_t>(j)] += weight * row[static_cast<size_t>(i)] * row[static_cast<size_t>(j)];
            right[static_cast<size_t>(i)] += weight * row[static_cast<size_t>(i)] * target;
        }
    };

    constexpr int points = 400;
    for (int index = 0; index <= points; ++index)
    {
        const double f = passEdge * index / points;
        const double w = 2.0 * pi * f;
        addRow(w, std::cos(0.5 * w), 1.0, 1.0);
    }

    for (int index = 0; index <= points / 4; ++index)
    {
        const double f = stopEdge + (0.5 - stopEdge) * index / (points / 4);
        addRow(2.0 * pi * f, 1.0, edgeGain, 1.0e-3);
    }

    const auto a = solve(normal, right);
    std::vector<double> taps(static_cast<size_t>(2 * halfLength + 1), 0.0);
    taps[static_cast<size_t>(halfLength)] = a[0];

    for (int k = 1; k <= halfLength; ++k)
    {
        taps[static_cast<size_t>(halfLength - k)] = a[static_cast<size_t>(k)];
        taps[static_cast<size_t>(halfLength + k)] = a[static_cast<size_t>(k)];
    }

    return taps;
}

std::vector<double> topDecimator(double attenuationDb, double passEdge)
{
    const double transition = 0.5 - 2.0 * passEdge;
    int length = kaiserLength(attenuationDb, transition);
    if (length % 2 != 0)
        ++length;

    const double middle = (length - 1) * 0.5;
    const double beta = kaiserBeta(attenuationDb);
    std::vector<double> lowPass(static_cast<size_t>(length));

    for (int index = 0; index < length; ++index)
        lowPass[static_cast<size_t>(index)] = 0.5 * sinc(0.5 * (index - middle)) * kaiser(index, length, beta);

    const double sum = std::accumulate(lowPass.begin(), lowPass.end(), 0.0);
    for (auto& tap : lowPass)
        tap /= sum;

    const auto correction = averagingCorrection(passEdge, 4);
    std::vector<double> taps(lowPass.size() + correction.size() - 1, 0.0);

    for (size_t i = 0; i < lowPass.size(); ++i)
        for (size_t j = 0; j < correction.size(); ++j)
            taps[i + j] += lowPass[i] * correction[j];

    return taps;
}
} // namespace FirDesign

// ---------------------------------------------------------------------------

void HalfBandUp::setTaps(const std::vector<double>& halfBandTaps)
{
    const int n = static_cast<int>(halfBandTaps.size());
    c = (n - 1) / 2;
    k = (c - 1) / 2;
    evenTaps.clear();

    for (int index = 0; index < n; index += 2)
        evenTaps.push_back(static_cast<float>(2.0 * halfBandTaps[static_cast<size_t>(index)]));

    length = static_cast<int>(evenTaps.size());
    history.assign(static_cast<size_t>(2 * length), 0.0f);
    position = 0;
}

void HalfBandUp::reset()
{
    std::fill(history.begin(), history.end(), 0.0f);
    position = 0;
}

void HalfBandUp::process(const float* input, float* output, int n) noexcept
{
    float* const ring = history.data();
    const float* const taps = evenTaps.data();

    for (int m = 0; m < n; ++m)
    {
        // Newest sample lands at position; the window [position, position +
        // length) then holds newest-first.
        position = position == 0 ? length - 1 : position - 1;
        ring[position] = input[m];
        ring[position + length] = input[m];
        const float* window = ring + position;

        float sum = 0.0f;
        for (int i = 0; i < length; ++i)
            sum += taps[i] * window[i];

        output[2 * m] = sum;
        output[2 * m + 1] = window[k];
    }
}

void HalfBandDown::setTaps(const std::vector<double>& halfBandTaps)
{
    const int n = static_cast<int>(halfBandTaps.size());
    c = (n - 1) / 2;
    k = (c - 1) / 2;
    evenTaps.clear();

    for (int index = 0; index < n; index += 2)
        evenTaps.push_back(static_cast<float>(halfBandTaps[static_cast<size_t>(index)]));

    evenLength = static_cast<int>(evenTaps.size());
    evens.assign(static_cast<size_t>(2 * evenLength), 0.0f);
    oddLength = k + 1;
    odds.assign(static_cast<size_t>(2 * oddLength), 0.0f);
    evenPosition = oddPosition = 0;
}

void HalfBandDown::reset()
{
    std::fill(evens.begin(), evens.end(), 0.0f);
    std::fill(odds.begin(), odds.end(), 0.0f);
    evenPosition = oddPosition = 0;
}

void HalfBandDown::process(const float* input, float* output, int n) noexcept
{
    const float* const taps = evenTaps.data();

    for (int m = 0; m < n; ++m)
    {
        evenPosition = evenPosition == 0 ? evenLength - 1 : evenPosition - 1;
        evens[static_cast<size_t>(evenPosition)] = input[2 * m];
        evens[static_cast<size_t>(evenPosition + evenLength)] = input[2 * m];
        const float* window = evens.data() + evenPosition;

        float sum = 0.0f;
        for (int i = 0; i < evenLength; ++i)
            sum += taps[i] * window[i];

        // odds window, newest first, holds O[m-1], O[m-2], ...: O[m-k-1] is
        // index k.
        sum += 0.5f * odds[static_cast<size_t>(oddPosition + k)];
        output[m] = sum;

        oddPosition = oddPosition == 0 ? oddLength - 1 : oddPosition - 1;
        odds[static_cast<size_t>(oddPosition)] = input[2 * m + 1];
        odds[static_cast<size_t>(oddPosition + oddLength)] = input[2 * m + 1];
    }
}

void FirDecimator::setTaps(const std::vector<double>& design)
{
    taps.clear();
    for (double tap : design)
        taps.push_back(static_cast<float>(tap));

    length = static_cast<int>(taps.size());
    history.assign(static_cast<size_t>(2 * length), 0.0f);
    position = 0;
}

void FirDecimator::reset()
{
    std::fill(history.begin(), history.end(), 0.0f);
    position = 0;
}

void FirDecimator::process(const float* input, float* output, int n) noexcept
{
    float* const ring = history.data();
    const float* const coefficients = taps.data();

    for (int m = 0; m < n; ++m)
    {
        position = position == 0 ? length - 1 : position - 1;
        ring[position] = input[2 * m];
        ring[position + length] = input[2 * m];
        const float* window = ring + position;

        // window[j] is v[2m - j]; the taps are symmetric, so no reversal.
        float sum = 0.0f;
        for (int j = 0; j < length; ++j)
            sum += coefficients[j] * window[j];
        output[m] = sum;

        position = position == 0 ? length - 1 : position - 1;
        ring[position] = input[2 * m + 1];
        ring[position + length] = input[2 * m + 1];
    }
}

void DelayLine::setDelay(int samples)
{
    delaySamples = std::max(0, samples);
    buffer.assign(static_cast<size_t>(delaySamples + 1), 0.0f);
    position = 0;
}

void DelayLine::reset()
{
    std::fill(buffer.begin(), buffer.end(), 0.0f);
    position = 0;
}

void DelayLine::process(float* data, int n) noexcept
{
    if (delaySamples == 0)
        return;

    const int size = delaySamples + 1;

    for (int index = 0; index < n; ++index)
    {
        buffer[static_cast<size_t>(position)] = data[index];
        int read = position - delaySamples;
        if (read < 0)
            read += size;
        data[index] = buffer[static_cast<size_t>(read)];
        position = position + 1 == size ? 0 : position + 1;
    }
}

} // namespace lindirf

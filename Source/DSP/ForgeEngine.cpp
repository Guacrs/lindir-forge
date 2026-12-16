// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ForgeEngine.h"

#include <algorithm>
#include <cmath>

namespace lindirf
{
namespace
{
constexpr double stopbandDb = 100.0;
constexpr double passbandTopHz = 20000.0;
constexpr float smoothingSeconds = 0.02f;
constexpr float switchSeconds = 0.004f;
constexpr double thumpQ = 1.5;       // about +4 dB at the corner
constexpr double plainQ = 0.70710678;
constexpr double dcBlockHz = 5.0;
constexpr float envelopeAttackSeconds = 0.002f;
constexpr float envelopeReleaseSeconds = 0.06f;
// Auto takes back this share of the Drive knob's gain, so a typical level is
// loudest near the middle of the knob.
constexpr float autoShare = 0.5f;

inline float dbToGain(float db) noexcept { return std::pow(10.0f, db * 0.05f); }
} // namespace

constexpr int ForgeEngine::factors[qualityCount];

float ForgeEngine::driveGainDb(float drive, bool punish) noexcept
{
    return std::clamp(drive, driveMin, driveMax) / driveMax * driveRangeDb + (punish ? punishDb : 0.0f);
}

float ForgeEngine::autoGainDb(float drive) noexcept
{
    return -autoShare * driveGainDb(drive, false);
}

void ForgeEngine::OversampledPath::reset()
{
    for (auto& up : ups)
        up.reset();
    for (auto& down : downs)
        down.reset();
    top.reset();
    pad.reset();
    extra.reset();
    shaper.reset();
}

void ForgeEngine::prepare(double newSampleRate, int channels)
{
    sampleRate = newSampleRate;
    numChannelsPrepared = std::clamp(channels, 1, maxChannels);

    const double passHz = std::min(passbandTopHz, 0.4535 * sampleRate);

    for (int q = 0; q < qualityCount; ++q)
    {
        const int factor = factors[q];
        const int stages = factor == 2 ? 1 : (factor == 4 ? 2 : 3);
        std::vector<std::vector<double>> halfBands;

        for (int stage = 0; stage < stages; ++stage)
        {
            const double highRate = sampleRate * static_cast<double>(1 << (stage + 1));
            const double passEdge = passHz / highRate;
            halfBands.push_back(FirDesign::halfBand(stopbandDb, 0.5 - 2.0 * passEdge));
        }

        const auto topTaps = FirDesign::topDecimator(stopbandDb, passHz / (sampleRate * factor));

        // Latency in top-rate samples: every up stage, the averaging's half
        // sample, the top decimator, and the lower down stages.
        double topSamples = 0.5;
        int centres[3] = { 0, 0, 0 };

        for (int stage = 0; stage < stages; ++stage)
        {
            centres[stage] = (static_cast<int>(halfBands[static_cast<size_t>(stage)].size()) - 1) / 2;
            const int scale = 1 << (stages - 1 - stage);
            topSamples += centres[stage] * scale;            // up
            if (stage < stages - 1)
                topSamples += centres[stage] * scale;        // down
        }

        topSamples += (static_cast<double>(topTaps.size()) - 1.0) * 0.5;
        const long long whole = std::llround(topSamples);
        const int pad = static_cast<int>((factor - whole % factor) % factor);
        natural[static_cast<size_t>(q)] = static_cast<int>((whole + pad) / factor);

        for (auto& channel : channelState)
        {
            auto& path = channel.paths[static_cast<size_t>(q)];
            path.ups.assign(static_cast<size_t>(stages), {});
            path.downs.assign(static_cast<size_t>(std::max(0, stages - 1)), {});

            for (int stage = 0; stage < stages; ++stage)
            {
                path.ups[static_cast<size_t>(stage)].setTaps(halfBands[static_cast<size_t>(stage)]);
                if (stage < stages - 1)
                    path.downs[static_cast<size_t>(stage)].setTaps(halfBands[static_cast<size_t>(stage)]);
            }

            path.top.setTaps(topTaps);
            path.pad.setDelay(pad);
        }
    }

    latency = *std::max_element(natural.begin(), natural.end());

    for (auto& channel : channelState)
    {
        channel.dry.setDelay(latency);
        for (int q = 0; q < qualityCount; ++q)
            channel.paths[static_cast<size_t>(q)].extra.setDelay(latency - natural[static_cast<size_t>(q)]);
        channel.dc.prepare(sampleRate, dcBlockHz);
    }

    scratchA.assign(static_cast<size_t>(tick * 8), 0.0f);
    scratchB.assign(static_cast<size_t>(tick * 8), 0.0f);

    sampleCoefficient = 1.0f - std::exp(-1.0f / (smoothingSeconds * static_cast<float>(sampleRate)));
    tickCoefficient = 1.0f - std::exp(-static_cast<float>(tick) / (smoothingSeconds * static_cast<float>(sampleRate)));
    wetFadeStep = 1.0f / (switchSeconds * static_cast<float>(sampleRate));
    inStep = 1.0f / (0.01f * static_cast<float>(sampleRate));
    attackCoefficient = 1.0f - std::exp(-1.0f / (envelopeAttackSeconds * static_cast<float>(sampleRate)));
    releaseCoefficient = 1.0f - std::exp(-1.0f / (envelopeReleaseSeconds * static_cast<float>(sampleRate)));

    prepared = true;
    reset();
    setSettings(settings, true);
}

void ForgeEngine::reset()
{
    for (auto& channel : channelState)
    {
        channel.dry.reset();
        for (auto* filter : { &channel.lowCut, &channel.toneLow, &channel.toneHigh, &channel.fluxIn, &channel.fluxOut,
                              &channel.styleShelf, &channel.styleLowCut, &channel.highCutGentle, &channel.highCutSteepA,
                              &channel.highCutSteepB, &channel.highCutSteepC })
            filter->reset();
        channel.dc.reset();
        for (auto& path : channel.paths)
            path.reset();
        channel.envelope = 0.0f;
    }

    counter = 0;
    heatPeak.store(0.0f, std::memory_order_relaxed);
}

void ForgeEngine::setSettings(const ForgeSettings& newSettings, bool snap) noexcept
{
    settings = newSettings;
    settings.quality = std::clamp(settings.quality, 0, qualityCount - 1);

    driveDb.target = driveGainDb(settings.drive, settings.punish);
    autoDb.target = settings.autoGain ? autoGainDb(settings.drive) : 0.0f;
    outputGain.target = dbToGain(settings.outputDb);
    mix.target = std::clamp(settings.mix, 0.0f, 1.0f);

    lowCutHz.target = settings.lowCutHz > 0.0f ? settings.lowCutHz : lowCutOffBelow;
    lowCutOn.target = settings.lowCutHz > 0.0f ? 1.0f : 0.0f;
    thumpAmount.target = settings.thump ? 1.0f : 0.0f;
    tone.target = settings.tone;
    highCutHz.target = settings.highCutHz > 0.0f ? settings.highCutHz : highCutOffAbove;
    highCutOn.target = settings.highCutHz > 0.0f ? 1.0f : 0.0f;
    steepAmount.target = settings.steep ? 1.0f : 0.0f;

    const bool changed = settings.style != activeStyle || settings.quality != activeQuality;

    if (snap)
    {
        for (auto* value : { &driveDb, &autoDb, &outputGain, &mix, &lowCutHz, &lowCutOn, &thumpAmount, &tone,
                             &highCutHz, &highCutOn, &steepAmount })
            value->snap();

        const bool qualityChanged = settings.quality != activeQuality;
        activeStyle = settings.style;
        activeQuality = settings.quality;
        activeStyleIndex.store(static_cast<int>(activeStyle), std::memory_order_relaxed);
        switchPending = false;
        wetFade = 1.0f;
        inAmount = settings.bypass ? 0.0f : 1.0f;

        if (prepared)
        {
            updateStyleFilters(true);
            if (qualityChanged)
                for (auto& channel : channelState)
                    channel.paths[static_cast<size_t>(activeQuality)].reset();
            updateFilters();
        }
    }
    else if (changed)
    {
        switchPending = true;
    }
}

void ForgeEngine::updateStyleFilters(bool resetStates) noexcept
{
    voicing = Voicing::forStyle(activeStyle);
    styleTrim = static_cast<float>(1.0 / Curve::slope(voicing, voicing.bias));

    const auto fluxIn = std::abs(voicing.fluxDb) > 1.0e-9 ? BiquadCoefficients::lowShelf(sampleRate, voicing.fluxHz, plainQ, voicing.fluxDb)
                                              : BiquadCoefficients::identity();
    const auto fluxOut = std::abs(voicing.fluxDb) > 1.0e-9 ? BiquadCoefficients::lowShelf(sampleRate, voicing.fluxHz, plainQ, -voicing.fluxDb)
                                               : BiquadCoefficients::identity();
    const auto shelf = std::abs(voicing.highShelfDb) > 1.0e-9
                           ? BiquadCoefficients::highShelf(sampleRate, voicing.highShelfHz, plainQ, voicing.highShelfDb)
                           : BiquadCoefficients::identity();
    const auto lowCut = voicing.lowCutHz > 0.0 ? BiquadCoefficients::onePoleHighPass(sampleRate, voicing.lowCutHz)
                                               : BiquadCoefficients::identity();

    for (auto& channel : channelState)
    {
        channel.fluxIn.setCoefficients(fluxIn);
        channel.fluxOut.setCoefficients(fluxOut);
        channel.styleShelf.setCoefficients(shelf);
        channel.styleLowCut.setCoefficients(lowCut);

        if (resetStates)
        {
            channel.fluxIn.reset();
            channel.fluxOut.reset();
            channel.styleShelf.reset();
            channel.styleLowCut.reset();
            channel.dc.reset();
            channel.envelope = 0.0f;
        }
    }
}

void ForgeEngine::updateFilters() noexcept
{
    const double lowHz = lowCutHz.current;
    const double q = plainQ + (thumpQ - plainQ) * thumpAmount.current;
    const double tilt = tone.current / toneMax * toneTiltDb;
    const double highHz = highCutHz.current;

    const auto lowCut = BiquadCoefficients::highPass(sampleRate, lowHz, q);
    const auto toneLow = BiquadCoefficients::lowShelf(sampleRate, toneHingeHz, 0.5, -tilt);
    const auto toneHigh = BiquadCoefficients::highShelf(sampleRate, toneHingeHz, 0.5, tilt);
    const auto gentle = BiquadCoefficients::onePoleLowPass(sampleRate, highHz);
    // Fifth-order Butterworth: one real pole and two pole pairs.
    const auto steepB = BiquadCoefficients::lowPass(sampleRate, highHz, 0.61803399);
    const auto steepC = BiquadCoefficients::lowPass(sampleRate, highHz, 1.61803399);

    for (auto& channel : channelState)
    {
        channel.lowCut.setCoefficients(lowCut);
        channel.toneLow.setCoefficients(toneLow);
        channel.toneHigh.setCoefficients(toneHigh);
        channel.highCutGentle.setCoefficients(gentle);
        channel.highCutSteepA.setCoefficients(gentle);
        channel.highCutSteepB.setCoefficients(steepB);
        channel.highCutSteepC.setCoefficients(steepC);
    }
}

float ForgeEngine::takeHeatDb() noexcept
{
    const float peak = heatPeak.exchange(0.0f, std::memory_order_relaxed);
    const float db = peak > 1.0e-5f ? 20.0f * std::log10(peak) : -100.0f;
    heatDb.store(db, std::memory_order_relaxed);
    return db;
}

void ForgeEngine::process(float* const* channels, int numChannels, int numSamples) noexcept
{
    numChannels = std::min(numChannels, maxChannels);
    int offset = 0;

    while (offset < numSamples)
    {
        const int inGrid = static_cast<int>(counter % tick);

        if (inGrid == 0)
        {
            // Control rate: filters, and a pending switch once the wet path
            // has faded out.
            for (auto* value : { &lowCutHz, &lowCutOn, &thumpAmount, &tone, &highCutHz, &highCutOn, &steepAmount })
                value->step(tickCoefficient);
            updateFilters();

            if (switchPending && wetFade <= 0.0f)
            {
                const bool qualityChanged = settings.quality != activeQuality;
                activeStyle = settings.style;
                activeQuality = settings.quality;
                activeStyleIndex.store(static_cast<int>(activeStyle), std::memory_order_relaxed);
                updateStyleFilters(true);

                for (auto& channel : channelState)
                {
                    if (qualityChanged)
                        channel.paths[static_cast<size_t>(activeQuality)].reset();
                    else
                        channel.paths[static_cast<size_t>(activeQuality)].shaper.reset();
                }

                switchPending = false;
            }
        }

        const int n = std::min(numSamples - offset, tick - inGrid);
        processTick(channels, numChannels, offset, n);
        offset += n;
        counter += n;
    }
}

void ForgeEngine::processTick(float* const* channels, int numChannels, int offset, int n) noexcept
{
    // Shared per-sample controls.
    for (int i = 0; i < n; ++i)
    {
        driveGain[static_cast<size_t>(i)] = dbToGain(driveDb.step(sampleCoefficient));
        autoGainLinear[static_cast<size_t>(i)] = dbToGain(autoDb.step(sampleCoefficient));
        outputLinear[static_cast<size_t>(i)] = outputGain.step(sampleCoefficient);
        mixAmount[static_cast<size_t>(i)] = mix.step(sampleCoefficient);

        if (switchPending)
            wetFade = std::max(0.0f, wetFade - wetFadeStep);
        else
            wetFade = std::min(1.0f, wetFade + wetFadeStep);
        fadeAmount[static_cast<size_t>(i)] = wetFade;

        inAmount = settings.bypass ? std::max(0.0f, inAmount - inStep) : std::min(1.0f, inAmount + inStep);
        inAmounts[static_cast<size_t>(i)] = inAmount;
    }

    // Fully bypassed for this whole tick: pass the delayed dry and skip the
    // curve. The 10 ms fade back in covers the wet path's stale state.
    if (settings.bypass && inAmounts[static_cast<size_t>(0)] <= 0.0f)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            channelState[static_cast<size_t>(ch)].dry.process(channels[ch] + offset, n);
        return;
    }

    const float lowOn = lowCutOn.current;
    const float highOn = highCutOn.current;
    const float steep = steepAmount.current;
    const int factor = factors[activeQuality];
    const int shift = factor == 2 ? 1 : (factor == 4 ? 2 : 3);
    float peak = 0.0f;

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto& state = channelState[static_cast<size_t>(ch)];
        auto& path = state.paths[static_cast<size_t>(activeQuality)];
        float* io = channels[ch] + offset;
        float* wetData = wetBuffer.data();
        float* dryData = dryBuffer.data();

        std::copy(io, io + n, dryData);
        state.dry.process(dryData, n);

        // Before the curve.
        for (int i = 0; i < n; ++i)
        {
            float x = io[i];
            const float cut = state.lowCut.process(x);
            x += lowOn * (cut - x);
            x = state.toneHigh.process(state.toneLow.process(x));
            x = state.fluxIn.process(x);
            x *= driveGain[static_cast<size_t>(i)];

            const float level = std::abs(x);
            state.envelope += (level > state.envelope ? attackCoefficient : releaseCoefficient) * (level - state.envelope);
            biasBuffer[static_cast<size_t>(i)] = static_cast<float>(voicing.bias + voicing.biasTracking * state.envelope);
            peak = std::max(peak, level);
            wetData[i] = x;
        }

        // Oversampled curve. Buffers alternate between the two scratch arrays.
        float* source = wetData;
        float* buffers[2] = { scratchA.data(), scratchB.data() };
        int which = 0;
        int length = n;

        for (auto& up : path.ups)
        {
            float* destination = buffers[which];
            up.process(source, destination, length);
            source = destination;
            length *= 2;
            which ^= 1;
        }

        float* topData = source;
        path.shaper.process(voicing, topData, length, biasBuffer.data(), shift);
        path.pad.process(topData, length);

        {
            float* destination = path.downs.empty() ? wetData : buffers[which];
            path.top.process(topData, destination, length / 2);
            source = destination;
            length /= 2;
            which ^= 1;
        }

        for (int stage = static_cast<int>(path.downs.size()) - 1; stage >= 0; --stage)
        {
            float* destination = stage == 0 ? wetData : buffers[which];
            path.downs[static_cast<size_t>(stage)].process(source, destination, length / 2);
            source = destination;
            length /= 2;
            which ^= 1;
        }

        path.extra.process(wetData, n);

        // After the curve, then the mix.
        for (int i = 0; i < n; ++i)
        {
            float y = state.dc.process(wetData[i]);
            y = state.fluxOut.process(y);
            y = state.styleLowCut.process(state.styleShelf.process(y)) * styleTrim;

            const float gentle = state.highCutGentle.process(y);
            const float steepOut = state.highCutSteepC.process(state.highCutSteepB.process(state.highCutSteepA.process(y)));
            const float cut = gentle + steep * (steepOut - gentle);
            y += highOn * (cut - y);

            y *= autoGainLinear[static_cast<size_t>(i)] * fadeAmount[static_cast<size_t>(i)];

            const float m = mixAmount[static_cast<size_t>(i)];
            const float processed = (dryData[i] * (1.0f - m) + y * m) * outputLinear[static_cast<size_t>(i)];
            const float in = inAmounts[static_cast<size_t>(i)];
            io[i] = in >= 1.0f ? processed : dryData[i] + in * (processed - dryData[i]);
        }
    }

    float previous = heatPeak.load(std::memory_order_relaxed);
    if (peak > previous)
        heatPeak.store(peak, std::memory_order_relaxed);
}

} // namespace lindirf

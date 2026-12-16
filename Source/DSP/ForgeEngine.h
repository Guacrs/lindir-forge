// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "DSP/Filters.h"
#include "DSP/Oversampler.h"
#include "DSP/Shaper.h"
#include "State/ParameterIDs.h"

#include <array>
#include <atomic>
#include <vector>

namespace lindirf
{

struct ForgeSettings
{
    Style style = Style::reel;
    float drive = driveDefault; // 0..10
    bool punish = false;
    float lowCutHz = 0.0f;      // 0 when off
    bool thump = false;
    float tone = 0.0f;          // -10..10
    float highCutHz = 0.0f;     // 0 when off
    bool steep = false;
    float outputDb = 0.0f;
    bool autoGain = true;
    float mix = 1.0f;           // 0..1
    int quality = qualityDefaultIndex;
    bool bypass = false;
};

// The whole signal path for up to two channels:
//
//   dry ─────────────────────────── delay (reported latency) ───────┐
//   in → Low Cut/Thump → Tone → flux → Drive → [oversampled ADAA     mix → Output
//        curve] → flux back → style tone → High Cut → Auto ─────────┘
//
// The oversampled section has a whole-sample latency in every quality
// setting, padded to the same total, so the dry path lines up to the sample
// and switching quality never changes the latency the host sees.
class ForgeEngine
{
public:
    static constexpr int maxChannels = 2;
    static constexpr int tick = 32; // control-rate grid, in samples
    static constexpr int factors[qualityCount] = { 2, 4, 8 };

    void prepare(double sampleRate, int channels);
    void reset();
    bool isPrepared() const noexcept { return prepared; }

    // Set targets. snap jumps every smoother to its target (first prepare,
    // session load).
    void setSettings(const ForgeSettings& settings, bool snap = false) noexcept;

    // In place. Does not allocate.
    void process(float* const* channels, int numChannels, int numSamples) noexcept;

    int getLatencySamples() const noexcept { return latency; }
    double getSampleRate() const noexcept { return sampleRate; }

    // Lock-free reads for the editor.
    float takeHeatDb() noexcept;     // peak level into the curve since last read, dB
    float getHeatDb() const noexcept { return heatDb.load(std::memory_order_relaxed); }
    Style getActiveStyle() const noexcept { return static_cast<Style>(activeStyleIndex.load(std::memory_order_relaxed)); }

    // Gain into the curve for a drive setting, dB. Shared with the editor.
    static float driveGainDb(float drive, bool punish) noexcept;
    // Wet level change applied by Auto for a drive setting, dB.
    static float autoGainDb(float drive) noexcept;
    // Latency for one quality setting before padding, base samples.
    int naturalLatency(int qualityIndex) const noexcept { return natural[static_cast<size_t>(qualityIndex)]; }

private:
    struct OversampledPath
    {
        std::vector<HalfBandUp> ups;
        std::vector<HalfBandDown> downs; // stage order, lowest rate first
        FirDecimator top;
        DelayLine pad;   // top rate, makes the latency whole
        DelayLine extra; // base rate, equalises the quality settings
        AdaaShaper shaper;

        void reset();
    };

    struct Channel
    {
        DelayLine dry;
        Biquad lowCut, toneLow, toneHigh, fluxIn, fluxOut, styleShelf, styleLowCut;
        Biquad highCutGentle, highCutSteepA, highCutSteepB, highCutSteepC;
        DcBlocker dc;
        std::array<OversampledPath, qualityCount> paths;
        float envelope = 0.0f;
    };

    struct Smoothed
    {
        float current = 0.0f, target = 0.0f;
        void snap() noexcept { current = target; }
        float step(float coefficient) noexcept
        {
            current += coefficient * (target - current);
            if (std::abs(target - current) < 1.0e-6f)
                current = target;
            return current;
        }
    };

    void updateFilters() noexcept;
    void updateStyleFilters(bool resetStates) noexcept;
    void processTick(float* const* channels, int numChannels, int offset, int n) noexcept;

    double sampleRate = 48000.0;
    int numChannelsPrepared = 2;
    bool prepared = false;
    int latency = 0;
    std::array<int, qualityCount> natural {};
    long long counter = 0;

    ForgeSettings settings;
    Style activeStyle = Style::reel;
    int activeQuality = qualityDefaultIndex;
    Voicing voicing;

    // Per-sample smoothers.
    Smoothed driveDb, autoDb, outputGain, mix;
    // Per-tick smoothers.
    Smoothed lowCutHz, lowCutOn, thumpAmount, tone, highCutHz, highCutOn, steepAmount;
    float sampleCoefficient = 0.0f, tickCoefficient = 0.0f;

    // Style and quality switches dip the wet path to silence and back.
    float wetFade = 1.0f, wetFadeStep = 0.0f;
    // 1 while in, 0 while bypassed; a 10 ms linear crossfade to the delayed dry.
    float inAmount = 1.0f, inStep = 0.0f;
    bool switchPending = false;

    float attackCoefficient = 0.0f, releaseCoefficient = 0.0f;

    std::array<Channel, maxChannels> channelState;
    std::array<float, tick> wetBuffer {}, dryBuffer {}, biasBuffer {};
    std::array<float, tick> driveGain {}, autoGainLinear {}, outputLinear {}, mixAmount {}, fadeAmount {}, inAmounts {};
    std::vector<float> scratchA, scratchB; // tick * 8, oversampled stages
    float styleTrim = 1.0f;

    std::atomic<float> heatDb { -100.0f };
    std::atomic<float> heatPeak { 0.0f };
    std::atomic<int> activeStyleIndex { 0 };
};

} // namespace lindirf

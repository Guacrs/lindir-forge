// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "TestHelpers.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace lindirf;
using namespace testing;
using Catch::Approx;

namespace
{
ForgeSettings clean()
{
    ForgeSettings s;
    s.drive = 0.0f;
    s.autoGain = false;
    return s;
}

// Gain of the whole path at one frequency for a quiet sine, in dB.
double gainDb(ForgeSettings settings, double hz, double rate = 48000.0, double levelDb = -40.0)
{
    Rig rig(rate);
    rig.settings = settings;
    rig.apply();
    const int samples = static_cast<int>(rate * 0.6);
    const double amplitude = fromDb(levelDb);
    const auto out = rig.run(sine(hz, amplitude, rate, samples));
    const int length = static_cast<int>(rate * 0.25);
    return toDb(std::abs(tone(out, hz, rate, samples - length, length)) / amplitude);
}
} // namespace

TEST_CASE("Latency is whole, the same in every quality setting, and the dry path lines up", "[engine]")
{
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        ForgeEngine engine;
        engine.prepare(rate, 2);
        const int latency = engine.getLatencySamples();
        INFO(rate << " Hz latency " << latency);
        CHECK(latency > 0);
        CHECK(latency < 128);

        for (int q = 0; q < qualityCount; ++q)
            CHECK(engine.naturalLatency(q) <= latency);
    }
}

TEST_CASE("Mix at 0% is the input, delayed, to the bit", "[engine][mix]")
{
    Rig rig;
    rig.settings.drive = 10.0f;
    rig.settings.style = Style::pentode;
    rig.settings.mix = 0.0f;
    rig.apply();

    const auto input = noise(20000, 0.5);
    const auto out = rig.run(input, 97);
    const int latency = rig.engine.getLatencySamples();

    double worst = 0.0;
    for (size_t i = static_cast<size_t>(latency); i < out.size(); ++i)
        worst = std::max(worst, static_cast<double>(std::abs(out[i] - input[i - static_cast<size_t>(latency)])));
    CHECK(toDb(worst) < -140.0);
}

TEST_CASE("Mix at 50% shows no comb filter against the dry path", "[engine][mix]")
{
    // Reel at Drive 0 is close to a straight wire, so the half-and-half mix
    // should sit within 0.1 dB of the in-phase sum of the two paths.
    for (double hz : { 200.0, 1000.0, 5000.0, 10000.0, 15000.0, 20000.0 })
    {
        auto wetOnly = clean();
        auto halfMix = clean();
        halfMix.mix = 0.5f;

        const double wet = fromDb(gainDb(wetOnly, hz));
        const double mixed = fromDb(gainDb(halfMix, hz));
        const double inPhase = 0.5 + 0.5 * wet;
        INFO(hz << " Hz: mixed " << toDb(mixed) << " dB, in-phase sum " << toDb(inPhase) << " dB");
        CHECK(std::abs(toDb(mixed) - toDb(inPhase)) < 0.1);
    }
}

TEST_CASE("Output does not depend on the host's block size", "[engine]")
{
    const auto input = noise(9000, 0.6);
    std::vector<float> reference;

    for (int block : { 512, 1, 7, 64, 333 })
    {
        Rig rig;
        rig.settings.style = Style::triode;
        rig.settings.drive = 7.0f;
        rig.settings.lowCutHz = 80.0f;
        rig.settings.highCutHz = 9000.0f;
        rig.settings.steep = true;
        rig.settings.mix = 0.7f;
        rig.apply();
        const auto out = rig.run(input, block);

        if (reference.empty())
        {
            reference = out;
            continue;
        }

        double worst = 0.0;
        for (size_t i = 0; i < out.size(); ++i)
            worst = std::max(worst, static_cast<double>(std::abs(out[i] - reference[i])));
        INFO("block " << block);
        CHECK(worst < 1.0e-6);
    }
}

TEST_CASE("Leading harmonic per style matches the original", "[engine][harmonics]")
{
    // Third-party measurements of the original: Console, Triode and Pentode
    // lead with the 2nd harmonic, Reel and Germanium with the 3rd.
    const bool evenLeads[] = { false, true, false, true, true };
    const double rate = 48000.0;
    const int order = 15, length = 1 << order;

    for (int s = 0; s < styleCount; ++s)
    {
        Rig rig(rate);
        rig.settings.style = static_cast<Style>(s);
        rig.settings.drive = 3.0f;
        rig.apply();
        const auto out = rig.run(sine(1000.0, fromDb(-12.0), rate, length + 8192));
        const auto magnitude = spectrum(out, 8192, order);

        auto at = [&](double hz)
        {
            const int bin = static_cast<int>(std::lround(hz * length / rate));
            double best = 0.0;
            for (int b = bin - 3; b <= bin + 3; ++b)
                best = std::max(best, magnitude[static_cast<size_t>(b)]);
            return best;
        };

        const double h2 = toDb(at(2000.0) / at(1000.0));
        const double h3 = toDb(at(3000.0) / at(1000.0));
        INFO(styleNames[s] << ": H2 " << h2 << " dB, H3 " << h3 << " dB");
        CHECK((h2 > h3) == evenLeads[s]);
        CHECK(std::max(h2, h3) > -60.0); // audible colour at Drive 3
        CHECK(std::max(h2, h3) < -10.0); // not yet heavy
    }
}

TEST_CASE("Aliasing stays low, and very low at ordinary settings", "[engine][aliasing]")
{
    // A 5 kHz sine at 44.1 kHz; the worst non-harmonic component, relative to
    // the fundamental. Pentode at Drive 10 and -1 dBFS is close to a square
    // wave, the hardest case there is; Triode at Drive 5 and -12 dBFS is an
    // ordinary setting. Measured values are in docs/measurements.md.
    struct Case { Style style; float drive; double levelDb; double limits[qualityCount]; };
    const Case cases[] = { { Style::pentode, 10.0f, -1.0, { -35.0, -48.0, -65.0 } },
                           { Style::triode, 5.0f, -12.0, { -78.0, -90.0, -90.0 } } };
    const double rate = 44100.0;
    const int order = 15, length = 1 << order;

    for (const auto& c : cases)
        for (int q = 0; q < qualityCount; ++q)
        {
            Rig rig(rate);
            rig.settings.style = c.style;
            rig.settings.drive = c.drive;
            rig.settings.quality = q;
            rig.apply();
            const auto out = rig.run(sine(5000.0, fromDb(c.levelDb), rate, length + 8192));
            const auto magnitude = spectrum(out, 8192, order);

            double fundamental = 0.0, worst = 0.0;
            for (size_t b = 1; b < magnitude.size(); ++b)
            {
                const double hz = static_cast<double>(b) * rate / length;
                const double nearest = std::round(hz / 5000.0) * 5000.0;
                if (std::abs(hz - 5000.0) < 60.0)
                    fundamental = std::max(fundamental, magnitude[b]);
                else if (std::abs(hz - nearest) >= 60.0 && hz > 20.0)
                    worst = std::max(worst, magnitude[b]);
            }

            INFO(styleNames[static_cast<int>(c.style)] << " " << qualityNames[q] << ": worst alias "
                                                       << toDb(worst / fundamental) << " dB");
            CHECK(toDb(worst / fundamental) < c.limits[q]);
        }
}

TEST_CASE("Turning Drive fast makes no click", "[engine]")
{
    Rig rig;
    rig.settings.drive = 0.0f;
    rig.apply();
    const auto input = sine(110.0, fromDb(-12.0), 48000.0, 48000);
    std::vector<float> out;

    // Jump Drive from 0 to 10 partway through, without snapping.
    const std::vector<float> first(input.begin(), input.begin() + 12000);
    const std::vector<float> second(input.begin() + 12000, input.end());
    out = rig.run(first);
    rig.settings.drive = 10.0f;
    rig.apply(false);
    const auto rest = rig.run(second);
    out.insert(out.end(), rest.begin(), rest.end());

    double steadyStep = 0.0, switchStep = 0.0;
    for (size_t i = 1; i < out.size(); ++i)
    {
        const double step = std::abs(out[i] - out[i - 1]);
        if (i > 36000)
            steadyStep = std::max(steadyStep, step);
        else if (i > 12000)
            switchStep = std::max(switchStep, step);
    }

    CHECK(switchStep <= steadyStep * 1.25);
}

TEST_CASE("Silence after a loud passage decays to zero with no denormals or NaN", "[engine]")
{
    Rig rig;
    rig.settings.drive = 10.0f;
    rig.settings.punish = true;
    rig.settings.lowCutHz = 30.0f;
    rig.settings.thump = true;
    rig.apply();

    auto input = noise(24000, 1.0);
    input.resize(24000 + 96000, 0.0f);
    const auto out = rig.run(input);

    for (float value : out)
        REQUIRE(std::isfinite(value));

    double tail = 0.0;
    for (size_t i = out.size() - 4800; i < out.size(); ++i)
    {
        tail = std::max(tail, static_cast<double>(std::abs(out[i])));
        CHECK((out[i] == 0.0f || std::abs(out[i]) >= std::numeric_limits<float>::min()));
    }
    CHECK(tail < 1.0e-6);
}

TEST_CASE("Auto keeps the level close, loudest near the middle of Drive", "[engine][auto]")
{
    for (int s = 0; s < styleCount; ++s)
    {
        std::vector<double> levels;
        for (int d = 0; d <= 10; ++d)
        {
            Rig rig;
            rig.settings.style = static_cast<Style>(s);
            rig.settings.drive = static_cast<float>(d);
            rig.apply();
            const auto input = sine(220.0, fromDb(-15.0), 48000.0, 36000);
            const auto out = rig.run(input);
            levels.push_back(toDb(rms(out, 12000, 24000) / rms(input, 12000, 24000)));
        }

        const auto loudest = std::max_element(levels.begin(), levels.end()) - levels.begin();
        const auto spread = *std::max_element(levels.begin(), levels.end()) - *std::min_element(levels.begin(), levels.end());
        INFO(styleNames[s] << ": loudest at Drive " << loudest << ", spread " << spread << " dB");
        CHECK(loudest >= 3);
        CHECK(loudest <= 7);
        CHECK(spread < 12.0);
    }
}

TEST_CASE("Punish adds 20 dB into the curve", "[engine]")
{
    float heat[2] {};
    for (int p = 0; p < 2; ++p)
    {
        Rig rig;
        rig.settings.drive = 2.0f;
        rig.settings.punish = p == 1;
        rig.apply();
        rig.run(sine(1000.0, fromDb(-30.0), 48000.0, 9600));
        rig.engine.takeHeatDb();
        rig.run(sine(1000.0, fromDb(-30.0), 48000.0, 4800));
        heat[p] = rig.engine.takeHeatDb();
    }
    CHECK(heat[1] - heat[0] == Approx(20.0).margin(0.5));
    CHECK(ForgeEngine::driveGainDb(10.0f, true) - ForgeEngine::driveGainDb(10.0f, false) == Approx(20.0f));
}

TEST_CASE("High Cut falls at 6 dB per octave, or 30 with Steep", "[engine][filters]")
{
    // Measured an octave or more above the corner and well below Nyquist,
    // where the digital filters still follow their analogue slopes.
    for (bool steep : { false, true })
    {
        auto off = clean();
        auto on = clean();
        on.highCutHz = steep ? 1000.0f : 250.0f;
        on.steep = steep;

        const double at2k = gainDb(on, 2000.0, 48000.0, -12.0) - gainDb(off, 2000.0, 48000.0, -12.0);
        const double at4k = gainDb(on, 4000.0, 48000.0, -12.0) - gainDb(off, 4000.0, 48000.0, -12.0);
        const double slope = at4k - at2k;
        INFO((steep ? "steep" : "gentle") << " slope " << slope << " dB/oct");
        if (steep)
            CHECK(slope == Approx(-30.0).margin(2.0));
        else
            CHECK(slope == Approx(-6.0).margin(0.75));
    }
}

TEST_CASE("Low Cut falls at 12 dB per octave, and Thump adds a bump", "[engine][filters]")
{
    auto off = clean();
    auto on = clean();
    on.lowCutHz = 400.0f;

    const double at50 = gainDb(on, 50.0) - gainDb(off, 50.0);
    const double at100 = gainDb(on, 100.0) - gainDb(off, 100.0);
    CHECK(at100 - at50 == Approx(12.0).margin(1.0));
    CHECK(gainDb(on, 400.0) - gainDb(off, 400.0) == Approx(-3.0).margin(0.5));

    auto thump = on;
    thump.thump = true;
    double bump = -100.0;
    for (double hz = 300.0; hz <= 900.0; hz += 25.0)
        bump = std::max(bump, gainDb(thump, hz) - gainDb(off, hz));
    INFO("Thump peak " << bump << " dB");
    CHECK(bump > 2.5);
    CHECK(bump < 5.0);
}

TEST_CASE("Tone tilts about 6 dB each way around 800 Hz", "[engine][filters]")
{
    auto flat = clean();
    auto bright = clean();
    bright.tone = 10.0f;
    auto dark = clean();
    dark.tone = -10.0f;

    CHECK(gainDb(bright, 16000.0) - gainDb(flat, 16000.0) == Approx(6.0).margin(1.0));
    CHECK(gainDb(bright, 30.0) - gainDb(flat, 30.0) == Approx(-6.0).margin(1.0));
    CHECK(gainDb(dark, 16000.0) - gainDb(flat, 16000.0) == Approx(-6.0).margin(1.0));
    CHECK(std::abs(gainDb(bright, 800.0) - gainDb(flat, 800.0)) < 0.5);
}

TEST_CASE("Drive 0 colour per style follows the original's measured tone", "[engine][styles]")
{
    // Relative to 1 kHz. Third-party measurements of the original at Drive 0:
    // Console +2.6 dB, Germanium -2.6 dB and Triode +1.9 dB at 16 kHz;
    // Pentode -6.6 dB at 20 Hz; Reel within half a dB.
    struct Target { Style style; double hz; double db; };
    const Target targets[] = {
        { Style::reel, 16000.0, 0.0 },      { Style::reel, 20.0, 0.0 },
        { Style::console, 16000.0, 2.6 },   { Style::germanium, 16000.0, -2.6 },
        { Style::triode, 16000.0, 1.9 },    { Style::pentode, 20.0, -6.6 },
    };

    for (const auto& target : targets)
    {
        auto settings = clean();
        settings.style = target.style;
        const double relative = gainDb(settings, target.hz) - gainDb(settings, 1000.0);
        INFO(styleNames[static_cast<int>(target.style)] << " at " << target.hz << " Hz: " << relative << " dB");
        CHECK(relative == Approx(target.db).margin(0.75));
    }
}

TEST_CASE("Bypass fades to the delayed input and back", "[engine]")
{
    Rig rig;
    rig.settings.drive = 8.0f;
    rig.apply();
    const auto input = noise(48000, 0.5);
    const std::vector<float> first(input.begin(), input.begin() + 4800);
    rig.run(first);

    rig.settings.bypass = true;
    rig.apply(false);
    const std::vector<float> second(input.begin() + 4800, input.end());
    const auto out = rig.run(second);
    const int latency = rig.engine.getLatencySamples();

    // After the 10 ms fade, the output is the input, delayed.
    double worst = 0.0;
    for (size_t i = 2400; i < out.size(); ++i)
        worst = std::max(worst, static_cast<double>(std::abs(out[i] - input[4800 + i - static_cast<size_t>(latency)])));
    CHECK(worst < 1.0e-6);
}

TEST_CASE("Switching style or quality keeps the latency and stays finite", "[engine]")
{
    Rig rig;
    rig.settings.drive = 6.0f;
    rig.apply();
    const int latency = rig.engine.getLatencySamples();
    auto input = noise(4800, 0.5);

    for (int s = 0; s < styleCount; ++s)
        for (int q = 0; q < qualityCount; ++q)
        {
            rig.settings.style = static_cast<Style>(s);
            rig.settings.quality = q;
            rig.apply(false);
            const auto out = rig.run(input, 128);
            for (float value : out)
                REQUIRE(std::isfinite(value));
            CHECK(rig.engine.getLatencySamples() == latency);
        }
}

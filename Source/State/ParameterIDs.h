// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

namespace lindirf
{
namespace ParameterIDs
{
// Ids are fixed once shipped. New parameters are appended after these so an
// older session still opens.
inline constexpr const char* style = "style";
inline constexpr const char* drive = "drive";
inline constexpr const char* punish = "punish";
inline constexpr const char* lowCut = "lowCut";
inline constexpr const char* thump = "thump";
inline constexpr const char* tone = "tone";
inline constexpr const char* highCut = "highCut";
inline constexpr const char* steep = "steep";
inline constexpr const char* output = "output";
inline constexpr const char* autoGain = "auto";
inline constexpr const char* mix = "mix";
inline constexpr const char* quality = "quality";
inline constexpr const char* bypass = "bypass";
} // namespace ParameterIDs

inline constexpr int schemaVersion = 1;

// Styles, in parameter order. Each is an original voicing aimed at one of the
// five circuit families the research doc describes.
enum class Style
{
    reel = 0,      // tape-machine record preamp
    console,       // valve-to-transistor mixing console channel
    germanium,     // germanium transistor channel amplifier
    triode,        // triode valve stage, even harmonics
    pentode        // pentode valve stage, harder edge
};

inline constexpr const char* styleNames[] = { "Reel", "Console", "Germanium", "Triode", "Pentode" };
inline constexpr int styleCount = 5;
inline constexpr int styleDefaultIndex = 0;

inline constexpr float driveMin = 0.0f;
inline constexpr float driveMax = 10.0f;
inline constexpr float driveDefault = 3.0f;
// Drive 0 to 10 spans this many dB of gain into the curve.
inline constexpr float driveRangeDb = 36.0f;
inline constexpr float punishDb = 20.0f;

// Low Cut: values below lowCutOffBelow read as Off.
inline constexpr float lowCutMin = 15.0f;
inline constexpr float lowCutMax = 1000.0f;
inline constexpr float lowCutOffBelow = 20.0f;
inline constexpr float lowCutDefault = lowCutMin;
inline constexpr float thumpDb = 4.0f;

// Tone: -10 dark to +10 bright, a tilt around toneHingeHz.
inline constexpr float toneMin = -10.0f;
inline constexpr float toneMax = 10.0f;
inline constexpr float toneTiltDb = 6.0f; // each end of the tilt at full turn
inline constexpr float toneHingeHz = 800.0f;

// High Cut: values above highCutOffAbove read as Off.
inline constexpr float highCutMin = 1000.0f;
inline constexpr float highCutMax = 22000.0f;
inline constexpr float highCutOffAbove = 20000.0f;
inline constexpr float highCutDefault = highCutMax;

inline constexpr float outputMin = -24.0f;
inline constexpr float outputMax = 12.0f;

inline constexpr const char* qualityNames[] = { "2x", "4x", "8x" };
inline constexpr int qualityCount = 3;
inline constexpr int qualityDefaultIndex = 1; // 4x: well under -90 dB of aliasing at ordinary settings

} // namespace lindirf

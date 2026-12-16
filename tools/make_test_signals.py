#!/usr/bin/env python3
# Copyright (c) 2026 Guacrs
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the test signals for reference renders, as 24-bit 48 kHz WAVs.

Usage: python3 tools/make_test_signals.py OUTPUT_FOLDER

Every file starts with one second of silence and a click, so renders can be
lined up to the sample whatever the plug-in's latency.
"""
import math
import os
import random
import struct
import sys
import wave

RATE = 48000


def db(value):
    return 10.0 ** (value / 20.0)


def lead_in():
    samples = [0.0] * RATE
    samples[RATE // 2] = 0.5
    return samples + [0.0] * (RATE // 2)


def write(folder, name, samples):
    path = os.path.join(folder, name)
    with wave.open(path, "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(3)
        out.setframerate(RATE)
        frames = bytearray()
        for value in samples:
            v = max(-1.0, min(1.0, value))
            frames += struct.pack("<i", int(round(v * 8388607.0)))[:3]
        out.writeframes(bytes(frames))
    print("wrote", path)


def sweep(seconds=10.0, start=20.0, end=20000.0, level=-12.0):
    n = int(seconds * RATE)
    k = math.log(end / start)
    out = []
    for i in range(n):
        t = i / RATE
        phase = 2.0 * math.pi * start * seconds / k * (math.exp(t / seconds * k) - 1.0)
        out.append(db(level) * math.sin(phase))
    return out


def level_ramp(hz=1000.0, seconds=12.0, low=-48.0, high=0.0):
    n = int(seconds * RATE)
    return [db(low + (high - low) * i / n) * math.sin(2.0 * math.pi * hz * i / RATE) for i in range(n)]


def steady(hz, level, seconds=3.0):
    n = int(seconds * RATE)
    return [db(level) * math.sin(2.0 * math.pi * hz * i / RATE) for i in range(n)]


def drums(seconds=8.0):
    random.seed(7)
    n = int(seconds * RATE)
    out = [0.0] * n
    beat = RATE // 2
    for start in range(0, n, beat):
        for i in range(min(beat, n - start)):
            t = i / RATE
            kick = 0.6 * math.exp(-t * 14.0) * math.sin(2.0 * math.pi * (50.0 + 110.0 * math.exp(-t * 35.0)) * t)
            out[start + i] += kick
        snare_at = start + beat // 2
        for i in range(min(beat // 2, n - snare_at)):
            t = i / RATE
            noise = random.uniform(-1.0, 1.0)
            out[snare_at + i] += 0.35 * math.exp(-t * 22.0) * (noise + 0.6 * math.sin(2.0 * math.pi * 190.0 * t))
    for i in range(0, n, beat // 4):
        for j in range(min(RATE // 40, n - i)):
            out[i + j] += 0.08 * math.exp(-j / RATE * 90.0) * random.uniform(-1.0, 1.0)
    return out


def bass(seconds=8.0):
    notes = [41.2, 41.2, 55.0, 49.0, 41.2, 61.7, 55.0, 49.0]
    n = int(seconds * RATE)
    step = n // len(notes)
    out = []
    phase = 0.0
    for i in range(n):
        hz = notes[min(i // step, len(notes) - 1)]
        phase += 2.0 * math.pi * hz / RATE
        t = (i % step) / RATE
        envelope = 0.5 * (1.0 - math.exp(-t * 200.0)) * math.exp(-t * 0.8)
        out.append(envelope * (math.sin(phase) + 0.25 * math.sin(2.0 * phase) + 0.1 * math.sin(3.0 * phase)))
    return out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    folder = sys.argv[1]
    os.makedirs(folder, exist_ok=True)
    write(folder, "01-sweep-20Hz-20kHz-minus12dBFS.wav", lead_in() + sweep())
    write(folder, "02-sweep-20Hz-20kHz-minus30dBFS.wav", lead_in() + sweep(level=-30.0))
    write(folder, "03-1kHz-ramp-minus48-to-0dBFS.wav", lead_in() + level_ramp())
    write(folder, "04-1kHz-minus12dBFS.wav", lead_in() + steady(1000.0, -12.0))
    write(folder, "05-5kHz-minus1dBFS.wav", lead_in() + steady(5000.0, -1.0))
    write(folder, "06-220Hz-minus15dBFS.wav", lead_in() + steady(220.0, -15.0))
    write(folder, "07-drums.wav", lead_in() + drums())
    write(folder, "08-bass.wav", lead_in() + bass())


if __name__ == "__main__":
    main()

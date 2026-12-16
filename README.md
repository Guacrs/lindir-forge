# Lindir Forge

A saturation Audio Unit for Logic Pro, modelled on the behaviour of Soundtoys
Decapitator, with its own look. Personal use. Stage 1 is a straight clone of
the original's controls and character; improvements come after it matches.

![Editor](docs/editor.png)

## Controls

- **Styles:** Reel, Console, Germanium, Triode and Pentode, after the
  original's A, E, N, T and P.
- **Drive** 0 to 10 (0 to 36 dB into the curve) and **Punish** (+20 dB more).
- **Low Cut** (12 dB/oct, Off at the bottom) with **Thump** (a bump at the
  corner), **Tone** (tilt around 800 Hz, about 6 dB each way), **High Cut**
  (6 dB/oct, Off at the top) with **Steep** (30 dB/oct).
- **Mix**, **Output**, **Auto** (keeps the level close as Drive rises).
- **Oversampling** 2x, 4x (default) or 8x. Latency is the same in all three.

## How it works

Each style is a filter, an asymmetric curve with level-dependent bias, and a
filter after it. The curve runs oversampled with first-order antiderivative
anti-aliasing; the decimation filter corrects the antiderivative's droop and
lands the whole path on a whole number of samples, so the dry signal lines up
exactly and Mix never combs. `docs/measurements.md` compares the results with
the original's published measurements.

## Build

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

The Audio Unit builds on macOS only; the tests and tools build anywhere JUCE
does. `build/.../LindirForgeMeasure` prints the bench report.

CI runs only when started by hand from the Actions tab, or on a version tag.

## Reference renders

`python3 tools/make_test_signals.py signals/` writes the test signals used to
match the original: sweeps, a level ramp, steady tones, drums and bass.

## Licence

GPL-3.0-or-later. Built with JUCE. Not affiliated with Soundtoys.

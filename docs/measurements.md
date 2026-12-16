# Lindir Forge bench report

Numbers from `LindirForgeMeasure` (built with the tests; CI prints them on every
run). The target column is the voicing each style is tuned to.

## Leading harmonic

1 kHz at -12 dBFS, Drive 3, Auto on, 4x. dB relative to the fundamental.

| Style | H2 | H3 | Leads | Target |
|---|---|---|---|---|
| Reel | -35.7 | -25.2 | H3 | H3 |
| Console | -20.7 | -25.0 | H2 | H2 |
| Germanium | -32.4 | -27.4 | H3 by 5.0 dB | H3 by 6.4 dB |
| Triode | -20.4 | -28.8 | H2 by 8.4 dB | H2 by 6.3 dB |
| Pentode | -20.3 | -28.1 | H2 | H2 |

Germanium and Triode are within about 2 dB of their targets and still being
tuned.

## Tone at Drive 0

-30 dBFS sine, relative to 1 kHz.

| Style | Measured | Target |
|---|---|---|
| Reel | 0.0 dB at 16 kHz, -0.3 dB at 20 Hz | flat |
| Console | +2.8 dB at 16 kHz | +2.6 dB |
| Germanium | -2.8 dB at 16 kHz | -2.6 dB |
| Triode | +2.0 dB at 16 kHz | +1.9 dB |
| Pentode | -6.9 dB at 20 Hz | -6.6 dB |

The whole path sits 0.4 dB under unity at Drive 0 with Auto off (the curve's
small-signal gain after its bias trim).

## Auto

220 Hz sine at -15 dBFS, output against input in dB, Drive 0 to 10.

| Style | 0 | 2 | 4 | 5 | 6 | 8 | 10 |
|---|---|---|---|---|---|---|---|
| Reel | -0.1 | 3.2 | 5.6 | 5.9 | 5.4 | 2.9 | -0.3 |
| Console | -0.1 | 3.1 | 5.2 | 5.5 | 5.2 | 3.0 | -0.1 |
| Germanium | -0.1 | 3.3 | 5.9 | 6.2 | 5.6 | 3.1 | -0.1 |
| Triode | -0.1 | 3.2 | 5.7 | 6.5 | 6.8 | 5.9 | 3.2 |
| Pentode | -0.3 | 2.9 | 5.3 | 5.7 | 5.2 | 3.0 | -0.1 |

With Auto on, every style is loudest around Drive 5.

## Aliasing

A 5 kHz sine at 44.1 kHz. Worst component that is not a harmonic, relative to
the fundamental.

| Case | 2x | 4x (default) | 8x |
|---|---|---|---|
| Pentode, Drive 10, -1 dBFS (close to a square wave) | -38.6 dB | -52.1 dB | -69.9 dB |
| Triode, Drive 5, -12 dBFS | -83.3 dB | -95.7 dB | -96.9 dB |
| Reel, Drive 7, -12 dBFS | -63.4 dB | -113.8 dB | -123.9 dB |

4x is the default because it keeps ordinary settings below -95 dB; 8x reaches
-70 dB even at full Drive on a 5 kHz tone.

## Latency

The same in every quality setting, so switching never moves the track. The dry
path is delayed by the same amount, so Mix never combs.

| Rate | Latency |
|---|---|
| 44.1 kHz | 79 samples |
| 48 kHz | 48 samples |
| 96 kHz | 19 samples |

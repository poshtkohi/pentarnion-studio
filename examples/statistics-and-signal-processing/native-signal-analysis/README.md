# Native Signal Analysis

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`butterworth-filtering-and-peak-properties.p`](butterworth-filtering-and-peak-properties.p) | Locate peaks in sampled data with `findpeaks`. |
| [`prime-fft-and-time-frequency.p`](prime-fft-and-time-frequency.p) | Compute a discrete Fourier transform with `fft`. |

## Project notes

Native signal workflows (extension19)

`prime-fft-and-time-frequency.p` exercises arbitrary-length/axis FFT, Welch, centered short-time Fourier analysis and inverse weighted overlap-add. With the default detrend="none" STFT, every original real sample is reconstructed.

`butterworth-filtering-and-peak-properties.p` designs a stable Butterworth lowpass, uses forward/reverse odd-reflection filtering, and reports topographic prominence, half-prominence widths, plateau metadata and parabolic refined positions.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)

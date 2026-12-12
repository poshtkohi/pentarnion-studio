# Native Statistical Analysis

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script |
| --- |
| [`distributions-and-histograms.p`](distributions-and-histograms.p) |
| [`native-statistic-and-dependent-block-bootstrap.p`](native-statistic-and-dependent-block-bootstrap.p) |

## Project notes

Native statistical workflows (extension19)

`distributions-and-histograms.p` uses Boost.Math distribution functions and seeded draws, then histplot. distrand returns values,seed,distribution,method. An omitted seed is drawn from Studio's shared session RNG and reported in the result.

`native-statistic-and-dependent-block-bootstrap.p` compiles a fixed-shape statistic once, resamples ordered blocks in shared-budget workers, and changes a trailing runtime parameter without recompiling its body. Moving/circular/stationary block methods expose their dependence assumptions and retain the requested seed.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)

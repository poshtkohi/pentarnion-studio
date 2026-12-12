# Structured parallel research

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

For a worksheet, open its `.pw` file and choose **Run All**.

## Included examples

| Script | Worksheet | What it demonstrates |
| --- | --- | --- |
| [`bounded-measurement-pipeline.p`](bounded-measurement-pipeline.p) | [`bounded-measurement-pipeline.pw`](bounded-measurement-pipeline.pw) | Sum a stream of measurements over a capacity-one channel. |
| [`shared-best-candidate.p`](shared-best-candidate.p) | [`shared-best-candidate.pw`](shared-best-candidate.pw) | Evaluate independent candidate scores. |
| [`condition-and-phased-team.p`](condition-and-phased-team.p) | [`condition-and-phased-team.pw`](condition-and-phased-team.pw) | Wait for a published value, then run three cooperating team members through two phases with one worker. |
| [`precision-and-ordered-folds.p`](precision-and-ordered-folds.p) | [`precision-and-ordered-folds.pw`](precision-and-ordered-folds.pw) | Compare exact and multiprecision task results and the effect of grouping on a Pentarnion product. |
| [`bracketed-algebra-ode-ensemble.p`](bracketed-algebra-ode-ensemble.p) | [`bracketed-algebra-ode-ensemble.pw`](bracketed-algebra-ode-ensemble.pw) | Integrate an ordinary-language callback over parameter rows. |
| [`concurrent-ode-parameter-fits.p`](concurrent-ode-parameter-fits.p) | [`concurrent-ode-parameter-fits.pw`](concurrent-ode-parameter-fits.pw) | Fit two datasets with native ODE sensitivities, using one task group and one coordinated two-worker budget. |

## Supporting files

- [`ensemble-algebra.json`](ensemble-algebra.json) · Data or settings

[Category guide](../README.md) · [All examples](../../README.md)

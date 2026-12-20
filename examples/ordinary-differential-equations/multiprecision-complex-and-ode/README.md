# Complex multiprecision and MPFR ODEs

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

For a worksheet, open its `.pw` file and choose **Run All**.

## Included examples

| Script | Worksheet | What it demonstrates |
| --- | --- | --- |
| [`complex-cancellation-and-branches.p`](complex-cancellation-and-branches.p) | [`complex-cancellation-and-branches.pw`](complex-cancellation-and-branches.pw) | Evaluate both coordinates at a chosen precision and recover a term of order 10⁻¹⁵⁰. |
| [`mpfr-ode-tangent-and-clock.p`](mpfr-ode-tangent-and-clock.p) | [`mpfr-ode-tangent-and-clock.pw`](mpfr-ode-tangent-and-clock.pw) | Check real decay, a small physical time increment, and an ordered Pentarnion product with exact radical structure constants. |
| [`mpfr-dense-linear-solve.p`](mpfr-dense-linear-solve.p) | [`mpfr-dense-linear-solve.pw`](mpfr-dense-linear-solve.pw) | Compare the same exact inputs at two working precisions and inspect the condition estimate separately from the residual. |

[Category guide](../README.md) · [All examples](../../README.md)

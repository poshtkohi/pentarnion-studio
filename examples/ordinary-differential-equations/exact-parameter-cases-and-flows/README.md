# Exact parameter cases and verified flows

Exact parameter cases and verified flows.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open [`exact-parameter-cases-and-flows.p`](exact-parameter-cases-and-flows.p) and choose **Run File** (F5).

For the worksheet, open [`exact-parameter-cases-and-flows.pw`](exact-parameter-cases-and-flows.pw) and choose **Run All**.

## Project notes

Run `exact-parameter-cases-and-flows.p` with penta-run or open the same-named worksheet in Studio and choose Run All. These examples use the optional native symbolic module and run without an external symbolic provider.

linear\_cases and quadratic\_cases classify exact real coefficient conditions. For nonlinear coefficient dependencies the symbolic guards remain explicit. Pass exact parameter values in rhs to specialize a branch.

diagonal\_first\_integral\_cases computes every viable affine rate branch for diagonal fields with up to three states. The branch basis\_rows select monomials from the exact value matrix. Degree one and two are supported.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)

# Native model and ODE fitting

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | — |
| [`ode_fit.p`](ode_fit.p) | Fit parameters against an ordinary differential equation with `odefit`. |
| [`pentarnion_fit.p`](pentarnion_fit.p) | Fit a model by least squares with `lsqfit`. |

## Project notes

- `main.p` — native curvefit with Ceres LM, Dogleg and independent Huber residual losses. Expected fitted line intercept1.04,slope1.98; changed data gives2,3 using the same cached model library; robust location is1.25 despite the outlier100. The four subplots show observations, fitted model, residuals and cost history. Covariance is an explicitly requested local linear/Gaussian approximation, estimated from weighted residual variance. It does not prove uniqueness.

- `ode_fit.p` — fit a decay rate and initial state simultaneously. Nonuniform observation times are exact native CVODES outputs. Compiler-generated J\_x and J\_theta drive forward trajectory sensitivities supplied to Ceres. Expected rate0.7 and initial state2.0. The script shows fitted trajectory and residuals.

- `pentarnion_fit.p` — all five coordinates of one Pentarnion unknown are fitted against the ordered native residual a\*p-target. Coefficient weights are explicit; the projected expected and fitted vectors overlap. No associative reordering.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)

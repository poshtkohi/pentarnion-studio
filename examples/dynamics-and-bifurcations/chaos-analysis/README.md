# Lyapunov spectra, stability and Poincare sections

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Analyze Lyapunov growth for a dynamical system with `lyapunov`. |
| [`lorenz.p`](lorenz.p) | Analyze Lyapunov growth for a dynamical system with `lyapunov`. |
| [`paper1_lyapunov.p`](paper1_lyapunov.p) | Analyze Lyapunov growth for a dynamical system with `lyapunov`. |

## Project notes

Open `project.pprj` and run `main.p`. It validates the exact flow spectrum \[-1,-2\], five copies of -0.5 for one Pentarnion contraction state, the discrete-map exponent log(0.5), stable-equilibrium classification and an event-localized oscillator return interval of 2\*pi. The figure shows running estimates and the actual trajectory/section samples.

`lorenz.p` independently checks the sum of finite-time exponents against the constant divergence -41/3. Individual exponents require observation/transient/ QR-interval/tolerance convergence studies and are not asserted as exact values.

`paper1_lyapunov.p` reuses the first-paper bracketing family and coefficient values. It is an analysis example, not a new proof that the published trajectory is chaotic or bounded. Changing A,B,eta or solver settings reuses the same native ODE body. Explicit multiplication grouping remains part of its cache identity.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)

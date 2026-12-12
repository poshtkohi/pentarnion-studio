# Exact scalar multiplicative Itô simulation

Use `sdesolve_geometric(rate,volatility,initial,options(duration=...,steps=...,paths=...,seed=...))`
to sample \(dX=\mu X\,dt+\sigma X\,dW\). Studio uses Gaussian Brownian increments
with exact geometric transitions at uniformly requested sample times. Itô's
formula on each nonzero-sign branch gives
\(X(t)=X(0)\exp((\mu-\sigma^2/2)t+\sigma W(t))\).
Nonzero states preserve their initial sign. Zero is absorbing.

The time column `t` includes zero and the requested duration. In `values`, rows
index time and columns index independent paths. `terminal` and
`brownian_terminal` contain one value per path. Stream seeds are derived from the
explicit nonnegative seed and the path index, so increasing the path count
preserves existing columns in the same floating-point environment.
`analytical_mean` is \(X(0)e^{\mu T}\), and `analytical_variance` is
\(X(0)^2e^{2\mu T}(e^{\sigma^2T}-1)\). `sample_mean` and `sample_variance`
use the terminal ensemble. Check `sample_variance_available` for one path.

Volatility is finite and nonnegative. Duration is finite and positive.
The kernel bounds steps to 1–250,000 and paths to 1–100,000, subject to
Studio's tighter array, transition and work limits. A nonzero state or
analytic moment outside the binary64 range produces a diagnostic. Exact
transition formulas still use finite-precision random draws and arithmetic.

[Paired program and worksheet](../examples/stochastic-equations/geometric-brownian-motion)

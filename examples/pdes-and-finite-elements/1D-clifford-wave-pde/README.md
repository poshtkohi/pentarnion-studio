# 1D Clifford Maxwell–Kerr wave

Compare linear and Kerr propagation in a periodic one-dimensional domain. The script uses the native finite-volume `pdeflux` solver with Clifford-valued fields and checks the numerical profiles against a characteristic reference.

## Run in Studio

1. Open [1D-clifford-wave-pde.pprj](1D-clifford-wave-pde.pprj).
2. Select [1D-clifford-wave-pde.p](1D-clifford-wave-pde.p) and choose **Run File** (F5).
3. Inspect the profile comparison, the convergence diagnostics, and the saved movie if video export is available in your build.

The nonlinear case in this example defaults to `nonlinear_rho = 0.1`. Changing that setting also changes the maximum comparison time, which is bounded by the first characteristic crossing. The [methods-paper project](../../../publications/studio/1D-clifford-wave-pde/) uses `nonlinear_rho = 0.5` and includes its exported plots, diagnostics, and movie.

[Category guide](../README.md) · [All examples](../../README.md)

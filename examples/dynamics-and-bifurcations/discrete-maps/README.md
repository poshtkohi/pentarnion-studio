# Discrete dynamics and Pentarnion maps

Iterate a discrete map with `mapiterate`.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open [`main.p`](main.p) and choose **Run File** (F5).

## Project notes

It creates four subplots with the logistic orbit, its successive-value return map, a sampled parameter orbit diagram and a three-coordinate projection of an affine Pentarnion map. All callback values and Jacobians execute compiled native DLL/SO code. Parameters, initial states, iteration counts, transients and plot changes reuse the callback structure; changing its algebraic body changes the cache key.

Expected counts: logistic orbit201 retained states (n200..400), return map200 pairs, parameter diagram1845 samples (45 independent parameters, n180..220), Pentarnion affine map181 states and a5-by-5 real-coordinate final Jacobian. The initial logistic update at r3.7, x0=.2 is x1=.592. The Jacobian is r\*(1-2\*x) at the returned final state. The affine Pentarnion Jacobian is the real left-multiplication operator of a; no associative identities are introduced. An independent loop using the existing interpreted algebra gives the affine map endpoint approximately (0.0630691772,-0.0577008841,-0.1368749405,-0.0365273127, 0.4682647499). The example checks each native endpoint coefficient to1e-10.

mapiterate defaults: iterations100, transient0, stride1, jacobian"analytic". The retained sample indices are transient, transient+stride,..., plus the final iteration when off-stride. The initial state is indexed0. Transients are actually iterated. The requested iteration count includes the transient. Map records retain flattened real states, an orbit array, n, the final x and native report.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)

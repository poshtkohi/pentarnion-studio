# Native coordinate slice sampling

`bayes_slice(@log_density,starts[,options(...)])` samples a continuous posterior specified by the same compiled density callback as `bayes_metropolis`. Each row of starts initializes a separate chain. Use 2 to 16 chains and 1 to 16 real coordinates.

The sampler applies a coordinate sweep with a uniformly randomized, finite stepping-out allocation and shrinkage. Positive diagonal `scales` set the initial bracket widths. Each accepted coordinate lies above the sampled slice height. Optional finite lower and upper bounds clip the bracket. A callback may also return a support flag to exclude candidates.

`max_steps_out` defaults to 32 and accepts 1 to 4096. `max_shrinks` defaults to 1024 and accepts 1 to 65536. A shrink-limit failure reports a resource error. The usual draw, warmup, thinning, seed, callback parameters, prediction, time and operation-budget options apply. Chain and prediction streams remain independent. The widths stay fixed throughout sampling.

The result retains initial states, bounds, the initial slice widths, stepping limits and diagnostics settings alongside the callback cache keys. Save the source and fixed callback bindings with these fields when constructing a reproducible research bundle.

The result reuses posterior means, covariance, quantiles, chain identities, rank-normalized split R-hat, bulk and tail ESS, and predictive samples. The method is `coordinate_slice_stepping_out_split_rank`. Every completed coordinate sweep accepts an on-slice point, so the reported acceptance fraction is one. Use the diagnostics to assess mixing. Finite-chain diagnostics do not establish convergence to an arbitrary target.

The native regression checks a correlated quartic target against independent quadrature, an exactly bounded uniform distribution, predictive replay, resource limits and cancellation. The [program and worksheet](../examples/inference-and-experiment-design/coordinate-slice-posterior) use native density and predictive callbacks.

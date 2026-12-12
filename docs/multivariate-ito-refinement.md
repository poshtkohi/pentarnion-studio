# Multivariate and algebra-valued Itô refinement

`sdesolve_ito_system(drift,diffusion,initial,options(...))` advances
a finite-dimensional Itô system driven by independent real Brownian
motions. It couples three grids by summing the same fine Brownian
increments on the coarser grids. Use `duration`, a positive `fine_steps`
divisible by four, `paths` and a nonnegative `seed`. The optional
`first_path` replays an indexed path from the same seeded ensemble.

## State and noise fields

For constant real coefficients, supply a drift vector and a diffusion
matrix with one column per Brownian driver. Mixing these drivers through
the columns gives correlated increments in the state coordinates.

Otherwise supply a native drift callback and one native diffusion callback
or a tuple of diffusion callbacks. Each takes real time followed by
the state in input order. A vector state uses one real scalar per
coordinate and returns a tuple in that order. A complex, Pentarnion or
declared algebra state uses one typed state argument and returns the
same type and immutable basis. Optional `parameters` binds trailing
callback arguments. For Pentarnion and declared algebra states,
`terminal_algebra` retains the original type.

The default `method="euler"` uses Euler–Maruyama for general diffusion
fields. Use `method="milstein"` for one driver. For several drivers,
`method="milstein_commutative"` accepts a mathematical assumption that
the state vector fields commute. Automatic derivatives compute the
directional Milstein terms. A sampled Lie-bracket discrepancy aborts the
run. Passing this check leaves the global commutation assumption with the
caller. General noncommuting noise uses Euler–Maruyama. Set
`interpretation="stratonovich"` to convert the supplied drift to Itô
form. Native automatic derivatives supply the sum of the directional
diffusion corrections for each driver.

The routine accepts up to 32 real state coordinates, eight drivers, and
250,000 fine time steps. Native operation and allocation budgets can
reduce the attainable scale. Callbacks run serially through the
interpreter's native work and cancellation checks.

## Numerical evidence

The terminal arrays have one row per path and one column per real state
coordinate. Grid columns or rows are ordered from coarse to fine.
`fine_covariance` is the fine-grid sample covariance. `paired_rms`,
`paired_bias`, and `paired_standard_error` give coordinate-wise
differences for adjacent grids. `paired_norm` combines the coordinate
RMS differences in the Euclidean norm. When both differences exceed a
roundoff floor, `paired_order` estimates the observed slope between
them. These are numerical refinement diagnostics. Their values depend on the model, the step and the sample size.

## Affine threshold events

Give `event_normals` with one row per affine projection and a matching
`event_levels` vector. A hit occurs when the projection is greater than
or equal to its threshold. Negate the normal and level to check a lower
threshold. The seven `event_summary` columns give coarse, middle and fine
hit probabilities, the 95% Wilson interval for sampled fine-grid hits,
and the two adjacent-grid disagreement probabilities.

Each pair of `event_brackets` columns gives the preceding and current
fine-grid times at the first observed hit. The pair is zero for an
initial hit and minus one if no sample hits. The first continuous-time
hit may have occurred between earlier grid points.

For constant drift and diffusion, `bridge_summary` gives a conditional
Monte Carlo estimate of the continuous-time hitting probability and
its sample standard error. It uses the exact Gaussian bridge crossing
law for each affine projection. The probabilities are marginal per
event. Callback models report grid-hit evidence.

[Program and worksheet](../examples/stochastic-equations/multivariate-ito-refinement) ·
[Higham on Euler–Maruyama and Milstein](https://epubs.siam.org/doi/10.1137/S0036144500378302) ·
[Giles and Szpruch on multilevel simulation](https://people.maths.ox.ac.uk/~gilesm/files/aap14.pdf)

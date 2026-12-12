# Sampled SDE threshold passage

Use `sde_passage(time,paths,threshold[,options(...)])` to summarize
a scalar threshold observed on a common time grid. The time vector is
nonempty, finite and strictly increasing. Each row of the real
`paths` matrix corresponds to that time and each column is a path.
An exact predictable example and a seeded solver example show both
input routes.

The default `direction="above"` counts the first sample at or above
the threshold, including an initial hit or equality. Use
`direction="below"` for at-or-below events. The output includes a
one-based `first_hit_index` and a logical `hit` indicator for each
path. Index 0 means right-censored. `event_or_censor_time` then
contains the final observation time. A hit at the final observation
and a censored path can have the same time, and the indicator tells
them apart.

The probability estimate is the number of observed hits divided by
the number of paths. The Wilson binomial interval uses
`options(confidence=0.95)` by default. It assumes that the columns
are independent, identically distributed replicates. The operation
does not infer independence from the matrix.

The interval quantifies sampling uncertainty for hitting **on the
supplied grid**. Between-sample events, solver/discretization error,
weighted or dependent paths, and arbitrary path censoring times are
outside its scope. There is no interpolation. Results explicitly
report the direction, observation horizon, interval method and
assumptions. The native kernel allows up to 100,000 paths and
8,000,000 sampled coordinates, subject to the execution budget.

[Program and worksheet](../examples/stochastic-equations/sampled-sde-threshold-passage)

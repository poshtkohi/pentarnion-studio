# Exact metric transport and rational chart transitions

Use `sympoly("metric_geometry",G,X)` for a symmetric exact rational
function metric `G` in one to six declared real coordinates. The result
includes the inverse metric, Levi-Civita connection and curvature. The
metric can be indefinite. Multivariate rational geometry requires FLINT.

## Transport along a curve

Add `options(path=C,parameter=t)` for a rational coordinate column
`C(t)` in a fresh parameter. The report contains `path_metric` and
`transport_generator`. For contravariant components `V` along the
path, the equation is `dV/dt = transport_generator * V`. Studio
substitutes the curve into the connection and checks the exact identity
`dG/dt + A^T G + G A = 0`. This verifies that solutions of the
transport equation preserve the metric pairing where the metric and
curve are defined. An identically singular path is rejected. The
report derives the equation and retains excluded parameters. It does
not certify existence across a pole or solve a general transport
equation in closed form.

## Changing charts

Set `chart=F` and `target=Y` to give a forward rational map and distinct
target coordinate symbols. For automatic inversion, the i-th forward
component may depend on preceding coordinates and must be
fractional-linear in the i-th coordinate. For other birational layouts,
supply `inverse=B` as a proposed rational inverse in the target
coordinates.

Studio verifies both compositions and propagates denominators into
each chart. It returns `chart_inverse`, `chart_inverse_jacobian` and
`chart_metric`. The transformed metric is the original metric
evaluated at the inverse and multiplied by the inverse Jacobian on
both sides. The certificate applies on the retained common domain.

## Multiprecision

Evaluate any returned symbolic entry with `vpa(entry,digits,options(...))`.
Use exact rational strings for coordinate bindings to avoid rounding
those coordinates to binary64. Chart and path results carry their own
conditions into the multiprecision evaluation. Precision rounding is
provided by MPFR. Exact identities and rounded point evaluations have
different evidence.

[Program and worksheet](../examples/geometry-and-physical-models/exact-metric-transport) ·
[Levi-Civita and parallel transport](https://maths-people.anu.edu.au/~andrews/DG/DG_chap10.pdf)

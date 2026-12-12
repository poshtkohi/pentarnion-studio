# Exclude periodic orbits from a real box

Use `sympoly("exclude_periodic_orbits",F,X,options(lower=L,upper=U,weight=w))`
with a one- to six-dimensional exact autonomous polynomial field and
closed rational bounds in state order. Use exact columns such as `symexactmatrix("[-2;-2]")` for bounds and weights. Studio checks the sign of
`w^T F(X)`, the derivative of the linear observable `w^T X`. A fixed
strict sign on the entire box rules out every nonconstant periodic
orbit contained in the box.

For a planar field, use `method="bendixson"` with an optional exact
polynomial `multiplier`, which defaults to one. The checked expression
is `div(multiplier*F)`. If it has a strict uniform sign, the divergence
theorem rules out a closed orbit. The interior of a curve in a
rectangle stays in that rectangle. The argument does not apply to
divergence in dimensions above two.

The native FLINT/Arb method subdivides exact boxes and uses outward
interval bounds to check each leaf. `orbit_excluded=1` requires a
complete cover and one strict sign. `proof_report` stores the input,
the tested derivative and its strictly positive certified margin.
Mixed signs, a zero sign or a limit return `orbit_excluded=0`.
Resource controls are `bits` (64–512), `max_depth` (0–18) and
`max_boxes` (1–4096). The method considers only trajectories entirely
contained in the supplied box.

[Program and worksheet](../examples/validated-dynamics/certified-box-periodic-exclusion)
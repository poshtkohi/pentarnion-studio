# Exact first-order geodesic equations

Use `sympoly("geodesic_field",G,X,options(velocities=V))` with a symmetric
exact rational metric `G` in one to four real coordinates. Give a column of
distinct declared velocity symbols `V` in the coordinate order. The
result's `value` starts with the coordinate derivatives `X'=V`. The
remaining rows are the accelerations `V_i'=-∑Γ^i_jk V_j V_k`.

Studio checks the Levi-Civita connection and verifies the complete
first-order Lie derivative of `V^T G V` coefficient by coefficient.
`metric_speed_verified=1` records this identity. Metric singularities
and source denominator conditions stay attached to the result. The
identity holds on the retained regular domain. It does not assert metric
positivity, geodesic completeness or absence of coordinate singularities.

The paired polar example checks the analytical acceleration equations and
evaluates both components at a specified state using `symnumeric`.

[Program and worksheet](../examples/geometry-and-physical-models/exact-polar-geodesic-field)
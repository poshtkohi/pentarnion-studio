# Exact affine flow restriction

Use `sympoly("restrict_affine_flow", F, X, options(...))` to derive a
lower-dimensional ODE on a supplied affine chart. The original real
state column X has 2–5 entries. Supply these options.

| Option | Exact input |
| --- | --- |
| `coordinates=U` | A column of k reduced symbols, with 1 ≤ k < n |
| `embedding=B` | An n-by-k rational matrix |
| `offset=b` | An n-by-1 rational column |
| `projection=C` | A k-by-n rational matrix |
| `parameters=P` | An optional column of independent constant symbols |

Supply constant matrices and the offset through `symexactmatrix`.
States, reduced coordinates and parameters must be distinct, with no
more than eight symbols in total. F must be a rational-coefficient
polynomial column in original states and the declared parameters.
Parameter-only conditions are retained, including a parameter pole
canceled in the input. State-dependent guards need a separate
transport rule and are outside the supported contract.

The embedding is `x = B*u + b`. The kernel first verifies `C*B = I`.
This proves that the chart has rank k and `u = C*(x-b)` recovers
each chart coordinate on its image. The report exposes both formulas
as `embedding_map` and `coordinate_map`.

The reduced vector field is `G(u) = C*F(B*u+b)`. The kernel verifies
the full ambient identity `F(B*u+b) = B*G(u)` coefficient by
coefficient. On success, `value` is G and every reduced solution
reconstructs an ambient solution on the declared parameter domain.
This claim concerns the supplied affine image. If the identity fails,
the report returns `chart_not_invariant` and the exact
`invariance_residual` with no reduced model. A nonzero polynomial
residual can still vanish at specific parameter values or points.
The operation tests a supplied chart without searching over possible
charts.

[Program and worksheet](../examples/validated-dynamics/invariant-affine-flow-reduction)

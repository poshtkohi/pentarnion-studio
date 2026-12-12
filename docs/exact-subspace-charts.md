# Exact closure equations for a fixed-rank subspace chart

Call `symstructure("subspace_closure",A,options(chart=B,pivots=P,kind=...))`
with an exact rational algebra of ambient dimension at most six. The
columns of the exact (n)-by-(k) matrix `B` describe the candidate
(k)-dimensional subspace, where (1 ≤ k < n). The distinct one-based
pivot rows of `B` must be the identity in their supplied order.
Examples include `pivots=1` or `pivots=symexactmatrix("[2;3]")`.

The closure kind is `subalgebra`, `left_ideal`, `right_ideal` or
`two_sided_ideal`. For each required ordered product (u), the pivot
coordinates determine the only possible coefficients of (u) in the
chart basis. The remaining rows require

```text
u_free - B_free u_pivots = 0.
```

The exact residuals are necessary and sufficient by bilinearity.
The `value` matrix has one row per nonpivot coordinate and one column
per checked product. The structured `data` field includes nonpivot row
indices and the product basis and index for each column.

`closure_status` is `all_chart_parameters` if all residuals vanish,
`no_chart_parameters` if a nonzero constant is present, and
`conditions_required` otherwise. These statuses concern the original
domain guards returned with the chart. General polynomial parameter
sets still require a separate solver. Choose an appropriate pivot chart
for each region, or use [coordinate space enumeration](coordinate-algebra-spaces.md)
for subspaces spanned by subsets of the supplied algebra basis.

[Program and worksheet](../examples/geometry-and-physical-models/exact-subspace-charts)

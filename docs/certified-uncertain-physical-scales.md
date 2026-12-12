# Certified uncertain physical scales

Supply exact positive interval endpoints with `anchor_lower` and
`anchor_upper` in the same order as the one-based anchor indices. The
anchor intervals form a Cartesian box. Each dimension column is
reconstructed from the linearly independent anchor dimensions.

~~~penta
symbolic_matrix D=symexactmatrix("[1,1,0;0,-1,1]");
record bounds=symadvanced("dimension_scales",D,options(
    anchors=symexact([1;2]),
    anchor_lower=symexact([2;1]),anchor_upper=symexact([3;4])));
~~~

For anchor scales (a_i) and the exact rational exponent column (e), the
derived scale is the positive monomial (\prod_i a_i^{e_i}). Its extrema
are attained at corners chosen by the signs of the exponents. The solver
checks the exact exponent reconstruction before any interval calculation.
This gives marginal ranges over the full box. Derived scales share the
same anchor quantities and can be dependent.

For rational extrema the bounds are exact. For irrational extrema, exact
integer power comparisons produce an outward dyadic bracket of each
positive root. `root_bits` defaults to 48 and accepts 8 through 96.
Its dyadic bracket width is at most the lower bracket endpoint divided
by (2^{\text{root_bits}}), including for very small positive scales.
Each endpoint certificate records the radicand, root degree and bracket.
The existing work and coefficient-size limits apply.

`value` has one row per quantity and two columns `[lower, upper]`.
`reciprocal_scales` has the same shape and reverses the endpoint order
before taking reciprocals. The report's `anchor_mode` is `interval_box`
and its `outcome` is `certified_scale_bounds`. `anchor_exponents` gives
the exact map needed to retain dependencies across quantities.
For a single specified scale per anchor, use the point option
`anchor_scales`. The point option returns a column of rational scales.

[Program and worksheet](../examples/geometry-and-physical-models/uncertain-physical-scales)

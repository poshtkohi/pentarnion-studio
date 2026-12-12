# Exact classification in lexicographic shape position

`sympoly("shape_position",F,[x;y;t])` examines the ideal of the supplied
polynomial equations. List the candidate parameter (t) last. The
lexicographic variable order in this call is (x>y>t). Supply two to
five variables and up to eight polynomial generators over the rationals.
Input expressions with unresolved domain conditions are rejected so that an
equation with a cancelled denominator cannot change the classified set.

In shape position, `value` is a column of polynomials of the form
\(x-p(t), y-q(t), f(t)\), where \(f\) is monic. The caller can reuse the
first two coordinate maps directly through `coordinate_polynomials`.
`parameter_polynomial` contains \(f\). The report verifies both ideal
inclusions by reconstructing each generator as a polynomial combination of
the other list. The exact coefficients of these two certificates are in
`data.ideal_certificates`. The quotient dimension is \(\deg f\), including
multiplicities.

Through degree 32, `squarefree_polynomial` reports the verified square-free
polynomial with the same parameter roots. Each distinct parameter root
determines exactly one point. Sturm variations at negative and positive
infinity count the real points without floating-point approximations.
`distinct_complex_points` includes the real points and
`distinct_nonreal_points` counts the remaining points. `is_radical` is one
when the parameter polynomial is square-free. Check `has_point_counts`
before reading the exact counts.

`unit_ideal` confirms the empty zero set and provides a polynomial
combination equal to one. `positive_dimensional` marks an ideal with a
positive-dimensional complex zero set. `zero_dimensional_outside_shape`
identifies a finite complex zero set whose chosen last coordinate does not
give the required triangular form. In that case, the tool counts standard
monomials when at most 16384 candidates need checking. `quotient_dimension`
is −1 when unavailable. The calculation stays within the selected variable
order and the native rational polynomial work and coefficient budgets.

[Paired program and worksheet example](../examples/symbolic-polynomials-and-ideals/exact-lexicographic-shape-position)

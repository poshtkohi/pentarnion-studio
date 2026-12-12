# Exact rational surface geometry

Use `sympoly("surface_geometry",r,[u;v])` with three exact rational
coordinate functions defining a chart in Euclidean three-space.
The rational function backend uses FLINT. The returned `value` is
the first fundamental form. `tangent` contains the derivatives in two
columns. The unnormalized oriented `normal` equals `r_u × r_v`.
`weighted_second_form` contains the dot products of this normal with
the second partial derivatives of the chart.

`gaussian_curvature`, `mean_curvature_squared`, and `mean_curvature_vector`
are exact rational quantities. For the unit normal `n` and signed mean
curvature `H` given by the trace of the shape operator divided by two,
the latter vector is `H n`. Reversing the parameter order changes the
normal and signed mean curvature together, so this vector and Gaussian
curvature are unchanged.

`determinant` is the determinant of the first fundamental form and also
equals the squared length of the unnormalized normal. The kernel checks
that equality, tangent orthogonality, mixed derivative symmetry and the
mean vector identities. The report retains the chart's original
denominator exclusions and conditions for nonzero determinant. A
zero determinant everywhere returns `everywhere_singular`. A regular
chart can cover the same image point more than once.

[Program and worksheet](../examples/geometry-and-physical-models/exact-rational-surface-geometry)
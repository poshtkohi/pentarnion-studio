# Exact Poisson tensor synthesis

Use `sympoly("poisson_synthesize",F,X,options(hamiltonian=H))` to
recover all constant skew tensors satisfying `F=J grad(H)` on two to
five real declared coordinates. Supply unconditional polynomials over
the rationals. The kernel solves the exact linear determining equations.
The returned `value` is one tensor. Rows of `constant_directions` give
the homogeneous directions in upper-triangular order
`(1,2),(1,3),...,(n-1,n)`. `constant_family_dimension` counts these
directions. Adding any rational linear combination gives the other
constant solutions.

In three coordinates, use `options(hamiltonian=H,casimir=C)` to search the
family `J grad(H) = mu (grad(H) cross grad(C))`, where `mu` is a rational
polynomial. The Jacobi identity holds in this family because the vector
`mu grad(C)` has zero dot product with its curl. An exact quotient from
a nonzero component determines the unique possible multiplier. If the
unscaled cross product and the target both vanish identically,
`free_multiplier=1` records that every polynomial multiplier is allowed.
The returned representative then uses zero. When the Casimir is constant,
all such multipliers give the same zero tensor.

To discover a potential instead of supplying it, give
`options(hamiltonian=H,casimir_degree=2)` in three coordinates.
Studio solves the exact coefficient equations for
`F = grad(H) cross grad(C)` over every nonconstant monomial up to
the requested degree (1 to 5). The constant coefficient of `C`
is fixed to zero since adding a constant leaves the tensor
unchanged. `casimir_potential` gives one solution and
`potential_directions` is a column of independent polynomials
that may be added with arbitrary rational coefficients.
Their number is `potential_family_dimension`, and their
homogeneous action on the Hamiltonian is checked exactly.
[Three-dimensional Poisson vector criterion](https://arxiv.org/abs/2011.10864)

In two coordinates, `options(hamiltonian=H,planar_polynomial=1)`
examines every polynomial skew tensor. Its sole upper-triangular
entry is found by exact polynomial division when the Hamiltonian
gradient is nonzero. The full vector field is rechecked. For a
constant Hamiltonian and zero field, all polynomial multipliers
are allowed and the report sets `free_multiplier=1`. A
two-dimensional skew tensor automatically satisfies Jacobi.

[Potential discovery program and worksheet](../examples/geometry-and-physical-models/poisson-potential-discovery)

The result reports `synthesis_status` and `unique_in_family`. Every
returned tensor is checked separately for skew symmetry, Jacobi, and
its exact action on the Hamiltonian gradient. The Casimir residual
is also checked when supplied. `no_match_in_declared_family` rules out
only the selected family. Input polynomials and verified output
coefficients are subject to degree 16, 128-term and runtime resource
bounds. Source denominators and unbound coefficient symbols are
outside the contract.

[Program and worksheet](../examples/geometry-and-physical-models/exact-poisson-tensor-synthesis)
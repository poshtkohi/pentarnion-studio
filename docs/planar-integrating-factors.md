# Exact planar integrating factors and inverse Jacobi multipliers

Call `sympoly("integrating_factors",F,[x;y],options(degree=d))` or
`sympoly("inverse_jacobi_multipliers",F,[x;y],options(degree=d))`.
Use a two-entry column F with exact rational polynomial coefficients and total
degree at most twelve. The coordinate column declares two independent real
variables. The search range is degree zero through six and defaults to two.
It rejects the zero field and input with unresolved source guards.

Let F be the polynomial field (P,Q), and let D denote its divergence. The
integrating factor μ satisfies F·∇μ + Dμ = 0. An inverse multiplier V
satisfies F·∇V − DV = 0. The implementation forms the exact homogeneous
linear system in the coefficients of all monomials through the chosen degree
and returns its rational nullspace. It substitutes every basis polynomial
into the identity and checks the reciprocal relation after clearing the
denominator. [Giacomini, Giné and Grau](https://arxiv.org/abs/math/0506035)

`value` is a column of basis polynomials. Its nonzero linear combinations
also satisfy the identity. `basis_count` is the basis dimension. An empty
basis excludes all nonzero polynomials through the selected degree. Each
basis polynomial defines its own nonzero domain, recorded in the
`witnesses` array of `data`. Forming a reciprocal in Studio retains the
corresponding nonzero guard. Polynomial zeros remain excluded on reciprocal
branches even when a weighted field component simplifies by cancellation.

When the weighted field is polynomial, Studio integrates the closed form
`−weightedQ dx + weightedP dy` and checks both exact derivatives of the
potential and its vanishing derivative along F. For an integrating factor
the weighted field is μF. For an inverse multiplier it is F/V. In the latter
case the operation returns a polynomial potential only if both components
divide by V with zero polynomial remainder. Each row of `potentials` pairs
the one-based basis index with the resulting polynomial first integral.
`potential_count` counts those rows. Other potential classes and degree
bounds remain unsearched.

[Program and worksheet](../examples/dynamics-and-bifurcations/planar-integrating-factors)

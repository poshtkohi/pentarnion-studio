# Exact flow structure, ramified series and differential operators

## Polynomial Poisson synthesis

```p
record found=sympoly("poisson_synthesize",F,[x;y;z],
    options(hamiltonian=H,casimir_degree=2,multiplier_degree=2));
```

In three dimensions Studio searches $C$ and $m$ in the tensor defined by
$m\nabla C$. Any polynomial multiplier divides each nonzero component of
the requested field. Studio normalizes the multiplier to monic form,
enumerates the divisors of a factored nonzero field component, then solves
a linear system for the potential for each viable divisor. The returned
tensor is independently checked against Jacobi, its action on $H$, and
its Casimir identity. The potential family directions apply to the
returned multiplier. The supplied Hamiltonian is fixed.

The exhaustive claim applies to the declared polynomial family when the
search finishes. The bounds are potential degree 1–5, multiplier degree
0–16, at most 256 divisors, and coefficients and field size within the
existing Poisson and factorization limits. Nonconstant divisor
enumeration uses the optional native FLINT backend.

[Program and worksheet](../examples/geometry-and-physical-models/release-c-casimir-and-multiplier)

## Rank-two Poisson synthesis

Set `rank_two=1` to search for a Poisson bivector and a polynomial Hamiltonian
on two to six real coordinates. The search uses bounded polynomial first
integrals and polynomial commuting fields. Supply `hamiltonian=H` or
`frame=Y` to fix either operand. For a supplied frame the implementation
checks that the span of the field F and Y is involutive, which permits
noncommuting frames. The normalization divides the exterior product
`F∧Y` by the directional derivative of H along Y. Studio checks Jacobi
and reconstruction of F independently and retains the normalization
factor. The automatic bounds are Hamiltonian degree 1–4 and commuting
frame degree 0–2.

Set `blocks` to an exact integer column to synthesize a nonlinear
direct sum. Each field component must depend only on its own block.
Studio searches independently in two or three disjoint rank-two blocks,
and checks Jacobi and Hamiltonian matching again for the assembled
tensor. The generic rank is four or six on the certified algebraic
domain. If supplied, the Hamiltonian must split as the sum of
within-block polynomials.

[Rank-two program and worksheet](../examples/geometry-and-physical-models/rank-two-poisson-and-rational-integrals)
[Rank-four example and worksheet](../examples/geometry-and-physical-models/real-projections-and-poisson-blocks)

## Integrability and reductions

- `sympoly("integrability_test",F,X,options(degree=3))` finds the
  polynomial first-integral space through degree 4 and verifies the
  generic functional rank through an exact fraction-free Jacobian
  elimination. The result includes an independent subset and its nonzero
  minor. With $n-1$ independent integrals of a nonstationary
  $n$-state field, the regular level sets are locally one-dimensional
  where the minor and field are nonzero.
- `sympoly("search_time_symmetries",F,X,options(time=t,degree=1))`
  returns a basis of all polynomial point generators in the supplied
  degree bound, including time components. Each row gives
  `[time_component, state_components...]`. Studio checks the exact
  first prolongation on the ODE. The bounds are 1–5 states, degree
  0–3, and the stated equation and ansatz budgets.
- `sympoly("reduce_integral_level",F,X,options(integral=I,level=2,coordinate=2))`
  verifies $I$ is a first integral. If $I$ is linear in the chosen
  coordinate with polynomial coefficient in the other coordinates,
  Studio solves the level equation for that coordinate and gives the
  remaining rational field and the eliminated coordinate in `level_graph`.
  The certificate verifies both the
  substitution and velocity identity on the graph and retains the
  nonzero coefficient as a guard.

[Program and worksheet](../examples/dynamics-and-bifurcations/release-c-point-symmetries-and-reduction)

## Rational invariants and polynomial charts

- `discover_rational_integrals` verifies Darboux cofactors for coordinate
  factors, factors of the vector field, and optionally supplied factors.
  Exact linear dependence among the cofactors produces numerator and
  denominator products whose quotient is constant along the flow.
  Studio verifies each quotient independently and records its pole
  exclusions. The search uses a bounded factor pool and powers.
- `search_time_symmetries` accepts `denominator=Q` to find rational
  point symmetries with a common fixed polynomial denominator. It solves
  the exact determining equations after clearing Q squared and records
  the nonzero condition on Q.
- `restrict_polynomial_flow` accepts a polynomial embedding and a
  polynomial coordinate map back to a smaller chart. It verifies the
  map is a left inverse and checks the exact tangency identity. The
  resulting field evolves on the supplied curved invariant manifold.

[Program and worksheet](../examples/geometry-and-physical-models/rank-two-poisson-and-rational-integrals)

## Formal Laurent, Puiseux and algebraic asymptotic series

```p
record branch=sympoly("ramified_series",y^2-x-x^2,[x;y],
    options(leading=1,terms=5));
```

At zero the parameterization is $x=t^q$ and at infinity it is
$x=t^{-q}$. In both cases $y=t^p\sum_{j=0}^{N-1}c_jt^j$. The
coefficient column is `value`. The fields `valuation` and
`ramification` give $p$ and $q$, and `residual_order` is the
order through which the polynomial residual is verified to vanish
(the residual is $O(t^{\text{residual_order}})$). At infinity use
`at="infinity"`. Optional `valuation` and `ramification` select the
Newton slope if the given rational leading coefficient fits several
branches. Studio checks the series by exact substitution into the
original rescaled relation.

The solver covers nonzero rational roots and requires a simple final
Newton edge. When the first root is multiple, supply up to three further
rational leading coefficients in `refinements` to resolve the branch.
The output uses the final ramified exponent grid, including the known
earlier coefficients. The limits are input total degree 24, overall
ramification 16, 48 final-edge coefficients and 96 output slots.
For automatic refinement and terminal algebraic leading roots see
[automatic Newton branches](mixed-special-functions-and-newton-branches.md).

[Program and worksheet](../examples/symbolic-calculus-and-series/release-c-laurent-and-puiseux)

## Ordered factorization and holonomic closure

Coefficients of $\sum a_k(x)D^k$ are supplied in ascending derivative
order. `sympoly("operator_factor",L,x,options(right=B))` divides
$L=QB+R$, retaining `right_factor`, `remainder` and quotient
`value`. The divisor has a nonzero constant leading coefficient.
Without a supplied factor the native FLINT backend searches rational
constant-coefficient factors and variable-coefficient first-order
right factors $D-cx^d$ for rational $c$ and bounded $d\le4$.
The report checks recomposition with derivative order preserved.

`sympoly("operator_closure",A,x,options(right=B,operation="common_left_multiple"))`
computes a least-order common left multiple over the rational function
field. The rank search checks increasing operator order. The result
clears denominators and verifies both ordered products using its
`left_multiplier` and `right_multiplier`. The two positive input
orders must sum to at most 16. At regular points the resulting operator
annihilates every function in either kernel and their sums.

[Program and worksheet](../examples/symbolic-calculus-and-series/release-c-operator-factorization)

### Rational right factors and common solution spaces

Set `coefficient_field="rational"` with `right=B` to divide in
$\mathbb Q(x)[D]$. A divisor with a variable leading coefficient is
allowed. The quotient and remainder preserve operator order and their
reported poles and original input exclusions.

Use `search="rational_solution"` with a numerator degree in 0–16 and
an optional fixed polynomial `denominator=s` of degree up to eight.
The solver substitutes $y=p(x)/s(x)$ into the linear homogeneous
equation and computes the exact rational nullspace of the coefficients
of $p$. A nonzero solution gives a certified right factor
$D-y'/y$. It is returned as `solution_witness` together with the
ordered right factor and quotient. Failure to find a candidate rules
out the given numerator space and fixed denominator. General
hyperexponential factors and factors of arbitrary higher derivative
order still require a different search.

With `operation="greatest_common_right_divisor"`, the closure returns
the monic operator whose solution space is the intersection of the
input solution spaces on their common regular domain. The returned
`left_multiplier` and `right_multiplier` reconstruct the input
operators by composing each with the common right divisor.
The `left_bezout` and `right_bezout` operators compose on the left
with the respective input operators and sum to the common right
divisor. These identities certify maximal order without a heuristic
factor search.

[Program and worksheet](../examples/symbolic-calculus-and-series/rational-differential-operators)

See [automatic rational first-order factor search](FUCHSIAN_RANK_ONE_FACTORIZATION.md) for
regular-singular operators with rational poles and exact indicial certificates.

### Higher-order exterior-power factorization

Use `search="exterior_power"` to look for a proper right factor without
requiring any scalar rational solution. Set `factor_order=k` to select one
order. Omit it to try increasing proper orders. The solver forms the
exterior power of the input jet companion system and finds exact rational
solutions with numerator degree up to the requested `degree` (0–16).
The fixed polynomial `denominator` has degree at most eight and defaults to
one. Optional `logarithmic_rate=rho` sets the fixed rational logarithmic
derivative of a hyperexponential factor of the exterior solution. It
defaults to zero.

The solver checks that the returned exterior vector is decomposable by
reconstructing all its normalized minors. The plane must project
invertibly onto the first k jet coordinates. The coefficient of the
highest lower derivative in the resulting monic operator agrees with
the exact Wronskian equation. Ordered right division verifies
`input = value ∘ right_factor` with zero remainder. The report includes
the exterior kernel dimension, its verified vector, and the rational
part of the Wronskian in `wronskian_witness`.

For a two-dimensional determining space, the implementation solves
a necessary quadratic on the projective line exactly over the rationals,
then checks every candidate minor. Larger determining spaces use basis
vectors and a bounded number of projective lines. Their failure can
return `exterior_search_unresolved`. `no_factor_in_declared_family`
excludes the declared exterior ansatz. The 64 exterior coordinates,
384 unknown coefficients, and exact work limits also apply.
Arbitrary hyperexponential gauges, higher-dimensional rational points
on the decomposability locus, and general differential factorization
remain outside this search.

[Program and worksheet](../examples/symbolic-calculus-and-series/exterior-power-operator-factorization)

# Positive-dimensional primary decomposition

Use `sympoly("ideal_decompose",F,X)` with exact rational polynomial
generators. The original `value` and `radical_components` layout is
unchanged. Each row is `[component number, generator]`. Read `complete`
before interpreting the intersection of the returned primary ideals.

- **Factor and saturation splits.** The exact Gröbner basis can expose a
  factor `f` that separates branches. With an auxiliary variable the solver
  eliminates `u*f-1` to compute `J=I:f^∞`. It finds a common power `f^k`
  that maps every generator of `J` into `I`. A second elimination computes
  `J∩(I+(f^k))` and checks both ideal inclusions against `I`. It retains
  the full closed power, allowing the two branches to carry multiplicity.
- **Localized linear graph charts.** Suppose a basis relation is linear
  in `x_i`, with a nonconstant coefficient `a` in the other coordinates.
  After saturation by `a`, it expresses `x_i` as a graph over the other
  coordinates. The solver eliminates `x_i`, recursively decomposes the
  contracted ideal, lifts through the linear relation, and contracts
  back by saturation. Localization and contraction preserve primary
  ideals that survive localization. If the saturated ideal differs from
  the input, the split above also covers the closed `a=0` branch.
- **Monic binomial towers.** Relations of the form `x_i^d_i=m_i(T)`
  use pairwise coprime degrees and monomials in the free parameters `T`.
  The gcd of each degree and all exponents of its monomial must be one.
  The solver constructs an injective monomial parametrization, which
  certifies the original ideal as prime without constructing a finite
  fibre. See [Monic toric towers](monic-toric-primary-decomposition.md).
- **Monic Laurent towers.** A verified Smith lattice can certify monic
  towers with one nontrivial torsion invariant or with no torsion.
  Exact cyclotomic contractions produce the rational prime components.
  See [Monic Laurent towers](monic-laurent-primary-decomposition.md).
- **Generic fibres.** The solver can localize over an independent
  coordinate set, find the primary components of the resulting finite
  algebra over a rational function field, and contract them to the
  input polynomial ring. Exceptional closed branches are handled by
  exact saturation and intersection. See
  [Generic-fibre primary decomposition](generic-fibre-primary-decomposition.md).
- **Polynomial parametrizations.** Supply coordinate maps and their
  independent parameter symbols. The resulting map kernels certify
  prime components if their full intersection equals the original
  ideal. [Polynomial prime covers](release-b-primary-decomposition.md#polynomial-prime-covers-over-the-rationals)
- **Polynomial extensions.** When the exact ideal generators use only a
  subset of the coordinates, the solver decomposes in that subring.
  Extending each primary ideal by the free variables preserves the
  primary property, its radical and the intersection. For instance,
  the finite transverse nilpotents of a nonreduced algebraic point
  remain in its cylinder.

On completion, the factor and graph routes verify that the full
intersection of their primary leaves equals the input ideal. In an
unresolved case, `data` retains the verified split, the remaining ideals,
and nested child reports. `positive_candidates_examined` counts tried
separators and charts in the complete calculation.

Chart and saturation steps require at most seven input variables to
leave room for the elimination variable. Factor discovery uses the
optional FLINT backend for up to four variables, and it checks the
product of its returned factors. The search allows at most 64 candidates,
16 powers per separator and 24 retained primary components, subject to
the existing polynomial and work budgets.

The algorithm may return `positive_dimensional_unresolved` for ideals
whose factors, graph charts and bounded generic fibres do not lead to
supported primary leaves.
It works over the rationals and retains scheme multiplicities. Its
output can contain redundant primary components.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/positive-dimensional-primary-decomposition)

## Separated monic equations

A checked Gröbner basis can contain one monic equation for each
dependent variable, with coefficients in the independent coordinates.
When the generic quotient has dimension above 32, Studio can factor
these relations over the rationals and check each factor product.
For a tuple of irreducible factors with pairwise coprime degrees, the
residue fields are linearly disjoint over the field of rational functions.
The chosen factor powers give a primary component. The selected
unpowered factors give its prime radical. Monic freeness proves that
localizing at the independent polynomial ring preserves the full
components, including special parameter values. The solver additionally
checks the primary intersection in the original ring.

The method is `separated_monic_coprime_fields`. It also supports
large finite quotients with no independent coordinates. The evidence
records the generic dimension, component residue degrees and factor
multiplicities. Certification requires FLINT and inputs within the
rational polynomial and component limits. The method declines when any
tuple has noncoprime residue degrees. The remaining exact routes can
still resolve some of those cases.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/separated-monic-primary)

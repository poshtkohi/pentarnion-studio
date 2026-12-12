# Exact regular-chain decomposition

Use `sympoly("regular_chains",F,X)` with one to eight unconditional
rational polynomial generators and one to seven ordered coordinates.
The coordinates define a lexicographic order. The solver searches for
triangular lists in which each equation has a distinct largest variable.

The initial of an equation is its leading coefficient in its largest
variable. A regular chain requires each initial to act injectively in
the quotient by the saturated preceding equations. The solver checks
this by exactly comparing the preceding ideal with its saturation by
the new initial. A verified chain represents the ideal obtained by
saturating its equations by the product of its initials.

For a branch that cannot be represented as a single chain, an initial
can separate an open saturation from a closed power ideal. The solver
verifies the split by exact intersection and checks the final
intersection again against the original Gröbner basis. Nilpotent
structure is retained in the ideals. A chain may have repeated
factors, and the component varieties may overlap.

- `value` contains rows [chain number, equation] in chain order.
- `initials` uses the same indexing and order for leading coefficients.
- `saturated_ideals` lists the generators of the corresponding saturated
  ideals. Intersect each numbered ideal.
- `unresolved_ideals` gives the other numbered ideals if `complete=0`.
  Their intersection with the saturated chain ideals still reconstructs
  the input if the execution produced this partial result.

The single empty chain represents the zero ideal and is displayed using
equation 0 and initial 1. The empty intersection represents the unit
ideal. The search tries candidates from a compact lexicographic Gröbner
basis. It allows 64 equation selections per ideal, 24 split attempts,
depth six, and 24 retained chains under the exact polynomial limits.
Read `complete` and `outcome` before using a result.

The example includes a monic two-equation tower, a nonmonic graph, the
axes given by `xy=0`, and a thick point represented by two regular
chains. The staircase route also tries verified rational translations
of nonmonomial thickenings. [Translated regular chains](release-b-primary-decomposition.md) The tower has degree 1,591 over the
rational function field in its base coordinate, and uses exact
triangular checks without constructing that finite algebra.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/regular-chain-decomposition)

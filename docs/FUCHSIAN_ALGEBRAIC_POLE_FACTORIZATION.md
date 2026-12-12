# First-order factors at algebraic finite poles

Use `sympoly("operator_factor", L, x, options(search="fuchsian_algebraic_rank_one"))` with an exact rational differential coefficient column in ascending derivative order. This search accepts both real and complex finite singularities whose defining irreducible rational polynomials fit the supported limits. Its answer remains a factor over the rational function field `Q(x)`.

For each monic irreducible pole divisor `F`, Studio computes the regular-singular indicial polynomial in the residue field `Q[a]/(F(a))`. It eliminates the pole generator to obtain an exact rational norm polynomial, then isolates its algebraic roots, including complex roots. A candidate coefficient belongs to the pole field precisely when it agrees with its image under the solved trace-pairing equations. The trace of each candidate product comes from its exact minimal polynomial and the degree ratio. This decides membership even when two different number fields have the same degree.

A verified residue polynomial `h(a)` gives residue `h(a')` at every conjugate pole `a'`. The rational logarithmic rate is `((h*F') mod F)/F`. Its leading coefficient at infinity is the trace of the residue. The infinity indicial roots and these traces give exact polynomial degree bounds. Studio verifies each returned factor by ordered division and recomposition of the original operator.

`exact_factor` returns the quotient in `value`, the monic `right_factor`, and the exact zero `remainder`. `no_rational_rank_one_factor` certifies absence when every permitted family is exhausted. Work caps give `rank_one_search_unresolved` or a resource-limit diagnostic. The optional `logarithmic_rate` and automatic trace gauge use the same conventions as the split-pole search. Pole fields have degree at most eight, and the indicial norm degree has a limit of 32. Higher-order factors through nonsplit poles are outside this search.

- [Pentarnion script](../examples/symbolic-calculus-and-series/fuchsian-algebraic-pole-factorization/find-factors-through-algebraic-residues.p)
- [Studio worksheet](../examples/symbolic-calculus-and-series/fuchsian-algebraic-pole-factorization/find-factors-through-algebraic-residues.pw)

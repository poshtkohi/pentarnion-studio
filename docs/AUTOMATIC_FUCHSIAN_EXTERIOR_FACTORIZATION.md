# Automatic rational exterior factor search

Use `sympoly("operator_factor", L, x, options(search="fuchsian_exterior", factor_order=2))` with an exact rational coefficient column in ascending derivative order. Omit `factor_order` to inspect proper orders in increasing order. FLINT supplies exact polynomial factorization and exact rational characteristic polynomials.

For irreducible finite pole divisors, see [higher-order factors at algebraic poles](FUCHSIAN_ALGEBRAIC_EXTERIOR_FACTORIZATION.md).

The operator must be regular singular at infinity and at its finite poles, with all finite poles rational. An explicit `logarithmic_rate` or the automatic trace gauge may first remove a common rational exponential. Scalar indicial roots may be irrational. The exterior system uses the exact additive-compound characteristic polynomial, which preserves rational sums of conjugate indicial roots.

For a subset of derivative indices, the local shear multiplies its exterior coordinate by a power equal to their sum. At a finite pole, subtract the largest such weight from a rational compound exponent to obtain a scalar gauge exponent that clears poles in every coordinate. At infinity, subtract the smallest weight from a compound exponent to bound the largest coordinate growth. Subtract the finite gauge exponents from that bound to obtain a polynomial degree limit. The exact determining system then searches for a decomposable exterior vector. Studio verifies the original exterior differential equations, Plücker identities and ordered recomposition.

- `exact_factor` gives the monic `right_factor`, the quotient in `value`, and a zero `remainder`. `exterior_vector` holds the rational jet coordinates after removing the common exponential whose logarithmic derivative is `exterior_logarithmic_gauge`.
- `no_rational_right_factor` certifies absence for the requested order or all proper orders if unspecified.
- `exterior_search_unresolved` means a family, degree, coordinate or Plücker search limit prevented a decision.
- `fuchsian_class_unsupported` means the operator or its selected gauge falls outside the regular-singular rational finite-pole class.

`exterior_search_complete` is one for a decided existence question. `exterior_attempts` records the exact compound indicial data, order and dimensions. The defaults are `max_degree=32` and `max_families=256`, with configurable bounds of 0–64 and 1–4096. Exterior powers are capped at 64 coordinates and 384 determining coefficients. An unresolved higher-dimensional Plücker locus yields a partial result.

- [Pentarnion script](../examples/symbolic-calculus-and-series/automatic-fuchsian-exterior-factorization/find-factors-from-compound-indicial-roots.p)
- [Studio worksheet](../examples/symbolic-calculus-and-series/automatic-fuchsian-exterior-factorization/find-factors-from-compound-indicial-roots.pw)

# Rational first-order factors of regular-singular operators

Run `sympoly("operator_factor", L, x, options(search="fuchsian_rank_one"))` with an exact rational coefficient column in ascending derivative order. The search uses the native FLINT factorization module. It supports operators of orders 2–16 with only regular singularities, including infinity, and finite poles that split over the rationals. For a common exponential factor in the solution space, supply its rational derivative of the logarithm as `logarithmic_rate`. When direct analysis fails and no gauge is supplied, Studio also tests the canonical trace gauge computed from the two leading coefficients. Any factor it finds is verified against the original operator.

At each finite singularity the search computes the exact indicial polynomial and its rational roots. A rational logarithmic derivative can have only simple poles in the regular-singular class. At ordinary points its poles arise from zeros of analytic solutions. The residue at a finite singularity is one of the rational indicial roots. At infinity, the exponent of the leading power of `x` is an indicial root computed from the leading coefficient limits. Subtracting the chosen finite residues from that exponent bounds the degree of the polynomial part of the solution. Studio solves the resulting exact polynomial linear systems and verifies each proposed factor by ordered division and recomposition.

| Outcome | Meaning |
| --- | --- |
| `exact_factor` | Studio found a monic first-order right factor. The quotient is `value`, and `right_factor`, `logarithmic_derivative` and `polynomial_witness` carry the witnesses. |
| `no_rational_rank_one_factor` | The exact search excluded every admissible family for the supported class. |
| `rank_one_search_unresolved` | The configured bounds excluded at least one family. |
| `fuchsian_class_unsupported` | Neither the direct calculation nor the selected gauge gave a regular-singular operator over the supported split pole class. |

`rank_one_search_complete` indicates a decided existence question. `fuchsian_data` records the exact indicial polynomials and rational exponents. `max_degree` defaults to 32 and accepts 0–64. `max_families` defaults to 256 and accepts 1–4096 residue tuples. Use [first-order factors at algebraic poles](FUCHSIAN_ALGEBRAIC_POLE_FACTORIZATION.md) for supported nonsplit Fuchsian systems. General irregular operators and higher-order factors are outside this search class.

- [Pentarnion script](../examples/symbolic-calculus-and-series/fuchsian-rank-one-factorization/search-complete-residue-families.p)
- [Studio worksheet](../examples/symbolic-calculus-and-series/fuchsian-rank-one-factorization/search-complete-residue-families.pw)

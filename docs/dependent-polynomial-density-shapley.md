# Shapley effects for dependent continuous polynomial densities

Use `sympoly("shapley_polynomial_density",f,[x;y],options(density=w,lower=L,upper=H))` to attribute the variance of a nonlinear polynomial response. The joint density `w` is an exact rational polynomial on a rational box. Use `symexactmatrix` for noninteger box bounds. The joint density need not factor or already integrate to one. Studio verifies its nonnegativity and normalizes by its exact mass.

For each observed subset `S`, exact polynomial moments eliminate the unobserved coordinates. The resulting marginal density `m_S` and centered response moment `q_S` give the explained variance from the integral of `q_S²/m_S` divided by the mass. Polynomial division identifies exact polynomial coalition integrals. For a nonpolynomial quotient, Studio integrates the nonnegative numerator exactly on each dyadic subbox and bounds the denominator above and below. Neither an unresolved denominator nor an uncertified density produces an attribution.

`attributed` returns a single column of exact normalized effects. `attribution_enclosed` returns two rational bound columns. Coalition monotonicity and the exact total-variance identity constrain the interval allocations. `subset_variances`, `variance_contributions` and `exact_subset_count` retain the proof data. Set `require_exact=1` to request polynomial coalition integrals only. Set `box_depth` in 0–8 to control refinement. The response and density may have degrees up to six and 128 terms, with up to four continuous inputs.

- [Pentarnion script](../examples/statistics-and-signal-processing/dependent-polynomial-density-shapley/attribute-exact-and-enclosed-dependent-effects.p)
- [Studio worksheet](../examples/statistics-and-signal-processing/dependent-polynomial-density-shapley/attribute-exact-and-enclosed-dependent-effects.pw)

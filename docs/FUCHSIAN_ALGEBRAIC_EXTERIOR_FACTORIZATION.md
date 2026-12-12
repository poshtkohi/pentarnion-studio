# Higher-order Fuchsian factors at algebraic poles

Use `sympoly("operator_factor", L, x, options(search="fuchsian_algebraic_exterior", factor_order=2))` for a rational regular-singular operator with irreducible finite pole divisors. Omit `factor_order` to search proper orders in increasing order. FLINT supplies the exact algebraic arithmetic. All returned factors have coefficients in `Q(x)`.

At each finite pole divisor `F`, Studio forms the additive-compound indicial characteristic polynomial in `Q[a]/(F(a))`. An exact norm enumerates candidate algebraic roots, and the pole-field trace pairing decides which roots admit a Galois-equivariant residue polynomial. Subtracting the largest derivative-index weight clears all finite poles of the exterior coordinates. At infinity, the rational compound exponents, the smallest derivative-index weight and the finite gauge traces give exact polynomial degree bounds.

The polynomial determining system searches the associated rational exterior solutions. Studio verifies the exterior equations, Plücker conditions and ordered recomposition in the original operator. When a common exponential gauge is supplied or detected, the reported jet coordinates are transported back to the original equation.

`exact_factor` reports the monic `right_factor` and exact zero `remainder`. `no_rational_right_factor` certifies exhaustion for the requested order or all proper orders if none was supplied. `exterior_search_unresolved` indicates a bound or unresolved Plücker system. Read the exact finite compound norms and residue polynomials in `exterior_attempts`. In addition to the usual exterior work limits, the finite pole field degree is at most eight and its product with the exterior dimension is at most 32.

- [Pentarnion script](../examples/symbolic-calculus-and-series/fuchsian-algebraic-exterior-factorization/find-compound-gauges-at-complex-poles.p)
- [Studio worksheet](../examples/symbolic-calculus-and-series/fuchsian-algebraic-exterior-factorization/find-compound-gauges-at-complex-poles.pw)

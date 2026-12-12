# Radical and point counts for finite polynomial ideals

`sympoly("zero_dimensional_radical",F,X[,options(sign=H)])` accepts
one to eight polynomial equations over the rationals in one to five
declared coordinates. Use a scalar or vector of generators in `F`
and list the coordinates in `X`. Computation uses lexicographic
Gröbner bases and standard monomials. The input must have unconditional
exact rational coefficients. A cancelled source denominator keeps its
original domain restriction.

When the quotient dimension is at most 24 and the candidate monomial
grid has at most 16,384 entries, the operation builds the symmetric
trace form of multiplication. The kernel verifies the congruence
`C' * T * C = diagonal` and the invertibility of `C` over the
rationals. The zero directions give `nilpotent_generators`. The
kernel checks that each raised to the quotient dimension vanishes
modulo the original ideal. It verifies containment of the original
ideal in the returned radical and checks that the radical quotient
dimension equals the trace rank.

The report's `value` is a Gröbner basis for the radical. The matrices
`trace_form`, `trace_congruence` and `trace_diagonal` give the exact
trace certificate in the order of `quotient_basis`. `quotient_dimension`
includes multiplicities. `radical_dimension` and `distinct_complex_points`
count distinct complex points including real points.
`distinct_real_points` is the signature of the trace form. With
`options(sign=H)`, the signatures of the forms weighted by `H`
and `H^2` classify every real point as positive, negative, or zero.

The operation distinguishes the unit ideal, positive-dimensional ideals
and finite ideals beyond the monomial or trace dimension cap. The unit
ideal returns a polynomial combination equal to one and zero point counts.
Check `has_point_counts` and `has_sign_counts` before using the respective
numbers. This workflow computes the radical without requiring a chosen
coordinate to separate the roots.

[Example project](../examples/symbolic-polynomials-and-ideals/exact-finite-polynomial-radical)
[Trace forms and Hermite's theorem](https://msp.org/jsag/2024/14-1/jsag-v14-n1-s.pdf)

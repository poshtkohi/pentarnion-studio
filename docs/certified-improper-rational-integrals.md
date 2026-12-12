# Certified improper rational integrals

`sympoly("certify_improper_integral",f,x,options(lower=a))` encloses the
integral of an exact real rational function from the finite rational
endpoint a to positive infinity. The numerator and denominator degrees
are limited to 24. The solver checks for denominator roots on the whole
half-line and retains source exclusions from symbolic cancellation.

An exact substitution `x=a+t/(1-t)` turns a convergent rational tail
into a regular integrand on the closed interval [0,1]. Exact Sturm
counts check the compactified denominator. The existing Arb
quadrature then bounds the whole integral using outward rounding.
`panels` and `bits` set the finite quadrature budget. An optional positive
rational `tolerance` sets the requested enclosure width.

A nonzero tail with relative degree less than two reports its exact
direction of divergence. If a finite pole or unresolved source guard
obstructs coverage, `domain_pole_or_exclusion` carries no enclosure.
A certified enclosure can also report that the requested width was
missed. The certified enclosure path uses optional FLINT Arb.

[Example](../examples/symbolic-calculus-and-series/certified-improper-rational-integrals)
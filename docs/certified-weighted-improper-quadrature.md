# Certified quadrature with algebraic endpoint weights

Use `sympoly("certify_weighted_improper_integral",R,x,options(lower=a,upper=b,lower_exponent=p,upper_exponent=q))` to enclose the integral of the exact rational body `R(x)` times `(x-a)^p (b-x)^q` over `(a,b)`. Omit `upper` and `upper_exponent` to integrate `R(x)(x-a)^p` over `(a,+∞)`. Omitted exponents equal zero. The endpoint exponents are exact rational values in [-8, 8] with denominators at most eight.

Exact polynomial division adds the body's endpoint zeros and poles to the supplied exponents. Sturm checks reject interior poles and exclusions. Exponents at or below -1 determine divergence, with exact endpoint signs and a separate result for opposite-sign divergent ends. Each integrable endpoint is regularized by a power substitution. The half-line compactification regularizes the finite endpoint and infinity together. FLINT Arb provides directed interval quadrature after substitution. An unsuccessful enclosure remains inconclusive.

The two-row `value` gives rational lower and upper bounds. `weighted_endpoint_data` records the effective valuations and transformed integrands. Set `tolerance` to test the sum's exact enclosure width. The implementation applies polynomial degree and power work bounds. Oscillatory, logarithmic and exponential tails and unregularized interior singularities are outside this operation.

- [Pentarnion script](../examples/symbolic-calculus-and-series/certified-weighted-improper-integrals/regularize-endpoint-singularities.p)
- [Studio worksheet](../examples/symbolic-calculus-and-series/certified-weighted-improper-integrals/regularize-endpoint-singularities.pw)

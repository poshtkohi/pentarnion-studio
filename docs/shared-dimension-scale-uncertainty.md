# Shared uncertainty in dimension scales

The optional `anchor_dependence` matrix extends `symadvanced("dimension_scales",...)` to anchors defined by shared monomials of positive uncertain factors. If its rows are anchors and columns are latent factors, anchor i equals the product of factor j raised to dependence(i,j). Exact rational exponents are accepted. The lower and upper bounds describe the latent factors. Include a factor with identical bounds to represent a fixed positive coefficient.

After solving the original exact dimension equations, Studio computes the effective latent exponent matrix M^T E. It takes extrema in the latent box using the sign of these combined exponents, then encloses any positive rational powers with directed exact root bounds. This retains correlations induced by the monomial model. For length u and time u^2, with u in [2,3], speed is u^(-1) in [1/3,1/2]. A ratio of two identical anchor monomials is exactly one.

The report exposes `anchor_exponents`, `latent_exponents`, `anchor_mode="shared_monomial_box"`, certified scale and reciprocal intervals, and the power certificates in its data. The dependence matrix must have one row per independent dimension anchor and 1 to 16 latent columns. All factors have positive rational bounds. Root degrees and arithmetic budgets follow the existing exact dimension scale contract.

The native regression checks correlated scales, exact uncertainty cancellation, invalid bounds/shapes and a denominator guard introduced by a dependence entry. The [program and worksheet](../examples/geometry-and-physical-models/shared-dimension-scale-uncertainty) use the normal callable operation.

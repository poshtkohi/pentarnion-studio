# Dimension scales with shared rational uncertainty

Use `sympoly("certify_rational_dimension_scales",D,U,options(anchors=I,anchor_maps=A,lower=L,upper=H))`. The columns of `D` describe quantities and `I` gives one-based independent anchor indices. Each entry of `A` is an exact rational function of the same declared latent coordinates `U`. The bounds of these coordinates are exact rationals. Integer columns can be written as ordinary matrices within the exact binary64 integer range. Use `symexactmatrix` for fractional bounds. FLINT is required when two or more latent coordinates are used.

Studio solves and independently verifies the exact exponent map from the dimensional equations. On each cell of a complete dyadic partition it checks the original domain and strict positivity of every anchor. For each quantity it combines and reduces the rational radicand before bounding it. Combining first retains exact shared cancellations. Outward rational root bounds enclose each scale, and reciprocal bounds follow by exact inversion. `anchor_exponents`, `anchor_intervals`, `reciprocal_scales` and `scale_certificate` retain the evidence.

Use `box_depth` in 0–8 to refine the shared partition and `root_bits` in 8–96 to refine positive rational roots. Failure to certify a whole original domain gives `scale_domain_unresolved` and no enclosure. The method supports up to four independent anchor maps and four shared coordinates within the rational polynomial work limits. The intervals are certified bounds and are generally wider than the exact extrema.

- [Pentarnion script](../examples/geometry-and-physical-models/certified-rational-dimension-scales/propagate-correlated-rational-anchor-maps.p)
- [Studio worksheet](../examples/geometry-and-physical-models/certified-rational-dimension-scales/propagate-correlated-rational-anchor-maps.pw)

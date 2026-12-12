# Solver-driven rational SDP and SOS certificates

Use `sympoly("search_affine_sdp", F, [x;y])` with an unconditional exact symmetric affine pencil. The result `verified_feasible` supplies rational coordinates in `primal_point` and the positive semidefinite matrix in `value`. The result `verified_infeasible` supplies a rational positive semidefinite separator in `value`. For a pencil `F0 + Σ xi Fi`, the separator `Z` satisfies `tr(Fi Z)=0` for every direction and `tr(F0 Z)=-1`. This proves infeasibility.

Use `sympoly("search_sos", p, [x;y])` with an exact real rational polynomial. The `gram_basis` holds the list of monomials and `value` gives an exact Gram matrix whose quadratic form equals the source polynomial. The exact rank and elimination pivots are available as `certificate_rank` and `certificate_pivots`.

Both searches use numerical affine and positive semidefinite projection to propose candidates. Exact rational arithmetic reconstructs the affine constraints, verifies positive semidefiniteness by congruence elimination, and recomputes the polynomial or separation identity. `conic_search_unresolved` leaves the question open. This includes many weakly infeasible pencils and problems whose feasible Gram matrices cannot be reconstructed at the available precision.

The SDP supports order up to 10 and up to eight affine variables. SOS uses at most four variables and a monomial basis of at most 12 entries. Set `iterations` in 1–1024, with 192 by default. Affine objectives, general conic families and complete SOS classification are outside these operations.

- [Pentarnion script](../examples/optimization-and-control/exact-conic-certificate-search/find-and-verify-conic-certificates.p)
- [Studio worksheet](../examples/optimization-and-control/exact-conic-certificate-search/find-and-verify-conic-certificates.pw)

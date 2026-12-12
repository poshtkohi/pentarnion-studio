# Exact Poisson structures

Use `sympoly("poisson_structure", P, X)` to check a Poisson tensor `P`
for a column `X` of distinct declared real coordinates. The exact native
backend accepts square tensors in two to five coordinates with rational
function entries over the rationals. Source singularities appear in
`conditions` and apply to all identities in the report.

The check first computes `P + transpose(P)`, then checks the Jacobi
identity on each strictly increasing coordinate triple. Inspect
`poisson_status` for `verified`, `not_skew` or `jacobi_failed`.
The report exposes `skew_residual` and, when the tensor is skew,
`jacobi_residual`. The latter is indexed by the one-based triples in
`data.jacobi_triples`, which are encoded in the report's JSON data string.
In two dimensions the Jacobi residual is empty because there are no triples.

Use `options(hamiltonian=H, dynamics=F, casimirs=C)` to verify a supplied
Hamiltonian, vector field, or Casimirs. Each option is independent.
The convention is `X_H = P grad(H)`. The report exposes the constructed
`hamiltonian_field`, the optional `field_residual = X_H - F`, and the
`casimir_residual` with one column per submitted Casimir. With a supplied
`F` and no `H`, add `degree` to search for a polynomial Hamiltonian.
When the tensor fails verification, these stages report `not_poisson`.

For a fixed polynomial tensor, `options(degree=N)` with `1 <= N <= 3`
computes a basis for all nonconstant Casimir directions up to that degree.
If `dynamics=F` is also supplied with no Hamiltonian, the exact linear
system returns one matching polynomial Hamiltonian when it has a solution.
Constants and the returned Casimir directions may be added to it.
`no_match_within_degree` applies only to this polynomial space.
The results do not classify general symplectic leaves or all conserved
quantities. A resource limit remains distinct from an identity failure.

The [Euler top example](../examples/geometry-and-physical-models/exact-poisson-euler-top/exact-poisson-euler-top.p)
also has a worksheet. Its tensor reproduces the three Euler equations for
a diagonal inertia model, and its quadratic Casimir is the squared angular
momentum.

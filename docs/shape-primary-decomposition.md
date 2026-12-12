# Primary decomposition in verified shape position

`sympoly("shape_primary_decomposition",F,[x;...;t])` accepts exact rational
polynomial generators in two to five declared coordinates. It first
verifies a lexicographic shape ideal
`(x-p_1(t), ..., f(t))`. The final coordinate is the caller's selected
candidate parameter. Factorization of `f` uses the optional native
FLINT backend. The parameter degree is limited to 32 and the lifted
primary decomposition to 12 components.

Each row of `value` contains the shared coordinate relations followed by
a primary power `q_i(t)^e_i`. The corresponding `radical_components`
row replaces that power by the irreducible `q_i(t)`. A row of
`parameter_components` contains the factor, its primary power, and its
CRT idempotent. `multiplicities` holds the exact nilpotence indices of
the factors in their components. `component_dimensions` holds the
degrees of the primary powers, including irreducible degrees.

The kernel verifies original generator membership in every lifted
component, exact nilpotence indices, and the residues of every
idempotent across all components. The product of the pairwise coprime
primary powers reconstructs the shape parameter polynomial. These
facts give the intersection of the lifted component ideals. The
membership and residue combinations are retained in `data`.

The operation retains the shape classification for positive-dimensional,
empty and finite non-shape ideals. A build without FLINT returns verified
shape evidence and an unavailable factorization outcome. A general
multivariate primary decomposition does not follow from this workflow.

[Example project](../examples/symbolic-polynomials-and-ideals/exact-shape-primary-decomposition)
[Exact shape verification](lexicographic-shape-position.md)

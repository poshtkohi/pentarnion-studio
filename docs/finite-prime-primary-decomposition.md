# Certified primary decomposition over a prime field

Use `sympoly("modular_primary_decompose",F,X,options(prime=p))`.
The optional `order` selects lexicographic, graded lexicographic or
graded reverse lexicographic order through the same names as
`modular_groebner`. This command accepts up to four variables and
eight polynomial generators. Coefficients must reduce exactly modulo
the declared prime. Use prime moduli from 2 to 257. An enumerated
finite quotient or finite block may have dimension at most 24.

The checked Gröbner basis gives a finite quotient algebra over
`GF(p)` with a standard monomial basis. Studio represents the Frobenius
map `v -> v^p` as an exact linear map on that quotient. Its iterated
kernels grow until their ranks stabilize. The stable kernel is the
nilradical because an element is nilpotent exactly when a large enough
Frobenius power vanishes.

The Frobenius-fixed subalgebra has one copy of the prime field for each
local factor. Each finite residue extension contributes exactly one
fixed prime-field coordinate, and nilpotent elements cannot be fixed
except at zero. Studio splits using all needed fixed coordinates and
verifies that their nonzero projectors square to themselves, are
pairwise orthogonal and sum to one. The projector count equals the
fixed subalgebra dimension, so each resulting factor is local.
A local factor with projector `e` has primary ideal
`I + (1-e)`. Adjoining the stable kernel yields the corresponding
prime. Exact quotient dimensions independently verify both totals.

The rows of `value` and `radical_components` contain
`[component_number, generator]`. Intersect the primary ideals to
recover the original ideal. `residue_degrees` and `component_lengths`
describe each factor. The report's `data` includes standard monomials
in the same order as the Frobenius matrix, fixed-space basis and stable
kernel. Oversized finite quotients report `complete=0`. The unit ideal
has no components and `complete=1`.

## Positive-dimensional finite and monomial blocks

After reduction in the declared characteristic, Studio recognizes a
basis split into a finite polynomial block and a disjoint monomial
block. Free variables may occur in neither block. The monomial block
is decomposed into explicitly verified intersections of pure power
ideals. This can preserve embedded components. The finite block uses
the same Frobenius certificate as a finite quotient.

The primary ideals are sums of one certified finite primary ideal and
one pure power ideal on disjoint coordinates. Extension and
intersection commute over the coefficient field. The quotient of
each resulting primary ideal consists of a finite local algebra with
truncated coordinate powers and free polynomial variables. Its
nilpotent coefficient ideal leaves a polynomial domain over the
finite residue field. A polynomial with nonzero reduction acts
injectively on each layer of the coefficient ideal's filtration.
A polynomial in the coefficient ideal is nilpotent. This proves
primaryness of each leaf. The original ideal is their intersection.

`decomposition_method` gives `monomial_intersection`,
`finite_fibre_polynomial_extension` or `finite_fibre_monomial_product`.
`krull_dimension` is the largest component dimension. The finite
block dimension and its reduced dimension are `fibre_dimension` and
`fibre_radical_dimension`. The finite block is the coefficient field
when it has no active coordinates. In positive dimension the whole
quotient and radical dimensions as vector spaces are reported as -1.
The report data contains the coordinate split, each component's Krull
dimension and nested finite and monomial proofs. Unsupported
nonmonomial positive-dimensional blocks still report `complete=0`.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/positive-dimensional-prime-field-decomposition)

Unlike a single primitive element search, this approach can split
three rational points over `GF(2)`, even though one scalar map cannot
distinguish all three. It also retains nilpotents when the characteristic
divides the local component length.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/finite-prime-primary-decomposition)

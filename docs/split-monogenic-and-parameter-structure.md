# Exact rational isomorphisms and polynomial multiplication families

## Split monogenic algebras

Use `symstructure("search_isomorphism",A,B,options(scope="rational_split_monogenic"))`
with exact rational unital commutative associative algebras, up to dimension
eight. The optional FLINT backend certifies the factorization of each power
basis relation. Studio checks a declared unit or solves the two-sided unit
equations, verifies associativity and commutativity, and checks that the
powers of the chosen generator form a basis. The scope applies when both
polynomials split into rational linear factors, with arbitrary positive
multiplicities.

The Chinese remainder theorem writes a split monogenic algebra as a product
of `Q[t]/(t^e)` factors. The multiset of local lengths `e` completely
determines rational isomorphism. A mismatch certifies the absence of any
rational linear isomorphism. For a match, Studio interpolates the generator
image from its Taylor coefficients at the target roots. It then verifies
both inverse identities and every ordered basis product in the original
coordinates. This allows arbitrary rational basis changes and requires no
signed-permutation restriction.

The result's `data` includes the two power relations, generators and local
factors. It describes all rational isomorphisms in this class. Each target
factor takes a source factor of equal length. On each factor, the local
nilpotent generator can map to any rational polynomial with zero constant
term and a nonzero linear coefficient, truncated at that factor's length.
For automorphisms, use the same table for A and B.

Factors are ordered by increasing length and then increasing rational
root. Optional `factor_order=P` gives the one-based source factor index for
each target factor, in target order. Optional `local_jets=J` provides a
symbolic matrix with one row per target factor and columns of orders 1
through the maximum length minus one. Coefficients at or above the factor
length must be zero. The default pairs factors in order and applies the
identity local substitution. The root value is supplied automatically.

Outcomes are `certified_isomorphism`, `no_rational_isomorphism`, and
`unresolved`. Nonsplit relations, nonmonogenic algebras, and tables outside
the exact unital commutative associative class do not give a complete
classification with this operation. Work limits can interrupt generation or
factorization. [Program and worksheet](../examples/algebra-and-identities/split-monogenic-and-parameter-structure)

## One-parameter multiplication families

Use `symstructure("polynomial_multiplication_family",A,options(parameter=t,first=P,second=Q))`.
Declare one real symbolic parameter. Each exact rational direction is a matrix
with one row per output coordinate and one column per ordered basis pair,
with the right input index varying fastest. Use `first=P` for the affine
family and include `second=Q` for a quadratic family. The original algebra
supplies the constant term. The direction matrices are unconditional and
parameter independent.

The kernel expands ordered associators exactly, then computes a monic common
polynomial whose real zeros are precisely the associative parameter values.
It does the same for commutativity and for preservation of the base table's
declared unit if present. Native Sturm counts and isolating intervals retain
irrational roots exactly. The four rows of `value` hold the associativity,
commutativity, fixed-unit, and joint equations, in that order. A zero equation
means the whole real line. `unit_status="not_requested"` indicates that the
base table declares no unit. In this case the joint equation checks the first
two properties.

The report identifies the first nonzero order in the associator at t=0,
with `-1` for an identically associative family. It checks supplied directions
for all real parameter values, including exceptional ones. This operation
does not infer a deformation or solve for unknown direction matrices.
[Program and worksheet](../examples/algebra-and-identities/split-monogenic-and-parameter-structure)

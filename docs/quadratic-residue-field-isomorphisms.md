# Rational isomorphisms of quadratic residue-field products

Use `symstructure("search_isomorphism",A,B,options(scope="rational_quadratic_etale"))`
with exact rational unital, commutative, associative tables of dimension one
through eight. Studio finds and checks a power basis for each table and uses
the optional FLINT backend to factor its monic relation. The complete class
has square-free relations with only linear and irreducible quadratic factors.

By the Chinese remainder theorem, each linear factor gives a copy of the
rationals. A monic quadratic `x^2+b*x+c` gives a field whose centered
generator has square `b^2/4-c`. Two quadratic fields match precisely when
the ratio of these squares is a nonzero rational square. The algorithm
compares multiplicities in every rational square class, including the
rational factors. An unmatched multiset certifies that no rational
isomorphism exists.

The report's `data` includes each normalized polynomial, centered square
and matched pair. Factors are sorted by degree, constant coefficient and
linear coefficient. Optional `factor_order=P` gives the one-based source
factor index for each target factor. Optional `conjugate_factors=C` gives a
zero or one per target factor. A one changes the sign of that quadratic
factor's centered generator. Rational factors require zero. Every
isomorphism in the declared class is given by these choices. Use the same
table on both sides to construct automorphisms, including independent
conjugation and permutation of equal residue fields.

The exact map is assembled by Chinese remainder interpolation and passes
the verifier for invertibility, ordered products and the two units. A
multiset mismatch returns `no_rational_isomorphism`. A repeated factor
or irreducible factor of degree above two stays unresolved in this scope.
The split monogenic operation handles repeated rational linear factors.
[Program and worksheet](../examples/symbolic-polynomials-and-ideals/quadratic-residue-field-isomorphisms)

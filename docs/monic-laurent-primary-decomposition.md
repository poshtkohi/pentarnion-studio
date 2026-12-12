# Rational prime components of monic Laurent towers

Studio can decompose a monic tower whose relations have the form
`x_i^d_i = m_i(T)`, with distinct left coordinates, degrees of at
least two and coefficient-one monomials in the free coordinates
`T`. The solver recognizes this shape in the checked Gröbner basis.
It keeps the faster coprime proof when its hypotheses hold.

The standard monomials of the constrained variables form a free
module over the polynomial ring in `T`. Localizing at the product
of the free coordinates is injective and makes every coordinate
invertible. The exponent lattice of the Laurent quotient has one
integer relation from each of the monic equations. Studio verifies
its Smith normal form and both unimodular changes of basis.

With no torsion, the Laurent quotient is a Laurent polynomial
domain and the original ideal is prime. With one nontrivial
invariant `g`, the Laurent quotient has a single torsion
coordinate satisfying `z^g=1`. Studio constructs the cyclotomic
polynomials by exact division and checks their product. Each
cyclotomic factor is irreducible over Q. The solver clears the
monomial denominators after substituting the torsion coordinate,
contracts each prime by saturation and verifies their intersection
over the original polynomial ring. The coordinate hyperplanes
remain included through these contractions.

The torsion-free and cyclic methods are `monic_laurent_tower_prime` and
`monic_laurent_cyclic_torsion`. For cyclic torsion the result's
`data` records the Smith invariants, torsion exponents, cyclotomic
orders and localizer. The rational primes may have nonreal points
and can meet along the coordinate boundary.

For more than one nonunit invariant, let N be the largest
invariant. Studio enumerates phase tuples for characters with
values in the Nth roots of unity. Multiplication of all phases
by a unit modulo N gives the rational Galois orbit. Each orbit
is represented by an exact monomial whose value generates the
cyclic image of that character. Its cyclotomic equation and
the ratios that express the remaining coordinates in terms of
that generator define a prime in the Laurent ring. The solver
checks the orbit sizes, contracts the primes, and checks their
ambient intersection. The method is `monic_laurent_abelian_torsion`.

The torsion group may have order up to 64. Both contraction
routes require room for an auxiliary saturation variable. The
polynomial, work and 24-component limits still apply. The report
records the grouped phases, primitive orders, orbit sizes and
monomial exponents. For three cubic coordinates over the same
parameter, the nine phases form one rational and four
quadratic orbits.

[Noncyclic program and worksheet](../examples/symbolic-polynomials-and-ideals/laurent-abelian-primary)

For `x^6=t^7` and `y^6=t^7`, the generic dimension over Q(t)
is 36. The Laurent ratio `y/x` separates four rational primes
from cyclotomic orders 1, 2, 3 and 6. The second example uses
two independent cusps, which give one prime despite their equal
degrees.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/monic-laurent-primary)

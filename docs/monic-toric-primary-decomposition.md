# Prime decomposition for monic toric towers

The default `sympoly("ideal_decompose",F,X)` recognizes a family of
monic binomial towers after it verifies their exact Gröbner basis.
It applies to two or more equations `x_i^d_i = m_i(T)`, where the
left coordinates are distinct, each right side is a monomial in the
free coordinates `T`, and each degree is at least two. The degrees
must be pairwise coprime. For each equation, the degree and all
exponents on the right must have gcd one.

For `N` equal to the product of the degrees, map each free coordinate
to its parameter raised to the power `N`. Map each `x_i` to the
monomial with exponent vector `N/d_i` times the right-side exponents.
The equations vanish under this map. Every normal monomial has
exponent on `x_i` strictly below `d_i`. If two normal monomials have
the same image, reduce the image exponents modulo `d_i` in every
free coordinate. Pairwise coprimality and the gcd condition force
the two exponents on each `x_i` to agree. The exponents on the free
coordinates then agree. This proves injectivity into a polynomial
ring, and therefore the input ideal is prime.

Read `complete` and `decomposition_method`. The method
`monic_toric_tower_prime` returns one component equal to its radical.
The report's `data` includes the scale, the declared coordinate
indices and the integer exponent vector for each image. This path
uses the exact rational polynomial kernel. It bypasses finite
generic-fibre construction and works without optional FLINT
factorization.

The curve example has degree 1,591 over the rational function field
in its free coordinate. The surface example uses two independent
free parameters. When the coprimality test fails, the
[Laurent lattice route](monic-laurent-primary-decomposition.md)
can certify more monic towers using Smith invariants and cyclotomic
prime contractions.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/monic-toric-primary)

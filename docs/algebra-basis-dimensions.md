# Physical dimensions of an algebra basis

Use `symstructure("basis_dimensions", A, D)` with an exact rational
algebra table `A` of dimension at most eight. Row `i` of `D` is the
seven-component physical dimension of basis vector `i`. The exact rational
SI exponents follow the order metre, kilogram, second, ampere, kelvin,
mole and candela.

Writing the ordered table as `e_i e_j = Σ c_ij^k e_k`, each nonzero
coefficient needs dimension `D_i + D_j − D_k`. The solver verifies the
additive dimension equation for each nonzero ordered term. Each returned
row stores the one-based indices `i,j,k` followed by that seven-component
required exponent vector. `dimensionless_compatible` is one when all
coefficients may be treated as dimensionless. Zero terms impose no
dimension requirement.

The operation records a dimensional convention for the supplied basis.
It leaves the algebra table, its basis and its numerical coefficients
as supplied. It does not infer initial physical units from a bare table
or attach quantities to ordinary algebra values.

[Program and worksheet](../examples/algebra-and-identities/exact-algebra-basis-dimensions)
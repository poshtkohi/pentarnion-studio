# Prime-field ideal elimination and saturation

Both operations accept up to four ordered variables and eight exact
rational polynomial generators. Use a prime from 2 to 2,147,483,647.
Rational denominators must be invertible modulo the prime. The
existing sparse limits permit input polynomials of degree up to 24
and at most 256 terms. The intermediate arithmetic has separate
polynomial, basis and work limits.

`sympoly("modular_eliminate", F, X, options(prime=p,eliminate=k))`
computes the ideal in the last coordinates of the declared lexicographic
order. Choose between one and all coordinates to eliminate. Studio
verifies the full reduced lexicographic Gröbner basis and retains the
generators free of those coordinates. The elimination theorem gives
completeness within the declared polynomial scope. Certificate row i
expresses output generator i as a linear combination of the input
generators over the prime field.

`sympoly("modular_saturate", F, X, options(prime=p,factor=s))`
computes the saturation by the powers of s. Studio adds a fresh leading
variable u, adds the relation u*s−1 and verifies the reduced lexicographic
basis of the augmented ideal. It retains the generators free of u.
Each reported certificate row expresses s raised to its reported
`saturation_exponents` entry times the corresponding output generator
as a combination in the original ideal. The exponent is a verified
witness and can exceed the smallest possible one. The auxiliary
clearing limit is 32, subject to the polynomial and work bounds.
A zero factor gives the unit ideal. A nonzero constant leaves the
ideal unchanged.

Read `is_reduced_basis`, `prime`, `value` and `certificate`. Coefficients
use canonical integer representatives of their field elements.
The example independently checks the certificates by reducing their
polynomial differences over the same prime.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/prime-field-elimination-saturation)

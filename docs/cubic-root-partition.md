# Exact one-parameter cubic root classification

Use `sympoly("cubic_root_partition",[a;b;c;d],t)` for the coefficients
of `a*x^3+b*x^2+c*x+d`. Each coefficient is an exact rational
function in one real parameter `t`. For a single rational parameter,
use `options(rhs=point)`.

The exact sign table isolates real breakpoints of the cubic
discriminant, the leading coefficient, source denominators, and
other coefficient expressions needed at degeneracies. For a cubic
with zero discriminant, the sign table also checks whether
`b^2-3*a*c` vanishes. This distinguishes triple roots from one double
and one simple root. If the leading coefficient vanishes, the
appropriate quadratic discriminant or linear/constant coefficient
decides the degree and counts. The zero polynomial has every root.
Source domain exclusions stay excluded, even after algebraic
cancellation. Irrational boundaries have exact rational isolating
intervals and certified signs.

Every admitted rational sample is separately specialized using
exact arithmetic. A square-free Sturm sequence counts real roots.
The degree of the square-free part counts all distinct complex
roots, including the real ones. Repeated gcds check maximum
multiplicity. `sample_checks` counts these independent checks.

`value` lists the degree, distinct real roots, distinct complex
roots, maximum multiplicity, and domain admission for each
parameter cell. A value of -1 represents the identically zero
polynomial and -2 represents an excluded cell. `rational_samples`
lists row numbers and exact samples. Cell boundary details are
available in the report's `data` field.

The shared exact sign table bounds the degree of the union projection
polynomial at 32, with the existing coefficient and work limits.
The example classifies `x^3-3*x+t` on both sides of its double-root
boundaries and verifies a triple root, a degree drop, and an excluded
source point.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/symbolic-cubic-root-partition)

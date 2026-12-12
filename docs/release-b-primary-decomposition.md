# Release B primary decomposition

## Interacting positive-dimensional ideals over prime fields

Use `sympoly("modular_primary_decompose",F,X,options(prime=p))`
with exact generators and at most four variables. Positive-dimensional
inputs support primes through 2,147,483,647. Direct finite decomposition
and finite Frobenius leaves are limited to p at most 257.
Larger-prime branches can use independent monomial, graph, and optional
factor certificates. The earlier finite quotient and separate monomial
product routes run first when available.

A linear graph relation with initial a defines one chart after inverting a.
The kernel eliminates the graph coordinate, certifies the smaller ideal,
and contracts the lifted primary and prime ideals back by saturation.
If the initial cuts off a component, the closed power ideal covers that
branch and preserves nilpotents. Coordinate separators and, with FLINT,
exactly reconstructed polynomial factors can also divide the ideal into
open and closed branches. FLINT irreducible factors certify principal
prime-power leaves. Other leaves can use the finite Frobenius and
monomial certificates.

Every accepted split recomputes the exact intersection. The final proof
verifies the intersection of the retained components again after dropping
leaves whose ideals contain another primary ideal. The exact
component ideals and their radicals are returned in `value` and
`radical_components`. The `data` includes the graph and separation
evidence, checked branch powers and component Krull dimensions.

The recursive search accepts at most six levels, 32 tried candidates and
24 primary leaves. Saturation splits check powers through 16.
Optional factor discovery uses at most 64 terms and total degree 12.
Input, Gröbner and work limits still apply. If the chart or factor search
cannot certify the entire interaction, the outcome remains partial.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/interacting-prime-field-primary-decomposition)

## Polynomial prime covers over the rationals

Pass `parameter_maps=M,map_parameters=T` in the options record of
`sympoly("ideal_decompose",F,X,options(...))`. Each row in M lists the
polynomial images of the coordinates X. T is a column of fresh real symbol
identities. Map polynomials use exact rational coefficients, and at most
eight maps and four parameters are accepted. The total number of ideal
coordinates and map parameters is at most eight.

Studio eliminates the graph parameter variables to compute each map's
kernel. Each kernel is prime because the image lies in an integral
polynomial ring. It then verifies that the intersection agrees with
the original ideal in both directions. Supplying maps that omit any
component or remove a scheme multiplicity gives an incomplete report.
The result is an exact radical primary decomposition when the maps
certify equality. This route uses the native rational Gröbner and
elimination kernel and does not require FLINT.

The regular-chain search also recognizes translated monomial
staircases. It verifies rational translations inferred from pure powers,
splits the resulting monomial ideal into pure-coordinate power ideals
and lifts their unit-initial regular chains. The final exact intersection
in original coordinates retains the original thickening. The optional
translation search accepts up to four variables, degree 12 and at most
64 terms per basis polynomial.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/parametrized-rational-primary-decomposition)

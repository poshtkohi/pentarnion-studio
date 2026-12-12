# Exact rank specialization in a containing number field

An algebraic rank chart over `Q(a)` can have exceptional parameter values
outside the coefficient field. To evaluate a system at a declared exact
point in a containing real field, supply `point` and
`specialization_field=options(generator=b,modulus=g,lower=l,upper=u)` to
`sympoly("algebraic_system_cases",...)`. The original coefficient field
still needs its own irreducible modulus and real isolating interval.
Use different symbols for the coefficient generator, containing-field
generator, and parameters.

The optional `image=e` gives the proposed expression for `a` in `Q(b)`.
It must be exact and unconditional. Studio reduces it modulo the target
modulus and checks that it is the specific real root selected for `a`.
If omitted, the native algebraic embedding search tries to determine it
and verifies any result by the same exact checks.

The matrix, right-hand side and any declared open parameter interval
endpoints use the original coefficient field. The point entries may use
both field generators. Conditions introduced by evaluating the point are
checked separately from those on the original system. A source pole
remains excluded after the embedding and specialization.

On success, `field_degree` and `specialization_field_degree` give the
active field degree. `source_field_degree` gives the original degree.
`specialization_generator_image` lists exact coefficients of the mapped
source generator in the target power basis. The specialized value
contains the unscaled kernel and particular columns in the target field.
The report retains both field selectors, the embedding evidence and
any verified point conditions. An incompatible or unresolved embedding
does not return a specialized rank or solution.

The method uses the exact-field degree, matrix-size and work bounds of
the underlying algebraic rank workflow. It specializes a requested point.
The generic rank charts and their real branch feasibility remain separate
operations. A point defined by several unrelated fields can first be
expressed in a verified compositum.

[Paired program and worksheet](../examples/symbolic-polynomials-and-ideals/algebraic-rank-specialization-extension-field)

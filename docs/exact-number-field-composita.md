# Exact arithmetic across number fields

Studio accepts exact irreducible rational moduli of degree 2–32 for
`algebraic_field`, `algebraic_matrix`, `algebraic_invariants` and
`algebraic_embed`. Modulus coefficients are listed in increasing order of
degree. The optional FLINT backend checks irreducibility. A selected real
or complex root determines the embedding without changing the field's exact
power-basis arithmetic.

For `algebraic_embed`, equal monic moduli allow an inferred formal generator
map even when no roots are selected. With both roots selected and input
degree product at most 64, Studio can also prove noncontainment when the
exact degree of their sum does not divide the target field degree. A sum of
elements of the target would itself generate a subfield that satisfies that
divisibility. The report calls this `selected_roots_not_contained`. If a
bounded relation search fails without a proof of noncontainment, the
outcome remains unresolved.

Use `algebraic_compositum` to evaluate expressions involving two selected
roots in their exact common field. The input below chooses the positive roots
of the two quadratic polynomials.

```text
syms a b real;
symbolic_matrix f=symexact([-2;0;1]);
symbolic_matrix g=symexact([-3;0;1]);
record right=options(generator=b,modulus=g,lower="3/2",upper="2");
record joined=sympoly("algebraic_compositum",[a+b;a*b;1/(a+b)],a,
    options(modulus=f,lower="1",upper="3/2",target=right));
mathdisplay(joined.value);
```

Use distinct symbols for the two generators, each with an exact open real
isolating interval or a 2 by 2 exact `complex_box`. The two rows of the box
contain the real and imaginary bounds respectively. The input expressions
can contain both generators and exact rational constants. The supported
arithmetic is addition, subtraction, multiplication, division and integral
powers from −128 to 128. Source denominator exclusions still apply after
cancellation.

The result expresses both generators in the power basis of
`theta = a + primitive_multiplier*b`. The columns in `value`,
`source_image` and `target_image` give coefficient rows in ascending power
order, starting at 1. The exact monic `modulus` is a column vector in the
same order. `root_kind` identifies the reusable real interval `lower` and
`upper`, or the reusable complex `complex_box`. The `data` field also
records both selected input fields and the verified source conditions.

Studio tries small integral multipliers and recovers the input generators
by polynomial GCD in the candidate field. It verifies both input moduli,
the primitive-element identity, and equality to the original *selected* roots
before returning coordinates. Any returned field admits both exact
embeddings. Numeric approximations are used to propose isolating intervals
and rectangles, which are then checked by exact comparisons against every
root of the modulus.

The two input degrees may have product at most 64 and the resulting field
at most degree 32. Moduli and generated root selectors are subject to a 256-bit
coefficient or endpoint bound. Rational intermediate coefficients are bounded
to 4,096 bits. Up to 256 input entries are accepted, subject to the work and
report-size budgets. Exhausting all 16 primitive-element candidates returns
`partial` without coordinates. Invalid, ambiguous or missing selectors and
zero denominators return diagnostics.

[Paired program and worksheet](../examples/precision-arithmetic/exact-number-field-composita)

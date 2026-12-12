# Caputo equations and formal differentiation

Use a fractional descriptor when you want to inspect and archive a
Caputo problem, including its lower terminal and initial conditions.

    record model=fdemodel(rhs,states,time,initial,options(alpha="1/2",t0=0));
    mathdisplay(model);

For a declared algebra-valued ODE RHS, use
`fdemodel(typed_rhs,initial,options(alpha="1/2",t0=0))`.
The ordinary declaration supplies a checked vector field and immutable
basis. The new record gives that field a distinct common-order Caputo
operator. Its mathematical display shows the expanded real-coordinate
equations. The **Original equation** view keeps the typed brackets.
Imported algebra tables retain their basis and table identity in the
descriptor. A real coordinate vector is available for initial data even
when the selected field uses an algebra internally.

The order is a fixed real value in \(0<\alpha\leq1\). Use exact rational
or decimal strings to retain the intended input even near one.
In a descriptor, `alpha` and `lower_terminal` are serialized scalar
expression strings. `equations` is the expanded coordinate RHS with
the versioned Caputo display metadata, and `initial` is the original
evaluated input. Studio can save the record with the existing workspace
archiver. Copy Source builds the expanded problem again and retains
the typed original as display-only provenance where available.

Use `caputodiff(expression,t,"1/2",0)` for a formal operator. It is
additive, removes time-independent factors and gives zero for a
time-independent expression. General time-dependent expressions remain
formal. A Caputo descriptor is a separate model kind for purposes of
ordinary Lie, variational, and other ODE analyses. Use matching native
field definitions when solving binary64 problems from the worksheet.

[Paired algebra example](../examples/delay-and-fractional-equations/fractional-ordered-models)

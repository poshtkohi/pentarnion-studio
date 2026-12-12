# Characteristic decomposition of implicit scalar differential equations

```p
syms x v a real;
record branches=sympoly("differential_characteristic_decompose",
    [v^2-4*x; a-2],[x;v;a]);
```

Pass exact polynomial equations, interpreted as zero, followed by consecutive
jet symbols. The first symbol is the dependent variable, the second its first
derivative, and so on. One dependent variable is supported. An optional
`time=t` declares an independent clock with derivative one. Coefficients are
rational, with possible polynomial dependence on the clock.

Studio factors a lowest-order equation exactly. For each irreducible factor
it computes the separant, the derivative of that factor with respect to its
highest jet. Away from a zero separant, differentiating the factor determines
the next jet as a rational expression. Repeating this step expresses higher
jets in the chart. Studio checks the chain rule, substitutes those expressions
into the other equations, and verifies the resulting localized differential
prime components.

On the persistent singular branch the factor and its separant both vanish.
Their exact lexicographic elimination supplies a lower-order equation or a
nonzero constant. When there is a lower-order equation the algorithm recurses
and retains the other constraints. The report records the factor, separant,
lower equations, and the polynomial combinations witnessing the elimination.

For `v^2-4*x=0` the regular chart has `a=2` where `v` is nonzero, and
the persistent singular component has `x=0`, `v=0` and all higher jets zero.
Adding `a-2=0` leaves the moving component. Adding `a-3=0` excludes both.
The regular component's restriction is about the chart. It can have a
continuation through an isolated zero of its separant.

Read `complete` for the coverage. The `components`, `splits`, and
`unresolved` fields carry the exact chart data. Component equations use the
local chart coordinates, and `jet_formulas` recovers every declared jet.
Coverage is a possibly redundant cover of the radical differential ideal in
the stated ordinary scalar class. The solver does not decide real
nonemptiness of every algebraic component.

The native FLINT backend is required. The limits are eight input equations,
six symbols across the jet column and clock, polynomial degree 24, up to
six ordinary closure steps per regular chart and 1–48 chart factors.
Established kernel term, coefficient and work limits also apply. A result
marked partial retains the verified components it found. Systems with
multiple implicit dependent functions, unrestricted rankings and partial
differential ideals require different algorithms.

[Program and worksheet](../examples/symbolic-calculus-and-series/differential-characteristic-components)

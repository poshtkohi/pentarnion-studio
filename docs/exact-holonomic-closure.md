# Exact differential closure

`sympoly("operator_closure",A,x,options(right=B,operation="sum"))`
returns a nonzero polynomial differential operator annihilating the
sum of any solutions of `A f=0` and `B g=0` on a common regular interval.
Use `operation="product"` for products. Inputs are coefficient columns
in increasing derivative order, with exact rational polynomials in one
declared real independent variable. Each input order is one to four.

The kernel writes each input as a first-order companion system. It uses
the direct sum of the two systems for addition and the tensor product
system with its Leibniz derivative for multiplication. Each successive
output derivative is a rational row on that system's states. Exact
elimination finds the first dependence of these rows over Q(x). The
kernel clears denominators, removes common polynomial factors, and
verifies the result against the original derivative rows. The returned
operator has the lowest order in that observation module. A specific
choice of input solutions can satisfy an equation of lower order.

`value` lists the coefficients, `result_order` is the derivative order,
and `state_dimension` gives the size of the product or direct sum states.
The report retains the original leading-coefficient exclusions. The
returned operator's own leading coefficient can introduce additional
singular points, so regular domains must also be checked when solving
the new equation. The coefficient and work bounds apply to intermediate
rational arithmetic.

[Sum and product program and worksheet](../examples/symbolic-calculus-and-series/exact-holonomic-closure)

`sympoly("operator_transform",A,x,options(operation=...))` uses the same
exact observation-row certificate for `"derivative"`, `"antiderivative"`,
or `"polynomial_pullback"` of solutions of a single source operator of
order one to four. For the last option supply `map=P`, an exact polynomial
in `x`. The source equation uses `x` as a placeholder for its independent
variable. The new operator applies to the composition with `P(x)`.
The solver applies the chain rule to the companion system, retains the
preimages of the source singularities, and supports zeros of `P'(x)`.
Antiderivatives include arbitrary constants.

[Transformation program and worksheet](../examples/symbolic-calculus-and-series/exact-transforms-of-differential-operators)

## Power-series recurrences

[Reconstruction and exact operator conversion](series-recurrence-reconstruction.md)

## Formal adjoints

Use `sympoly("operator_adjoint",A,x)` with coefficients in ascending
derivative order. It expands `(a_k D^k)^* = (-D)^k a_k` into the same
left-coefficient convention and verifies the result using two independent
coefficient calculations. Real rational polynomial operators through
order 16 are supported. `self_adjoint` reports exact equality of the
formal expressions. Boundary conditions and operator domains determine
when a corresponding differential operator is self-adjoint in a
function space.

[Formal-adjoint program and worksheet](../examples/symbolic-calculus-and-series/exact-formal-adjoints)
[Noncommutative differential-operator conventions (Chyzak)](https://specfun.inria.fr/chyzak/Mgfun/Sessions/Ore_algebra1.html)

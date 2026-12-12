# Seventh-order Radau IIA in multiple precision

Set `method="radau7"` in `mpodesolve` or `mpcomplexodesolve` to
integrate a stiff initial value problem with four-stage Radau IIA.
The report identifies the method as `radau_iia_7`. The original
`radau` option continues to select three-stage, fifth-order Radau IIA.
Use either stiff method with a real clock and up to sixteen real or
eight complex state components, subject to the output and work bounds.
Bound-parameter sensitivities count toward the combined state budget.

The interior collocation nodes are the three roots of
`35 c^3 - 45 c^2 + 15 c - 1`. The fourth node is 1. The kernel computes
these nodes with guard bits and integrates each Lagrange polynomial
to form the tableau. It forms each collocation Jacobian from exact
symbolic derivatives and evaluates the stage equations at the working
precision. The method uses the difference between a full update and
two half updates to control the next step. The retained samples and
tangents use the two half updates.

The constant nonsingular `mass` option and analytic tangents use the
existing precision-native matrix factors. Complex fields use paired
real coordinates and pack their sampled states as MPC values. A completed
trajectory has numerical convergence evidence from the local error check.

[Real program and worksheet](../examples/ordinary-differential-equations/multiprecision-seventh-order-radau)

[Complex program and worksheet](../examples/ordinary-differential-equations/multiprecision-seventh-order-complex-radau)

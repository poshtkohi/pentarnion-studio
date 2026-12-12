# Implicit known input laws

Both `sympoly("trajectory_identifiability",...)` and
`sympoly("constrained_output_eliminate",...)` accept a first-order implicit
system for the known inputs. For `inputs=[u;w]` declare
`input_derivatives=[du;dw]` and give a column of exact residuals in
`input_residuals`. Each residual must equal zero. The residuals may
depend on the known inputs, their first derivatives and the optional
clock. Use these options in place of `input_law`.

## Regular determining equations

Studio clears the residual denominators and searches for a determining
subsystem affine in the declared derivatives. The solver uses its
square coefficient matrix, or its Gram matrix for a rectangular system.
For real inputs, a nonzero Gram determinant is equivalent to full column
rank. Cramer's rule yields an exact rational derivative graph. Studio
checks every original residual against the result, including nonlinear
residuals in a mixed system. The original rank and denominator
restrictions are retained even if cancellation removes them from the
derivative graph. Cancelled source restrictions involving derivative
symbols are pulled back to the graph as well.

If `input_constraints=C` supplies polynomial input equalities, the solver
appends their first total derivatives to the determining equations.
A clock satisfies `t'=1`. Studio checks that the resulting law preserves
the input ideal. This can determine missing derivatives in a constrained
implicit system, or recover all derivatives from a regular algebraically
prescribed input with no independent residuals. For example,
`input_constraints=u-t^2`, `input_derivatives=du` and `time=t` give
`du=2*t`.

```text
syms x u w du dw y y1 y2 real;
record r=sympoly("constrained_output_eliminate",[w;x],x,
    options(inputs=[u;w],input_derivatives=[du;dw],input_residuals=du-u,
    input_constraints=w-u^2,jets=[y,y1,y2]));
```

The returned graph has `du=u` and `dw=2*u^2`. Its eliminated output
ideal implies `y1=w`, `y2=2*u^2` and `w=u^2`.

## Hidden constraints from repeated elimination

With `input_index_depth=1..3`, Studio eliminates the derivative symbols
from the current residuals and their available tangency equations. It
adjoins every new polynomial constraint on the inputs and clock, checks
the Gröbner combination that derives it, and appends its first derivative.
This process repeats up to the requested depth. The final graph still
requires a verified full-rank derivative system and preservation of the
enlarged constraint ideal.

For `u'=w`, `w'=v`, and `u=0`, two rounds discover `w=0` and
`v=0`. Differentiating the latter gives `v'=0`, which completes the
rate graph. Read `input_prolongation_rounds` and `input_prolongations`
for the hidden constraints and combination certificates.

[Program and worksheet](../examples/inference-and-experiment-design/trajectory-signs-and-hidden-inputs)

## Nonlinear derivative branches

Supply `input_branch=G` when a rational rate graph is known for a
nonlinear implicit law. Studio substitutes it into all residuals, verifies
the input ideal, and computes the derivative Jacobian at the proposed
graph. A nonzero Jacobian or Gram determinant certifies local uniqueness
of the derivative branch. The analytic trajectory is considered on this
selected regular graph. For instance, `input_residuals=du^2-u^2` and
`input_branch=-u` certify the minus branch where `u` is nonzero.
The other branch is a different known law.

The report gives `input_law_status`, `input_law_equations`,
`input_derivative_graph`, and `input_regularity_guard`.
`localization_guard` includes all nonzero restrictions used for the
trajectory or output-jet projection. For an identifiability analysis,
a fixed initial input on the excluded set cannot establish identification.
The same rational analytic trajectory, witness, and finite projection
contracts apply after reduction to the certified graph.

The implementation accepts up to four input rates, eight source residuals
and eight ring symbols including the rate coordinates. The underlying
paired-model or output projection imposes its own symbol limit. It covers
full-rank first-order laws on their regular domains and checked rational
nonlinear branches. Singular points, algebraic rates without a supplied rational or augmented
graph, branch switching, and input laws whose prolonged determining
equations still lack a regular full-rank graph remain outside the certificate.

### Lifting an algebraic rate

A known input can carry an auxiliary algebraic rate coordinate.
For `(u')^2=u`, declare inputs `[u;v]`, rate symbols `[du;dv]`,
the residual `du-v` and the invariant constraint `v^2-u`.
The augmented graph has `du=v` and `dv=1/2` where `v` is nonzero.
It represents both real branches by their own initial auxiliary rate,
without requiring a rational formula for `u'` as a function of `u`.
The program and worksheet give its output-jet projection.

[Program and worksheet](../examples/symbolic-calculus-and-series/implicit-input-law-certificates)

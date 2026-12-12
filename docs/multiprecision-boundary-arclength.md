# Multipoint boundary functionals and MPFR pseudo-arclength

In [MPFR shooting](multiprecision-boundary-values.md), replace
`left_state` and `right_state` with `node_symbols` to write a
boundary functional on any supplied knot. Give a matrix of distinct
symbols with one row per knot, in clock order, and one column per
state. The Jacobian includes analytic derivatives with respect to all
specified symbols. The independent tighter reintegration checks
continuity and evaluates the functional on the independently updated
node values. Integral accumulators can be used in the same functional.

To follow a branch with a free parameter, declare that parameter as
a state with exactly zero derivative. Give all physical boundary
residuals, leaving one fewer equation than coordinates. Set
`arclength_coordinate` to the 1-based index of the free state and give

- `arclength_previous` and `arclength_current`, two nearby
  seed matrices with one row per knot and one column per state, ordered
  in the intended continuation direction.
- `arclength_step`, a positive MPFR distance in the unscaled
  Euclidean coordinates of all node states.
- `arclength_steps`, the number of requested corrections, from
  1 to 32.

The solver first corrects and checks both seeds while fixing the free
coordinate at the corresponding leftmost seed value. Let \(z_k\)
and \(z_{k-1}\) be the last two corrected node vectors and let
\(\tau_k\) be the unit secant from \(z_{k-1}\) to \(z_k\). Each step
predicts \(z_k+\Delta s\,\tau_k\) and corrects the full nonlinear
boundary problem with the additional plane equation
\[
\tau_k^{\mathsf T} (z-z_k) = \Delta s .
\]
The augmented Newton system can remain regular as the free
parameter turns at a fold. It shares the original MPFR
continuity, boundary and full-rank checks. The integration budget
covers both seed corrections and every continuation step. A zero
secant, an unresolved correction, or integration exhaustion
ends the run.

`arclength_completed` counts the verified corrections after the
seeds. `arclength_initial` and `arclength_parameters` include both
accepted seeds and the accepted continuation points. Each row of
`arclength_initial` contains the corrected leftmost state. The ordinary
trajectory fields describe the most recent attempted correction.
This is a local numerical method. Step size and variable scales affect
which branch it follows. The method does not classify all branches or
prove existence, uniqueness, or the exact location of a fold.

The [script](../examples/ordinary-differential-equations/multiprecision-boundary-arclength/continue-through-fold.p)
and [worksheet](../examples/ordinary-differential-equations/multiprecision-boundary-arclength/continue-through-fold.pw)
check a nonlinear condition at a genuine interior knot and continue
from \(x>0\) to \(x<0\) around the fold \(p=x^2\).

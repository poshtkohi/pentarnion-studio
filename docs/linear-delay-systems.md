# Constant-delay real linear systems

Use <code>ddesolve_linear(A, B, history, options(delay=...,steps=...))</code>
for the real system <code>x'(t)=A*x(t)+B*x(t-delay)</code>. The two real
matrices are square and have 1 to 32 coordinates. Each history row is a
state sample and each column is a coordinate. At least two history rows
give uniformly spaced values from <code>t0-delay</code> through
<code>t0</code>, including both endpoints. The last row supplies the
initial state.

The fixed step is <code>delay/steps_per_delay</code>. The default number
of steps per delay is the smallest multiple of the history interval
count that is at least 64. An explicit value must be a multiple of that
interval count. The operation returns one sample for each of
<code>steps+1</code> grid nodes. The optional <code>t0</code> defaults to
zero. An optional <code>max_native_operations</code> lowers the host
solver budget.

The method of steps integrates with classical RK4, uses piecewise-linear
history interpolation, and uses cubic Hermite interpolation of completed
solution steps at delayed midpoints. The integration grid aligns with
all history knots and their delay translates. The result fields
<code>t</code>, <code>values</code> and <code>derivatives</code> are real
matrices. <code>initial_derivative_jump</code> is the initial computed
right derivative minus the final history slope on the left.
<code>potential_breakpoints</code> lists history-knot translates that can
affect smoothness. The actual derivative order affected depends on
the system. <code>step_operator_scale</code> reports the step times
the maximum row sum of absolute current and delayed coefficients; it is
a scale diagnostic. The method uses fixed steps and returns floating-point
samples. The reported errors in the test suite use independently known
solutions.

Studio accepts at most 99,999 integration steps plus the initial sample.
The standalone numerical kernel supports at most 250,000 integration steps and 131,072 steps
per delay, with lower limits imposed by the active workload and
coordinate budgets. Work is charged in deterministic chunks and the solve
can be cancelled. The verified scope is fixed positive delays and
real constant coefficient systems with explicit history samples.

The [constant-delay benchmark](../examples/delay-and-fractional-equations/constant-delay-history) checks
the analytical solution of <code>u'(t)=u(t-1)</code> and a piecewise-linear
history kink in both script and worksheet form.


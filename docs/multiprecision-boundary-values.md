# Multiprecision boundary-value shooting

Use `mpbvpsolve(model, initial, knots, options(...))` for a real
coordinate ODE with nonlinear endpoint equations. `model` may be an
ordinary declared ODE or a symbolic coordinate model. Initial data
and increasing knots can be exact expressions or real precision
tensors. Use `node_guess` to give a separate seed row for each knot.

Give one expression in `boundary` per state coordinate. Each
expression is a residual that must vanish. `left_state` and
`right_state` give two vectors of distinct real symbols in model
coordinate order. The solver substitutes the leftmost and rightmost
states for those symbols. Supply `node_symbols` as a knot-by-state
matrix of distinct symbols instead of both endpoint vectors to include
nonlinear multipoint constraints on interior states. Use `parameters=options(...)` for fixed
named quantities in the ODE or residual. For an integral condition
\(\int_a^b g(t,y(t))\,dt\), add a state \(q'=g(t,y)\), constrain
\(q(a)=0\), and use \(q(b)\) in the endpoint residual. Constraining
an accumulator at both ends adds an equation, so balance the total
number of equations and unknown coordinates. To solve for an unknown
coefficient, add it as a state with zero derivative.

The solver uses multiple shooting with analytic initial-state tangents
and symbolic derivatives of the endpoint residuals. MPFR is used in
the field, shooting Jacobian, complete-pivot linear solve, damping,
and output. Supported integration methods are `midpoint` (default),
`radau`, and `radau7`. `digits` defaults to 50 or the precision
inherited from the inputs when higher. `atol` and `rtol`
are IVP tolerances, and `tolerance` is an absolute tolerance
for the boundary and continuity residuals. Use strings or exact
symbolic values for a tolerance that must avoid binary64 conversion.
The default relative tolerance is zero. The default absolute and
residual tolerances are \(10^{-26}\) and \(10^{-20}\) for midpoint,
and \(10^{-13}\) and \(10^{-10}\) for Radau.

The solver supports 2 to 13 knots, 1 to 16 real coordinates, and at
most 64 total node unknowns. `samples_per_interval` is 1 to 32 and
defaults to 4. `max_iterations` is 1 to 80 and defaults to 20 per
parameter value. `max_steps` is 1 to 100000 and defaults to 8192
attempted IVP steps across the entire request, including correction
and verification.

Set `continuation_parameter` to the name of an ODE or boundary
parameter and supply `continuation_values` as a vector of up to 32
values. The solver visits them in the supplied order, keeping the
verified node states as the next seed. `continuation_completed`
counts verified steps in that sequence. The continuation output stores
the completed parameter values and their corrected left endpoint
states. A numeric failure stops the sequence. This fixed-parameter
continuation can fail at folds or branch jumps. For a solved-state
parameter and continuation through a fold, use
[MPFR pseudo-arclength continuation](multiprecision-boundary-arclength.md).

`node_states` contains corrected node seeds and `states` gives the
sampled, independently reintegrated trajectory. `verified == 1`
requires converged Newton residuals, a full-rank working-precision
Jacobian, and tighter independent integration passing the endpoint and
junction checks. These checks give numerical evidence for the
computed branch. They do not enclose solutions or establish existence
or uniqueness.

The [program](../examples/ordinary-differential-equations/multiprecision-boundary-values/nonlinear-integral-boundary.p)
and [worksheet](../examples/ordinary-differential-equations/multiprecision-boundary-values/nonlinear-integral-boundary.pw)
solve \(x'=0,\ q'=x,\ q(0)=0,\ x(0)q(1)=s\) for \(s=2,3\).

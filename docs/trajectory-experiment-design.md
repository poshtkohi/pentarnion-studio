# Trajectory experiment design

`bayes_trajectory_design(@transition,@observation,nominal,prior_covariance,candidates[,options])`
compares proposed starting states, input protocols and observation
schedules. The transition and observation are typed native callbacks
with leading real scalar arguments ordered by time, state components,
inputs and model parameters. A multi-output callback
returns named real outputs. Optional `transition_parameters` and
`observation_parameters` bind trailing fixed arguments.

Each entry in the candidate tuple is an options record with five fields.

- `initial` gives the initial state at the first grid node. It is
  held constant under parameter differentiation.
- `grid` is a strictly increasing vector with at least two times.
- `inputs` has one row per interval and one column per input channel.
  Use a zero channel for a model with no external input.
- Each `schedule` row is `[node,channel]` using one-based indices.
  Rows can be in any order and can repeat. An observation at an
  interior knot sees the new input. At the last node it sees the
  input on the last interval.
- `noise` is the positive-definite Gaussian covariance in schedule
  row order. It can correlate observations across times and channels.

By default the transition returns the next state. With `method="rk4"`
it returns derivatives, integrated by one classical fourth-order
Runge–Kutta step per interval, with the input constant over that interval.
Include protocol discontinuities in the grid and check convergence by
refining the grid before drawing conclusions about a continuous model.

Native automatic differentiation propagates state sensitivities and
differentiates the observation, including direct parameter dependence.
The linearized Gaussian score is one half of
`log det(I + prior_covariance * H^T * noise^(-1) * H)`, with `H` the
scheduled observation sensitivity at the nominal parameter vector.
The report gives one score per candidate and the winning schedule,
predicted mean and sensitivity. The report also gives the native operation count. The first candidate wins an exact
floating-point tie. The score is local to the nominal parameters
and ranks only the supplied candidates. The continuous calculation uses
binary64 integration without a rigorous discretization error enclosure.

The operation accepts up to 64 candidates, 12 states, 12 parameters,
eight inputs, 32 observation channels, 64 scheduled observations per
candidate, 2,049 grid nodes per candidate and 16,384 nodes overall.
Native work and cancellation settings apply.

[Program and worksheet](../examples/inference-and-experiment-design/trajectory-experiment-design) ·
[D-optimal design](https://www.itl.nist.gov/div898/handbook/pri/section5/pri521.htm)

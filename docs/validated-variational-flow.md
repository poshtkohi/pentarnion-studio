# Validated nonlinear variational flow

`sympoly("certify_nonlinear_flow",F,X,options(initial=...,time=...,variational=1))`
encloses the flow and its derivative with respect to the initial state in up
to six real states. Initial conditions may be points or closed exact rational
boxes. Autonomous and explicitly time-dependent fields can be integrated
forward or backward. With `non_autonomous=1` include the time symbol after the
state symbols and optionally supply `t0`.

Field components can use exact rational expressions, the constant `pi`,
and the real elementary functions `sin`, `cos`, `exp`, `atan`, `log` and
`sqrt`. The state, Jacobian and time-derivative evaluations all use
outward-rounded Arb arithmetic. Each closed tube must stay inside the
analytic domain, including strictly positive logarithm and square-root
arguments and nonzero denominators. A tube that reaches an unverified domain
boundary leaves the later trajectory unresolved. Nonsmooth absolute-value
fields and other unsupported calls are rejected.

The state solver validates each closed interval slab by a Picard tube and
second-order Taylor endpoint enclosure. On the same tube the derivative
matrix starts at the identity and obeys $V'=DF(t,x(t))V$. The strict
slab contraction bound $q=|h|\sup\|DF\|_\infty<1$ gives
$\sup\|V-I\|_\infty\le q/(1-q)$. Outward-rounded interval integration
of $DF V$ then gives the local endpoint derivative enclosure. Interval matrix
multiplication composes the local derivatives in chronological order.

The `variation` matrix has two columns for lower and upper bounds.
Row `(i-1)*state_count+j` encloses the derivative of final component `i`
with respect to initial component `j`. `variational_verified=1` means
the bounds reach the requested time. With an inconclusive flow, any
returned derivative bounds apply only at `certified_time`. The interval
width can grow for large domains or long integrations.

[Variational program and worksheet](../examples/validated-dynamics/validated-variational-flow)
[Elementary field program and worksheet](../examples/validated-dynamics/validated-elementary-flows)

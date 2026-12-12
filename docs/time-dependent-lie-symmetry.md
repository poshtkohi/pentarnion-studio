# Exact time-dependent Lie point symmetry checks

Use `sympoly("verify_lie_symmetry",F,X,options(time=t,generator=Xi))`
to check a supplied local infinitesimal point generator for
`dx/dt=F(t,x)`. Declare the real clock t and the state column X.
Give one spatial generator component in Xi per state. Optional
`time_component=tau` is the scalar time direction and defaults to
zero. Optional `parameters` declares independent constant symbols.
The field and generator are exact rational functions in the declared
symbols. The kernel accepts one to five states and at most eight
symbols including time and parameters. Multivariate fraction
reduction requires the optional FLINT backend.

The total derivative on the system is
`D=partial_t + sum_j F_j*partial_(x_j)`. The point generator is
`tau*partial_t+sum_j Xi_j*partial_(x_j)`. The exact determining
residual for each equation is

```text
D(Xi_i) - F_i*D(tau) - tau*partial_t(F_i) - sum_j Xi_j*partial_(x_j)(F_i).
```

The kernel also computes the evolutionary characteristic
`P=Xi-tau*F`. It recomputes the determining residual as
`D(P) - Jacobian(F)*P` and requires exact agreement. The result
`value` contains the residual column and `characteristic` contains P.
Source restrictions, including canceled denominators, remain in the
reported domain. Domain feasibility and parameter exceptional sets
are separate questions.

An identically zero residual verifies the local infinitesimal
identity. A nontrivial generator with identically zero characteristic
is reported as `verified_tangent_generator`, because it moves along
the same trajectories. The all-zero generator has its own status.
When the exact residual is nonzero, it remains available for inspection
and may specialize to zero on particular subdomains. This checker
accepts a supplied generator. Autonomous commuting-field search and
construction of finite global symmetry transformations have separate
contracts.

[Program and worksheet](../examples/dynamics-and-bifurcations/time-dependent-lie-symmetry)

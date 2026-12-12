# Pentarnion ODE quick start

Integrate a scalar-rate decay in five Pentarnion coordinates. The exact solution has the same exponential factor in every coordinate, so the sampled result is easy to inspect.

```math
p'(t)=-0.2p(t),\qquad p(0)=1+i+j+k+\ell,
\qquad p(t)=e^{-0.2t}p(0).
```

## Run in Studio

Open [project.pprj](project.pprj), then run [main.p](main.p). Studio uses a backward differentiation formula (`bdf`) with the analytic Jacobian. The Command Window shows samples from $t=0$ to $t=1$ at intervals of $0.1$, followed by the execution time excluding native compilation.

Try changing the real `rate` parameter in the `odesolve` call and compare the decay of the coefficients.

[Ordinary Differential Equations examples](../README.md)

# Exact polynomial changes of Itô coordinates

Use `sympoly("ito_transform",a,X,options(diffusion=B,map=Phi))` for
the model `dX=a(X)dt+B(X)dW`, with independent standard Brownian
channels. Supply matching columns for `a` and the declared symbols
`X`, a diffusion matrix `B` with one row per state and one
column per channel, and a column of coordinate functions `Phi`.
Scalar input can express a single row or coordinate. Optional
`parameters` lists additional declared symbols that remain fixed
during differentiation.

For `Y=Phi(X)`, let `J` be the Jacobian of `Phi` and
`Q=B*B^T` the source covariance per unit time. The result contains:

- `drift` and `value` with the transformed drift. Component `i`
  equals `J(i,:)*a` plus the exact contracted Hessian term
  `sum(j,k,Q(j,k)*d²Phi(i)/dX(j)dX(k))/2`.
- `diffusion` with the factor `J*B`.
- `covariance` with `(J*B)*(J*B)^T`, verified coefficient by
  coefficient against the independently assembled `J*Q*J^T`.
- `ito_correction`, `jacobian`, and `source_covariance` for
  inspecting the transformation.

The exact polynomial inputs must be unconditional with rational
coefficients. The current limits are one to five state variables,
target coordinates, and noise channels, and eight total declared
symbols including parameters. Time dependence of the map is outside
this contract. Use the diffusion factor to encode correlation in the
state increments. The driving channels themselves remain independent.

All returned coefficients are functions of the original states. A
projection is allowed and invertibility is never assumed. The operation
does not construct an inverse chart, simulate paths, or infer a closed
SDE in the transformed coordinates.

[Program and worksheet](../examples/stochastic-equations/exact-ito-coordinate-transform)

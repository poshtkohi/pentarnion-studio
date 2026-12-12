# Metric-weighted Galerkin reduction with affine constraints

`galerkin_reduce(A,B,C,basis[,options])` projects a supplied real
continuous-time linear model with a constant forcing \(f\).
The full equations are \(x'=Ax+Bu+f\) and \(y=Cx\). The full state
dimension, input dimension and output dimension are each limited to 32.

Use `anchor` for the affine reference state \(x_*\), `forcing` for \(f\),
and `state_scales` for positive diagonal scales \(S\). The scales map the
dimensionless perturbation \(z\) to \(x=x_*+Sz\). Supply physically
consistent state scales and full coefficients if the state coordinates
have different units. The default anchors and forcing are zero, and
omitting scales assumes already compatible coordinates.

The supplied columns \(V\) of `basis` live in \(z\) coordinates. With
an SPD metric \(M\) in these coordinates, the reduced metric is
\(M_r=V^\mathsf{T}MV\), and the weighted dual basis is
\(P=M_r^{-1}V^\mathsf{T}M\). The default metric is the identity. The
returned `lift` is \(SV\), and `project` is \(PS^{-1}\). Apply it to
\(x-x_*\). The resulting model is \(q'=A_r q+B_r u+f_r\) and
\(y=C_r q+y_*\). Read `forcing` and `output_offset` for the affine terms.

To preserve an affine condition \(Gx=g\), supply `constraints=G`
and `constraint_values=g`. Studio checks that the independent rows
satisfy the constraint at the anchor, that the supplied basis is
tangent, and that the full vector field is compatible throughout the
constraint manifold. This uses the tangent nullspace of the
scaled constraint matrix and checks inputs and affine forcing.
The lifted approximation keeps the same prescribed values within
the stated numerical tolerance.

The solver independently checks the dual-basis identity and the
homogeneous quadratic energy identity. A full linear generator
dissipative in the supplied metric yields a dissipative homogeneous
reduced generator in the reduced metric. This workflow checks the
identity used in that implication. The `generator_residual`,
`input_residual` and `forcing_residual` measure relative metric leakage
out of the trial space. `closed_subspace=1` indicates numerical
closure at the chosen tolerance. Within a closed subspace, matching
initial conditions and inputs give the same lifted trajectories in
exact arithmetic. The report gives structural checks and
numerical residuals. General trajectory-error and stability bounds
depend on additional full-model assumptions.

All computations use binary64. `tolerance` defaults to \(10^{-10}\),
with a range from 64 binary64 epsilons to \(10^{-6}\).
Provide an independent basis with compatible physical units.
The reduction acts on real state coordinates and assigns no algebra
identity or product to the reduced coordinates.

[Program and worksheet](../examples/pdes-and-finite-elements/constrained-galerkin-reduction)

For broader structure-preserving projection methods, see
[Schein, Carlberg and Zahr](https://arxiv.org/abs/2011.13998).

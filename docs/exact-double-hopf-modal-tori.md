# Double-Hopf modal certificates and invariant tori

Use `sympoly("certify_double_hopf",F,X,options(parameters=[mu;nu]))`
with four real state equations and two independent parameters. In each
ordered coordinate pair \((x_j,y_j)\), Studio verifies the exact form
\[
 \dot x_j=x_j\Bigl(\alpha_j+\sum_k C_{jk}s_k\Bigr)-\omega_j^2 y_j,\qquad
 \dot y_j=y_j\Bigl(\alpha_j+\sum_k C_{jk}s_k\Bigr)+x_j,\qquad
 s_j=x_j^2+\omega_j^2 y_j^2.
\]
The affine map from the parameters to \((\alpha_1,\alpha_2)\) and the
constant modal matrix \(C\) must be invertible. Its diagonal elements
must be nonzero. Both squared frequencies are positive rational numbers
and the ratio of frequencies must be irrational. The last test uses
an exact rational square-root check.

The two columns of `value` give the double-Hopf point and the parameter
values for a positive-radius invariant torus. Supply exact
`radii_squared=[s_1;s_2]` or use the default \((1/16,1/16)\).
The solver finds its parameters from \(\alpha=-Cs\). The angular
velocities are constant and incommensurate, giving quasiperiodic motion
on the torus. `torus_radial_jacobian` gives
\(2\operatorname{diag}(s)C\), whose exact trace and determinant classify
normal attraction, repulsion or saddle behavior. The two columns of
`pure_mode_transition_parameters` give the corresponding one-mode
boundary points as the other squared radius tends to zero.

This operation verifies a supplied polynomial modal structure.
It does not perform general four-dimensional center-manifold reduction.

[Program and worksheet](../examples/dynamics-and-bifurcations/double-hopf-modal-tori)

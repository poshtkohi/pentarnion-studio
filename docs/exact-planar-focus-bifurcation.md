# Exact focus values for nonradial planar generalized Hopf points

Set `mode="focus"` in `sympoly("certify_generalized_hopf",F,X,options(...))`
to check a nonradial polynomial field in two centered real states.
Use `parameters=[mu;nu]` and a rational `parameter_point` column,
which defaults to the origin. The equilibrium must stay at the state
origin. The linear part must be \(\alpha(\mu,\nu)I+\omega J\), where
\(\alpha\) is affine and \(\omega\ne0\) is constant.

At a candidate \(\alpha=0\), the kernel constructs an exact formal
quadratic energy correction through homogeneous degree six. The
rotation homological equations remove all nonradial terms of the
energy derivative through that degree. An added gauge equation fixes
each even-degree radial component. The kernel verifies the exact
polynomial identities and returns the first and second focus values.
It differentiates the cubic and quartic equations along a tangent to
the Hopf line to check the unfolding determinant. Vanishing first focus,
nonzero second focus, and a nonsingular two-parameter unfolding certify
a local generalized Hopf point by the standard Bautin theorem.

The row `value` gives angular frequency, first focus value, second focus
value and unfolding determinant. This establishes the local branches.
For exact finite-radius cycle seeds and an explicit fold curve in the
original parameters, use the [radial method](certified-generalized-hopf.md).

[Program and worksheet](../examples/dynamics-and-bifurcations/planar-focus-bifurcation)

[Yu. A. Kuznetsov, Bautin bifurcation](https://var.scholarpedia.org/article/Bautin_bifurcation)

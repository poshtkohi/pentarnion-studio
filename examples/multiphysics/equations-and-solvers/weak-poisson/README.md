# Poisson equation in weak form

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [weak-poisson.p](weak-poisson.p).

A unit square has zero field on all four edges. Its source is chosen so that the exact solution is $u=\sin(\pi x)\sin(\pi y)$. Try changing the requested mesh sizes and follow the error in the right panel.

## From the equation to the script

After integration by parts, each test function $v$ that vanishes on the rim gives

$$
\int_{\Omega} \left( \nabla v \cdot \nabla u - 2\pi^2 v \sin(\pi x)\sin(\pi y) \right)\,d\Omega = 0.
$$

In `mpweak`, `value` multiplies the test function. The `dx` and `dy` expressions multiply its two derivatives. Thus `dx="u_x"` contributes the product of the two x derivatives. The negative sign in `value` places the source in the residual. The call to `mpessential` enforces zero on the rim.

## Read the figure

The left panel shows the numerical field on the finest mesh. The exact peak is one at the centre. The right panel compares three independently generated meshes. `mpverify` checks each solution against the same analytical expression. The script requires the L2 error to fall at each refinement. The horizontal axis gives the requested mesh size, which need not equal the longest edge in the generated mesh.

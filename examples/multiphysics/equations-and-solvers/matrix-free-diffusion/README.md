# Matrix-free nonlinear diffusion

Solve the same problem twice to see how a preconditioner affects the work of a Krylov solver. Both runs use Newton iteration with GMRES. The first needs only Jacobian actions. The second assembles a tangent for the algebraic multigrid (AMG) preconditioner.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [matrix-free-diffusion.p](matrix-free-diffusion.p).

## A known solution with insulated edges

On the unit square, set $w(x,y)=\cos(\pi x)\cos(\pi y)$ and solve

$$
-\Delta u + u + u^3 = (2\pi^2+1)w+w^3.
$$

Each edge has zero normal flux because the corresponding sine factor in the normal derivative of $w$ vanishes there. The exact solution is $u=w$. The reaction derivative $1+3u^2$ stays positive, so the tangent combines positive reaction and symmetric diffusion.

## Interpret the results

The left panel shows the field. The right panel follows the **outer** Newton residual of the preconditioned solve. The Command Window reports **inner** GMRES iterations accumulated over each solve. A lower inner count can help on larger grids, although it also costs time and memory to construct a multigrid hierarchy.

The script checks agreement between the two nodal solutions, the error against the cosine field and the directional tangent discrepancy. To study spatial convergence, reduce the mesh size from 0.12 to 0.08. Keep the forcing unchanged.

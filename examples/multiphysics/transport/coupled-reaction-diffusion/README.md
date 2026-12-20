# Coupled reaction and diffusion

Two dimensionless concentrations, u and v, diffuse through the same square film. The reaction converts u into v wherever u exceeds v. Both vertical edges hold u at 1 and v at 0. The horizontal edges carry zero normal flux. The largest concentration of v occurs halfway across the film.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [coupled-reaction-diffusion.p](coupled-reaction-diffusion.p). OpenCASCADE and Gmsh mesh a 1 m square with a model thickness of 1 m. The two panels show the fully coupled solution.

## Derive the reference profiles

Both diffusivities are 1 m²/s and the exchange rate constant is 1 per second. The sources are v − u and u − v per second. Adding the equations cancels the sources, so **u + v = 1** throughout the film.

Let w = u − v and use x in metres. Subtracting gives w″ = 2w with w(0) = w(1) = 1. Symmetry about x = 0.5 gives

```text
w(x) = cosh(√2 (x − 0.5)) / cosh(√2 / 2)
u(x) = (1 + w(x)) / 2
v(x) = (1 − w(x)) / 2
```

At the midpoint, u is approximately **0.896639** and v is **0.103361**. Integrating the source of v over the film gives √2 tanh(√2 / 2), approximately **0.861057 m³/s**. The source of u removes the same amount.

## Compare the two solvers

The fully coupled study updates both concentrations together. A segregated sweep updates u and then v, using the newest u. Both studies use the same mesh, initial fields and tolerances.

The script compares every nodal value with the analytical profiles and checks that the two solvers agree within 10⁻⁷. The profiles are curved, so the linear elements can agree with each other more closely than with the exact answer. Reduce the target edge length from 0.04 m to 0.02 m and compare the printed profile error and integrated transfer.

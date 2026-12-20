# Coaxial electromagnetic cavity

A coaxial resonator traps a standing wave between two conducting end plates. The script revolves a rectangular section through 270° so you can see the vacuum gap between the two cylindrical conductors.

![Cutaway sector of an annular resonator](preview.png)

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [electromagnetic-cavity.p](electromagnetic-cavity.p). The calculation uses OpenCASCADE, Gmsh, native callbacks and the volume finite element solver.

## Verify the transverse field

For a transverse electromagnetic (TEM) mode, the electric field has a radial dependence proportional to the inverse distance from the axis. The corresponding normalised transverse potential is

$$
u(r)=\frac{\log(b/r)}{\log(b/a)},\qquad r=\sqrt{x^2+y^2}.
$$

Here $a$ is the inner radius and $b$ is the outer radius. The potential is one at $a$ and zero at $b$. Within the annulus it satisfies Laplace’s equation.

The script gives `femsolve3` the analytic potential as Dirichlet data on every face of the sector. It evaluates the root mean square error by dividing the volume L² error by the square root of the mesh volume. Quadratic elements on the default mesh give approximately **0.00078**. The acceptance threshold is 0.002.

## Predict the first TEM resonance

The complete vacuum cavity has a voltage node at each shorted end. The first TEM mode has half a wavelength along the axis, giving $f=c/(2L)$. At an axial length of 28 mm this predicts **5.3534 GHz**. Change `cavity_length` to 35 mm and expect about 4.28 GHz.

This frequency comes from the analytic standing-wave condition. The finite element check concerns the scalar transverse potential. It leaves the vector Maxwell eigenproblem and conductor losses for a separate study.

[Geometry and Meshing guide](../../../docs/geometry-and-meshing.md)

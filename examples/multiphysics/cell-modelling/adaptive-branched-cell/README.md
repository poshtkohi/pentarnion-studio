# Tracer redistribution in a branched cell

Observe how an initially uneven tracer distribution relaxes in a sealed volume. A branched geometry tests refinement at narrow process junctions and along a steep concentration gradient.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [adaptive-branched-cell.p](adaptive-branched-cell.p) and choose **Run File**.

## Build the geometry

A sphere represents the cell body. Each process starts as a tapered cone. The helper rotates the cone into its target direction, translates its base and unites it with its parent. The resulting solid has an eastern bifurcation and a western extension.

The geometry is a scaled test case with lengths in model metres. The tracer starts with the smooth transition

$$
u(x,0)=1-0.7\tanh(2x).
$$

It diffuses with coefficient 0.8 m²/s. The outer surface is sealed.

## Track the same positions after refinement

The left panel shows the surface values at 1 s. Three probes in the cell body lie at $x=-0.8$, $0$ and $0.8$ m. The right panel follows the concentration at those physical positions. Probe interpolation remains meaningful when refinement changes the node numbering.

The script checks that the western concentration falls, the eastern concentration rises and the stored amount stays constant on the final mesh. The meshed volume must remain unchanged across refinements.

Related project · [Gated transfer into a nucleus](../adaptive-nuclear-transport/README.md)

# Refinement near a re-entrant corner

A square with one quadrant removed has an interior angle of 270°. The temperature gradient near the corner is harder to approximate than the mean temperature of the plate.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [l-shaped-domain.p](l-shaped-domain.p) and choose **Run File**.

## A corner singularity

A unit source acts over a cross-sectional area of 3 m² and a thickness of 1 m. The conductivity is unity. Every edge is held at zero temperature rise. For this geometry, the leading corner mode of the Dirichlet problem has the form

$$
r^{2/3}\sin(2\theta/3).
$$

Its gradient can grow like $r^{-1/3}$ as the distance $r$ to the corner tends to zero. This makes a pointwise maximum of the gradient a poor stopping criterion.

## Read the panels

The left panel displays the recovery indicator averaged to nodes for plotting. It helps locate regions where neighbouring element gradients disagree. It is an estimate for mesh selection.

The right panel follows the mean rise. For a constant source, the integrated solution is proportional to compliance. On these nested conforming meshes it increases towards its limit. The script also checks that the boundary removes 3 W.

Refinement stops when the mean changes by at most 1% and the relative change in the full field is at most 1.5%. Columns 6 and 7 of `spatial_history` contain those two changes between successive meshes. Neither change bounds the error in the corner gradient.

Related project · [Heat loss from a perforated plate](../adaptive-perforated-plate/README.md)

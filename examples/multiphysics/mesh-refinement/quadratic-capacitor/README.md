# Quadratic potential between charged plates

A uniform charge in a dielectric bends the potential profile. Use a quadratic solution on the same coarse mesh as the first level of the [linear capacitor study](../adaptive-capacitor/README.md).

Open [project.pprj](project.pprj), select [quadratic-capacitor.p](quadratic-capacitor.p) and choose **Run File**.

## Derive the potential

The plates are 4 mm apart and held at 10 V and 0 V. With $a=x/L$ and charge density $16\epsilon/L^2$, Poisson's equation gives

$$\phi=10(1-a)+8a(1-a).$$

The mean is $19/3$ V. The second term contributes 2 V halfway across the gap and vanishes at both plates.

## Check the outward displacement flux

The electric field points to the right with magnitude $(2+16a)/L$. For total volume charge $Q$, the flux out of the dielectric is $-Q/8$ on the left and $9Q/8$ on the right. Their sum recovers $Q$. These checks exercise the two opposite outward normals and the variation of the field within a tetrahedron.

## Read the figure

The first panel shows potential in the dielectric. The second subtracts the uncharged linear profile along the centreline. Probe positions use metres even though CAD coordinates are in millimetres. The script checks the potential at all degrees of freedom, along the slice and in the volume mean. It also compares the balance defect with the total charge.

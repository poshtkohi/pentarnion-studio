# Drag on a sphere inside a spherical boundary

Compute the force on a stationary sphere of radius 0.5 m in creeping flow. A concentric boundary at radius 3 m imposes a uniform upward velocity. Two symmetry planes reduce the calculation to one quarter.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [flow-around-sphere.p](flow-around-sphere.p) with **Run File**.

## Use the finite-shell solution

The outer boundary is only six sphere radii away. Comparing with unbounded Stokes drag alone would count a large confinement effect as discretisation error.

Write the stream function as $Ua^2 f(s)\sin^2\theta$ with radius ratio $s=r/a$ and $f(s)=As^2+Bs+C/s+Ds^4$. No slip gives $f(1)=f'(1)=0$. A uniform outer velocity gives $f(6)=18$ and $f'(6)=6$. Solving gives $B=-2799/2375$ and $D=-63/23750$. The drag is $-8\pi\mu UaB$, or $3732/2375$ times the unbounded value $6\pi\mu Ua$.

The script checks axial drag after multiplying by four. The equatorial profile uses the independently derived $f'(s)/s$. The right panel plots computed minus analytical velocity in mm/s so small differences remain visible. Decrease the local mesh size around the sphere to assess how surface traction converges.

# Shear between moving and fixed plates

Move the upper wall of a viscous layer at 0.5 m/s. The linear velocity at each open end reproduces the fully developed shear field. The bottom stays fixed.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [couette-flow.p](couette-flow.p) with **Run File**.

## Check the sign of wall friction

The viscosity is 2 Pa s and the gap is 1 m. The shear stress is $2(0.5/1)=1$ Pa. The moving wall spans 2 m with a 1 m thickness. Its horizontal force from the fluid should therefore be −2 N. The outlet carries 0.25 m³/s.

Try doubling viscosity while keeping all velocities unchanged. The profile should remain linear and the resisting force should double.

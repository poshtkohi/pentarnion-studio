# Recirculation beneath a moving lid

Compare a viscosity-dominated solution with the steady Navier–Stokes solution on the same mesh. The top moves to the right and the other three walls stay still.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [lid-driven-cavity.p](lid-driven-cavity.p) with **Run File**.

## Read the return flow

The lid speed is $16x^2(1-x)^2$ m/s on the unit square. This removes the velocity discontinuity at the two upper corners. Standard benchmark data for a constant-speed lid apply to a different boundary condition.

The peak lid speed and cavity width give a Reynolds number of 100. The negative part of the horizontal velocity profile shows the return flow. Inspect the change with inertia and repeat at half the mesh size before estimating the position of a vortex centre.

# A pressure pulse in a tube with an elastic roof

A pressure pulse reaches its peak at 10 ms and returns to zero at 20 ms. The flexible roof continues to move as the inlet pressure falls. Compare its deflection with the timing of the pulse.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [pulsatile-elastic-tube.p](pulsatile-elastic-tube.p).

## What moves

The liquid occupies a 20 mm × 10 mm × 6 mm rectangular tube. The elastic roof is 2 mm thick and clamped around its perimeter. The other tube walls remain rigid. The inlet traction corresponds to a pressure between 0 and 1 Pa. The outlet has zero prescribed traction.

Independent tetrahedral meshes meet at the same flat interface. Studio interpolates displacements from the structural mesh to the fluid trace. It applies the transpose of this interpolation to the integrated pressure and viscous loads. This pairing preserves the total force and virtual work transferred between the meshes.

## Read the results

- The first panel cuts the lumen at its midplane to show the interior fluid speed at peak inlet pressure.
- The second panel tracks vertical motion at the centre of the wet face. The script supplies its reference location in metres and plots its deflection in micrometres.
- The Command Window reports the force and work discrepancies. These check the transfer between components. They do not measure the time or spatial discretisation error.

The fluid uses backward Euler in moving coordinates and the solid uses average-acceleration Newmark. Aitken relaxation couples them within each time step. The example starts from rest and follows one pulse on a coarse mesh. To check time resolution, change the output grid from 9 to 17 points and use frame 9 for the peak at 10 ms.

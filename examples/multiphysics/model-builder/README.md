[Multiphysics Modelling](../README.md) / Model Builder

# Model Builder

Start with a heated plate. Edit a shape in the geometry view, build its mesh and compare fields in Results.

Open `project.pprj` in the chosen folder, select the script and choose **Run File**. Choose **Modelling → Open from Editor** to explore the geometry, mesh and results in Model Builder.

| Project | What to check |
| --- | --- |
| [Heat across a plate](builder-heated-plate/) | Change the end temperatures and check the mean against their average. |
| [Current through a frame with a variable opening](builder-window/) | Change a Boolean operand and predict the current through the remaining frame. |
| [Move and snap](builder-move/) | Move a sample to an alignment post and predict the change in centre temperature. |
| [Rotate a solid](builder-rotate/) | Relate the voltage span of a strip to its orientation in an electric field. |
| [Scale a solid](builder-scale/) | Scale a conducting pad and compare the predicted current with the computed flux. |
| [Local refinement around a cooling hole](builder-perforated-plate/) | Subtract a disk, inspect local mesh quality and probe a line outside the opening. |
| [Conduction through two materials](builder-layered-wall/) | Follow the temperature across a material interface. |
| [Thermal contact in a two-part assembly](builder-assembly/) | Identify two materials in Geometry, then probe their shared interface in Results. |
| [Heat loss through a spherical cap](builder-sphere/) | Vary the radius and compare CAD volume, mesh volume and heating power. |
| [Voltage drop in a 3D conductor](builder-conducting-block/) | Locate the electrodes on a three-dimensional mesh and check the voltage. |
| [Voltage and temperature in a strip](builder-joule-heating/) | Compare electric potential with the resulting temperature. |
| [Decay of a thermal mode](builder-transient-heat/) | Step through a decaying temperature mode and export an animation. |
| [Heat source sweep](builder-load-sweep/) | Relate maximum temperature to source strength over thirteen solves. |
| [Streamlines in a straight channel](builder-channel-flow/) | Check the parabolic flow rate and trace streamlines. |
| [Particle paths during channel startup](builder-pulse/) | Trace particles through a sequence of 21 velocity fields. |
| [Deflection of a clamped beam](builder-solid-beam/) | Compare the support reaction with the applied traction. |
| [Cross-sections through a heated block](builder-slice/) | Locate the 330 K isosurface and compare it with a plane cut. |
| [Edit a weak equation on a square](builder-weak-equation/) | Edit a residual and verify the integral of the computed solution. |

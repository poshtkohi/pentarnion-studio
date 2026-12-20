# Oscillating cylinder in a viscous fluid

Open [project.pprj](project.pprj) and choose **Run File** on [oscillating-cylinder.p](oscillating-cylinder.p).

A 0.12 m radius cylinder translates with amplitude 0.025 m inside a filled cavity. A quadratic moving mesh resolves the circular wall. The momentum equation uses fluid velocity relative to the mesh for advection. The outer walls remain fixed.

## Reading the panels

The arrows show physical velocity. A tracer starts at (0.73, 0.5) m and follows that velocity for one period. Its horizontal shift generally differs from the motion of the nearest mesh node. The area should stay constant through the translation.

## Optional movie

Set `export_mp4=true` to create or replace `oscillating-cylinder.mp4` in the working folder on a build with an H.264 encoder. Frames share one speed scale. The standard run writes no movie.

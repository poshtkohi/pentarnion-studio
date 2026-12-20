# Move and snap

A sample sits in an oven where the temperature rises by 10 K for every metre along the x axis. The small post marks an alignment position. Its left face lies at x = 1 m. The solver meshes only the larger sample.

## Align the sample with the post

1. Open [project.pprj](project.pprj), select [builder-move.p](builder-move.p) and choose **Modelling → Open from Editor**. Choose **Run Checks** to read the starting temperature in **Study log**.
2. Return to **Geometry**, select `sample` and choose **Move**. Set **Snap** to **Grid** with a spacing of 0.25 m. Drag the red X arrow two metres in the positive direction. The sample centre moves from x = −1 m to x = 1 m.
3. Choose **Undo**. Try the same move with **Vertex** snapping. Drag the X arrow towards a corner on the left face of `post`. The axis constraint keeps the sample's y and z coordinates fixed.
4. Choose **Build Mesh**. The reference post disappears from **Mesh** because only `sample` is passed to `cadmesh`. Choose **Run Checks** again and inspect the solved field in **Results**.

## Check the temperature

The boundary temperature is 300 + 10x kelvin, with x in metres. The solid is homogeneous and has no internal heating, so the same linear profile solves the steady heat equation throughout it. Each run computes a new equilibrium at the chosen position.

| Centre (m) | Temperature at the centre |
| --- | --- |
| (−1, 0, 0.5) | 290 K |
| (1, 0, 0.5) | 310 K |

The script obtains the new centre from `sample.bounds`, probes it with `mpprobe` and checks the entire field with `mpverify`. Moving along Y or Z alone leaves the centre temperature unchanged.

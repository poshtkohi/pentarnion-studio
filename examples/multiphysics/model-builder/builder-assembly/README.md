# Thermal contact in a two-part assembly

Two blocks meet at z = 1 m. Their outer ends are held at 360 K and 300 K. The vertical walls are insulated. Heat crosses the shared face without any temperature jump.

## Inspect the materials

1. Open [project.pprj](project.pprj), select [builder-assembly.p](builder-assembly.p) and choose **Modelling → Open from Editor**.
2. In **Geometry**, click the lower and upper blocks of `stack` in turn. Both belong to the same fragment operation. The `base` selection covers the lower part, which uses `ceramic`. The `cap` selection covers the upper part, which uses `glass`. The assigned conductivities are illustrative.
3. Choose **Build Mesh**. The `cadfragment` step keeps the interface between the two blocks. Both parts use the same mesh on the shared face.
4. Choose **Solve**. In **Results**, probe near the centre of the joint at (0.75, 0.5, 1) m. The lower block has the smaller conductivity, so its temperature falls faster with height.

## Change one material

Choose **Run Checks** to obtain the temperature at the exact centre of the joint. Change `k_cap` from `4` to `2`, choose **Apply** and repeat the check.

| Upper conductivity | Vertical heat flux | Joint temperature |
| --- | --- | --- |
| 4 W/(m K) | 80 W/m² | 320 K |
| 2 W/(m K) | 60 W/m² | 330 K |

Each block is one metre thick. The thermal resistance per unit area is the sum of the two thicknesses divided by their respective conductivities. Divide the 60 K temperature difference by this resistance to recover the flux. With equal conductivities, both layers share the temperature drop equally.

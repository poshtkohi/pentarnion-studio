# Perfusion around a branched cell

A fixed branched obstacle absorbs tracer from a three-dimensional flow. This scaled example tests conservative surface transfer. Its geometric dimensions and material parameters are illustrative.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [perfusion-around-branched-cell.p](perfusion-around-branched-cell.p) with **Run File**.

## Close the tracer budget

A no-slip condition stops fluid at the surface. A Robin law removes tracer at a rate proportional to its local concentration. Subtract the outlet and integrated surface uptake from the inlet rate. The remainder should be close to zero. The fraction absorbed is the surface rate divided by the incoming rate. Expect about one quarter on the supplied grid. This fraction depends on the surface area and near-wall resolution.

A plane at z = 0.12 m cuts the fluid around the obstacle. The gap in the coloured section is the excluded solid. The line probe runs at y = −0.6 m in the surrounding fluid. Refine the mesh to test sensitivity of the uptake fraction to the faceted surface.

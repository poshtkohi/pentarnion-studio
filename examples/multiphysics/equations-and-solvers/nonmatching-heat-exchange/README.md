# Heat exchange between nonmatching meshes

Open [project.pprj](project.pprj) in Pentarnion Studio and run [nonmatching-heat-exchange.p](nonmatching-heat-exchange.p).

Each layer stores heat on its own triangular mesh. A warm layer starts with a horizontal temperature gradient and a mean temperature of 340 K. The other layer starts at 290 K. Both outer boundaries are insulated. The first panel shows the remaining gradient in the upper layer after one second. The mean temperatures in the second panel approach 315 K.

## How the transfer works

The two meshes cover the same unit square. The default depth is one metre. At each receiving node the solver integrates the source temperature against the receiving basis function over intersecting triangles and divides by the corresponding lumped mass. This projection preserves constants and the integrated field. Its transpose distributes the opposite integrated heat load over the sending mesh.

## Check the heat budget

The volumetric heat capacity is 1 J/(m³ K) and the exchange coefficient is 2 W/(m³ K). The volumes are each 1 m³, so the integrated temperatures are numerically equal to their means. The combined heat content, referenced to 0 K, remains 630 J. The initial power flowing into the lower layer is 100 W.

The mean gap satisfies a decay law with rate 4 per second. The script checks the discrete backward Euler prediction `50 / 1.2^20` at one second. Change either mesh size and rerun to see how the spatial temperature profile changes while the energy check still holds. A time-step change requires updating the discrete prediction too.

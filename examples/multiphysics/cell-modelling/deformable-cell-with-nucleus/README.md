# Deformation of a branched cell with a nucleus

What changes when the centre of a branched solid is stiffer than its surroundings? A round body, two opposing extensions and a free side process enclose a bonded spherical inclusion. This scaled benchmark illustrates mechanics and does not predict the behaviour of a specific cell.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [deformable-cell-with-nucleus.p](deformable-cell-with-nucleus.p) with **Run File**.

## Compare equal loads

Both runs use the same tetrahedra and the same traction on the right tip. One assigns 1 kPa throughout. The other raises the nuclear modulus to 5 kPa. The left panel clips the volume at the central plane to reveal the interior. The right panel probes the original horizontal axis.

With the same applied force, the stiffer material should store less total strain energy. The script also checks the reaction against the load integrated over the meshed tip. Avoid using the ideal circular area as an exact test on a faceted mesh.

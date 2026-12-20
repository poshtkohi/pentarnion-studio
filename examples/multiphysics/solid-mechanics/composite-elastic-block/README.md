# Load sharing in a composite elastic block

The same axial force stretches two bonded cubes. A shared mesh on the joint enforces displacement continuity, while the strain changes abruptly.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [composite-elastic-block.p](composite-elastic-block.p) with **Run File**.

## Read the strain jump

The left cube has modulus 1 GPa and the right cube 4 GPa. Both Poisson ratios are zero. Under 1 MPa of tension the strains are 0.001 and 0.00025. Look for a kink at 1 m in the displacement profile. The joint moves 1 mm and the loaded face moves 1.25 mm.

The figure cuts through the original structure at $z=0.5$ m. The model checks displacement along the centreline, stress throughout the block and stored energy. Half the final load times the extension gives $10^6\times0.00125/2=625$ J.

The second curve shows the extension if the entire bar used the softer material. It agrees with the bonded bar up to the joint, then continues with the original slope.

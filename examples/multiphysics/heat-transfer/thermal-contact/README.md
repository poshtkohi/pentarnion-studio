# Temperature jump across a thermal contact

Two 1 mm cubes touch at a face with a conductance of 4,000 W/(m²·K). The outer ends are held at 350 K and 290 K. The other faces are insulated.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [thermal-contact.p](thermal-contact.p). OpenCASCADE partitions the block and Gmsh generates tetrahedra sharing the internal face.

## Read the two temperatures

The total resistance per unit area is 0.001/2 + 1/4000 + 0.001/4 = 0.001 m²·K/W. The 60 K difference gives a flux of **60,000 W/m²** and a heat rate of **0.06 W**. The left cube drops 30 K, the contact drops 15 K and the right cube drops 15 K.

The solver assigns two temperatures to each contact coordinate. Use the connectivity in `sol.cells` to tell which side owns a value. The script checks each tetrahedron against its own linear profile and prints the two interface temperatures, **320 K** and **305 K**. It also checks the three components of flux and the power supplied at the hot end.

Compare with the [perfectly bonded slab](../multilayer-slab/README.md), whose interface is at 310 K throughout.

# Heat flow through a two-layer slab

The two layers have conductivities of 2 and 4 W/(m·K). A 60 K temperature drop drives heat from left to right. The top and bottom edges are insulated. Each layer is 1 mm long and the cross-section is 1 mm², including the specified thickness.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [multilayer-slab.p](multilayer-slab.p). The example uses OpenCASCADE and Gmsh. The selection boxes use millimetres. The solution coordinates use metres.

## Check the temperature profile

The series resistance per unit area is 0.001/2 + 0.001/4 = 0.00075 m²·K/W. Dividing 60 K by that resistance gives **80,000 W/m²**. The first layer drops 40 K and the second drops 20 K, so both meet at **310 K**. Summing the nodal heat supplies in `sol.reactions` along the hot edge gives **0.08 W**.

The script checks every nodal temperature and both flux components in every triangle. Try halving the thickness. The temperature and flux stay the same, and the hot edge supplies 0.04 W. Adjust the volume and heat-rate checks when making this change.

Compare this profile with [finite thermal contact](../thermal-contact/README.md).

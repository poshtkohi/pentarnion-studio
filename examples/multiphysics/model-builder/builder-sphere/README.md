# Heat loss through a spherical cap

How much heat leaves a solid sphere when only its upper cap is cooled? The material generates 60 W/m³ throughout the volume. A cold cap at 300 K removes the heat. The rest of the surface is insulated.

## Change the radius

1. Open [project.pprj](project.pprj), select [builder-sphere.p](builder-sphere.p) and choose **Modelling → Open from Editor**.
2. In **Geometry**, select the sphere to find `ball` in the tree. Its radius comes from the parameter `radius`. Select that parameter, change the expression from `1` to `0.75` and choose **Apply**.
3. Choose **Build Mesh**. Inspect the surface triangles in **Mesh**. Their size limit stays at 0.20 m, so the smaller sphere has fewer elements across its diameter.
4. Choose **Solve**. In **Results**, take a section through the centre of the sphere in a plane containing the vertical axis. The cold cap lies at the top. A probe nearer the south pole should be hotter than one at the centre.

## Check the heat balance

Choose **Run Checks** and read **Study log**. Reducing the radius from 1 m to 0.75 m reduces the CAD volume from about 4.189 m³ to 1.767 m³. The volume scales with the cube of the radius.

The solver uses straight tetrahedra. Their volume is slightly smaller than the volume of the ideal sphere. Multiply the **mesh** volume by 60 W/m³ to obtain the generated power. The sum of the outward reactions on the cap should match it within 0.000001 W. The cap selection includes only boundary triangles with all vertices at or above half the radius.

Use **Run File** in the editor to see the scripted exterior temperature plot.

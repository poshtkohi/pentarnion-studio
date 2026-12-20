# Conduction through a tapered heat sink

How much hotter does a powered base become when six fins carry heat to a cold plate? This example uses a single extruded profile to keep the fin roots in direct thermal contact with the base.

![Tapered fins rising from a common base](preview.png)

Open [project.pprj](project.pprj) and choose **Run File** on [heat-sink.p](heat-sink.p). The project uses OpenCASCADE, Gmsh, the native compiler and `femsolve3`.

## From profile to temperature

1. Walk around the base and trapezoidal fins in one loop. Rotate the planar face upright and extrude it through 20 mm.
2. Check the CAD and tetrahedral volumes against the cross-sectional area times the extrusion depth. Both should give **4,680 mm³**.
3. Use the z bounds from `cadgroups` to identify the underside and all six tips. This keeps the boundary selection independent of the face numbers.
4. Solve the steady conduction equation with conductivity 0.20 W/(mm K). A uniform 25 W enters the underside. The tips share a fixed reference temperature and the remaining surfaces are insulated.

The plot shows the boundary of the tetrahedral mesh. The Command Window reports the highest nodal temperature rise, approximately **7.02 K** on the default mesh. The cold plate is idealised. Airflow, convection and contact resistance are outside this model.

## Try one change

Set `fin_count=5` and keep the power and overall width fixed. The peak rise increases to about **8.35 K**. Refine `h` to study sensitivity to element size and check the tetrahedron count against the solver limit in the [meshing guide](../../../docs/geometry-and-meshing.md).

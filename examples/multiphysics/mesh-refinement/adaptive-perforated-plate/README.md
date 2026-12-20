# Heat loss from a perforated plate

Where does the hottest point lie in a plate cooled through its outer edges and an off-centre bore? Use heat-flux jumps to concentrate new triangles around poorly resolved parts of the temperature field.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [adaptive-perforated-plate.p](adaptive-perforated-plate.p) and choose **Run File**.

## Read the heat balance

The plate is 1 m square and 20 mm thick. Both boundaries stay at 300 K. A volumetric source of 1,000 W/m³ heats material with conductivity 5 W/(m·K). For the actual meshed area $A_h$, the sinks must remove

$$
P_h = 1000 \times 0.02 \times A_h.
$$

The script checks the sum of the boundary reactions against this independent value. The numerical maximum should exceed 300 K.

## Compare meshes

The left panel shows the last temperature field. The right panel plots the maximum nodal temperature against the total element count. Inspect `sol.spatial_status` before accepting the last value. The four permitted refinements are a work limit.

The bore is a polygon in the initial mesh. Edge subdivision preserves its area. To measure the effect of the circular approximation, repeat the study with a smaller initial size in `cadmesh`.

Related project · [Refinement near a re-entrant corner](../l-shaped-domain/README.md)

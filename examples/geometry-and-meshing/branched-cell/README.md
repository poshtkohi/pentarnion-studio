# A branched cell with a nucleus

Four primary processes extend from a spherical cell body. Two of them fork. The cutaway reveals a spherical nucleus at the centre. The tetrahedral mesh retains the entire cell, including the cytoplasm above the visible opening.

![Soma cutaway exposing a nucleus between four tapered processes](preview.png)

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [branched-cell.p](branched-cell.p). The project requires OpenCASCADE and Gmsh. Coordinates and radii are in micrometres.

## Follow the construction

1. `branch_segment` rotates a tapered cone onto the line joining two points. Each daughter starts inside its parent. The overlaps let `cadunion` join all eight segments to the soma in one connected solid.
2. `cadfragment(cell_body,nucleus)` divides that solid into cytoplasm and nucleus. Their common surface belongs to both regions. Adding the two volumes recovers the volume of the original cell.
3. `cadmesh(model,h)` fills both regions with tetrahedra. Inspect `domains` for the two region IDs and their bounds, then `shared` for the nuclear surface. The test requires one interface group and a positive minimum element quality.
4. A separate cylindrical cut opens a window in `view_body`. To see the intact mesh instead, enter `figure(2); clf(); cadplot(grid);` in the Command Window after running the script.

## Check the numbers

| Quantity | Typical result with `h = 0.60` |
| --- | ---: |
| Total CAD volume | 624.80 µm³ |
| Nuclear volume at radius 2.3 µm | 50.97 µm³ |
| Cytoplasmic volume | 573.83 µm³ |
| Tetrahedra | 13,605 |
| Triangles on the nuclear interface | 468 |
| Relative volume error | 1.49% |

Mesh counts depend on the mesher. The script checks the analytic nuclear volume and surface area, and accepts a volume discrepancy below 4% between the faceted mesh and the curved model.

## Try a smaller nucleus

Change `nucleus_radius` to `2.0`. Expect a volume of about **33.51 µm³** for the nucleus and the same total cell volume. Decrease `h` to refine the mesh and compare the volume error. Check `grid.cell_count` before using `femsolve3`, which accepts up to 16,384 tetrahedra.

This synthetic geometry illustrates compartment boundaries. A transport model would also need material properties and equations for exchange across the interface.

[All geometry projects](../) · [Geometry and Meshing guide](../../../docs/geometry-and-meshing.md)

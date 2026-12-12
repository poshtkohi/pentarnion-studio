# Convert 3D volume cells to conforming tetrahedra

`tetrahedralize_volume(vertices,cells)` converts straight-sided convex
pyramids, triangular prisms or hexahedra to tetrahedra without adding
vertices. Use an `N x 3` real coordinate matrix and one-based cell
connectivity. Each call uses a single input cell type.

- Pyramid rows have four base vertices in cyclic order followed by the apex.
- Prism rows have one cyclic triangle followed by the three corresponding
  vertices of the opposite triangle.
- Hexahedron rows have one cyclic quadrilateral followed by the four
  corresponding vertices of the opposite quadrilateral.

Studio interprets the supplied binary64 coordinates as exact dyadic
values for its orientation and volume checks. It verifies planar
strictly convex faces, strictly supporting face planes, positive
tetrahedron volumes and opposite sides on shared faces. Each face uses
the same smallest global vertex as its fan root. Neighboring cells with
a matching quadrilateral face therefore choose the same diagonal, even
with different local corner order.

The output retains `vertices` and returns `tetrahedra`, a column
`parent_cells` mapping each new tetrahedron to its source row, and numeric
`cell_volume` previews obtained from exact sums. Pass the returned
vertices and tetrahedra to the ordinary or certified volume FEM solver.
The conversion creates tetrahedral elements. It assumes a conforming
nonoverlapping input partition with matching full faces. It checks the
topology of declared shared faces and performs no general intersection
search for disconnected cells or hanging interfaces.

[Program and worksheet](../examples/pdes-and-finite-elements/convex-volume-cells)

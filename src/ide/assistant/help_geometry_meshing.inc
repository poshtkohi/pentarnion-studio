 {"PENTA-geometry-and-meshing","Geometry and Meshing","Toolboxes · Geometry and Meshing",QStringLiteral(R"HELP(
A CAD model describes the boundary of a part, including curved surfaces and holes. A mesh divides the model into small cells on which a solver can approximate a field. Keep the shape when you change the mesh size, and keep the mesh when you change the load.

| Task | Start here |
| --- | --- |
| [Build Planar Profiles and Solids](penta-help://topic/PENTA-cad-primitives) | Choose the dimensions and inspect area, volume and bounds |
| [Combine and Transform Shapes](penta-help://topic/PENTA-cad-operations) | Cut holes, partition materials, move a part and finish edges |
| [Extrude, Revolve, Loft and Sweep](penta-help://topic/PENTA-cad-profiles) | Turn a cross-section into a three-dimensional body |
| [Generate and Inspect Meshes](penta-help://topic/PENTA-cad-meshing) | Choose cell types, refine locally and interpret quality |
| [Assign Groups and Solve a Field](penta-help://topic/PENTA-cad-fem) | Inspect interfaces and pass tagged cells to a finite element solver |
| [Exchange CAD and Mesh Files](penta-help://topic/PENTA-cad-exchange) | Read STEP, IGES and BREP geometry and export VTK cells |
| [Model Cells and Branching Vessels](penta-help://topic/PENTA-cad-cells) | Partition compartments, reconstruct branches and label ports |
| [Design Mechanical Parts](penta-help://topic/PENTA-cad-design) | Choose a gear, blade, heat sink or coil and refine small features |
| [Check Physical Models](penta-help://topic/PENTA-cad-applications) | Compare channel volumes, potentials, porosity and thermal resistance |

## Run an example

Open the project's `project.pprj` under `examples/geometry-and-meshing`, select its `.p` file and choose **Run File**. Start with the supplied dimensions. Record the cell count, minimum quality and volume before adjusting a parameter. Choose [Model Cells and Branching Vessels](penta-help://topic/PENTA-cad-cells) to see inside a compartment without cutting the mesh used for calculation.

Check **Help > About Pentarnion Studio > Libraries** for OpenCASCADE and Gmsh. Inspect **Native Modules** for the status of the geometry and meshing components. A finite element example also needs the corresponding solver. Start with a coarse mesh and refine individual features to stay within the [solver limits](penta-help://topic/PENTA-cad-fem).

## A plate with a hole

```p
record blank=cadrectangle(0,0,2,1);
record hole=caddisk(1,0.5,0.2);
record plate=caddifference(blank,hole);
record grid=cadmesh(plate,0.12);
display("CAD area, mesh area",plate.area,grid.measure);
cadplot(grid);
```

The model has area 2 minus the area of a disk of radius 0.2, about 1.87434. Straight triangle edges approximate the circular hole. Reduce the target size from 0.12 to 0.06 and check how close the printed areas become.

Studio models shapes with OpenCASCADE. Generating meshes requires the Gmsh executable. Start with the [perforated plate project](examples/geometry-and-meshing/perforated-plate/perforated-plate.p) or read the [Geometry and Meshing guide](docs/geometry-and-meshing.md).
)HELP")},
 {"PENTA-cad-primitives","Build Planar Profiles and Solids","Toolboxes · Geometry and Meshing · Build Planar Profiles and Solids",QStringLiteral(R"HELP(
## Choose a starting shape

Use one consistent length unit throughout a model. A side of 2 and a mesh size of 0.1 correspond to roughly twenty edges across that side. If the dimensions are in millimetres, area is in square millimetres and volume is in cubic millimetres.

| Constructor | Geometry |
| --- | --- |
| [cadrectangle](penta-help://topic/PENTA-command-cadrectangle) | Lower-left corner x, y followed by width and height |
| [caddisk](penta-help://topic/PENTA-command-caddisk) | Centre x, y and radius |
| [cadellipse](penta-help://topic/PENTA-command-cadellipse) | Centre x, y and the two semi-axis lengths |
| [cadpolygon](penta-help://topic/PENTA-command-cadpolygon) | Matrix of XY vertices in boundary order |
| [cadbox](penta-help://topic/PENTA-command-cadbox) | Corner x, y, z followed by lengths along x, y and z |
| [cadsphere](penta-help://topic/PENTA-command-cadsphere) | Centre x, y, z and radius |
| [cadcylinder](penta-help://topic/PENTA-command-cadcylinder) | Base centre x, y, z, radius and height along z |
| [cadcone](penta-help://topic/PENTA-command-cadcone) | Base centre x, y, z, bottom and top radii, then height along z |
| [cadtorus](penta-help://topic/PENTA-command-cadtorus) | Centre x, y, z, ring radius and smaller tube radius |

## Inspect the model before meshing

```p
record panel=cadpolygon([0,0;2,0;2,1;1,1;1,2;0,2]);
assert(abs(panel.area-3)<1e-8);
record block=cadbox(0,0,0,2,3,4);
assert(abs(block.volume-24)<1e-8);
display(block.faces,block.edges,block.vertices);
display(block.bounds);
```

The L-shaped panel covers three unit squares. Supply each corner once. OpenCASCADE closes the final segment. A box has six faces, twelve edges and eight vertices. The bounds list minimum x, y, z followed by maximum x, y, z.

The shape record reports `dimension`, `vertices`, `edges`, `faces`, `solids`, `length`, `area`, `volume` and `bounds`. `length` sums the lengths of unique edges, including seams. `area` counts shared faces once. In a shape, `vertices` counts topological vertices. In the [mesh record](penta-help://topic/PENTA-cad-meshing), `vertices` holds node coordinates.
)HELP")},
 {"PENTA-cad-operations","Combine and Transform Shapes","Toolboxes · Geometry and Meshing · Combine and Transform Shapes",QStringLiteral(R"HELP(
## Choose a Boolean operation

An overlap can represent material to add, material to remove, or a separate region. Use two coplanar profiles or two solids. Start with dimensions comfortably larger than the CAD tolerance.

| Operation | What remains |
| --- | --- |
| [cadunion](penta-help://topic/PENTA-command-cadunion) | Both shapes, with their overlap counted once |
| [cadintersect](penta-help://topic/PENTA-command-cadintersect) | The area or volume they share |
| [caddifference](penta-help://topic/PENTA-command-caddifference) | The first shape with the second removed |
| [cadfragment](penta-help://topic/PENTA-command-cadfragment) | Separate regions that meet along shared interfaces |

```p
record block=cadbox(0,0,0,2,1,1);
record cutter=cadcylinder(1,0.5,-0.1,0.2,1.2);
record drilled=caddifference(block,cutter);
assert(abs(drilled.volume-(2-0.04*acos(-1)))<1e-8);
cadplot(drilled,0.12);
```

The cutter reaches beyond both end faces. Its length inside the box is exactly one, so the removed volume equals the area of its cross-section. Reversing the arguments would keep the two ends of the cutter. A tangent contact alone cannot produce a shared volume.

## Place and finish the part

[Translate](penta-help://topic/PENTA-command-cadtranslate) by three displacements. [Rotate](penta-help://topic/PENTA-command-cadrotate) around an axis given by a point and direction, using radians. [Mirror](penta-help://topic/PENTA-command-cadmirror) across a plane given by a point and normal. [Scale](penta-help://topic/PENTA-command-cadscale) uniformly about the origin.

```p
record blank=cadbox(0,0,0,2,1,1);
record rounded=cadfillet(blank,0.1);
record bevelled=cadchamfer(blank,0.1);
record larger=cadscale(rounded,2);
assert(abs(larger.volume-8*rounded.volume)<1e-7);
display(rounded.volume,bevelled.volume);
```

A [fillet](penta-help://topic/PENTA-command-cadfillet) rounds eligible edges. A [chamfer](penta-help://topic/PENTA-command-cadchamfer) cuts a straight bevel. Reduce the radius or distance if adjacent modifications overlap. Inspect the mesh around small features before applying loads.

[Open the drilled-solid example](examples/geometry-and-meshing/solid-operations/solid-operations.p).
)HELP")},
 {"PENTA-cad-profiles","Extrude, Revolve, Loft and Sweep","Toolboxes · Geometry and Meshing · Extrude, Revolve, Loft and Sweep",QStringLiteral(R"HELP(
## Generate a solid from a cross-section

An [extrusion](penta-help://topic/PENTA-command-cadextrude) moves the entire profile by a vector. Its volume equals the profile area times the displacement perpendicular to the plane.

```p
record panel=cadrectangle(0,0,2,1);
record slab=cadextrude(panel,0,0,0.25);
assert(abs(slab.volume-0.5)<1e-8);
```

A [revolution](penta-help://topic/PENTA-command-cadrevolve) rotates a profile around a line. In this example the profile starts one unit from the y axis and ends two units from it. The line passes through the origin with direction [0,1,0]. A rotation by pi radians creates half a sleeve.

```p
record profile=cadrectangle(1,0,1,1);
record sleeve=cadrevolve(profile,0,0,0,0,1,0,acos(-1));
assert(abs(sleeve.volume-1.5*acos(-1))<1e-7);
cadplot(sleeve,0.2);
```

## Vary the section or the path

A [loft](penta-help://topic/PENTA-command-cadloft) joins two separated sections. A [sweep](penta-help://topic/PENTA-command-cadsweep) carries a section along ordered XYZ path points.

```p
record start_section=caddisk(0,0,1);
record end_section=cadtranslate(caddisk(0,0,0.5),0,0,2);
record transition=cadloft(start_section,end_section);
record rod=cadsweep(start_section,[0,0,0;0,0,2]);
assert(transition.volume<rod.volume);
```

Begin with simple sections. For a sweep, place the starting point on the profile and align the section normal with the first segment. Avoid paths that double back or self-intersect. For a through-hole in a slab, cut a disk from the flat profile and extrude the result.

[Compare four profile operations](examples/geometry-and-meshing/profile-modelling/profile-modelling.p).
)HELP")},
 {"PENTA-cad-meshing","Generate and Inspect Meshes","Toolboxes · Geometry and Meshing · Generate and Inspect Meshes",QStringLiteral(R"HELP(
## Choose cells for the problem

[cadmesh](penta-help://topic/PENTA-command-cadmesh) takes a shape, a positive target edge length and an optional settings record. The default mode infers the domain from the shape. Specify the intended mode when exchanging data between tools.

| Mode | Coordinates per node | Cells | Meaning of measure |
| --- | --- | --- | --- |
| `"planar"` | x, y | Triangles | Planar area |
| `"surface"` | x, y, z | Triangles | Surface area |
| `"volume"` | x, y, z | Tetrahedra | Volume |

```p
record block=cadbox(0,0,0,2,1,1);
record skin=cadmesh(block,0.25,options(mode="surface"));
record filled=cadmesh(block,0.3,options(mode="volume",
    refine_box=[0,0,0,0.5,1,1,0.15],optimize=1));
assert(abs(skin.measure-10)<1e-8);
assert(abs(filled.measure-2)<1e-8);
display(filled.node_count,filled.cell_count,filled.min_quality);
cadplot(filled);
```

Both meshes show the exterior when plotted. The second mesh contains tetrahedra. The first three entries in `refine_box` are the lower corner, the next three are the upper corner and the last is the smaller target size. Here the mesh is finer near x = 0. Sizes are targets. Curvature, short edges and neighbouring cells also affect spacing.

## Read the result

- Each row of `vertices` holds a node. Each row of `cells` contains three or four one-based node indices.
- `dimension` is the cell dimension. Both triangle modes have dimension two. Check `size(grid.vertices,2)` to distinguish XY from XYZ coordinates.
- `geometry_order=2` in `cadmesh` requests a quadratic map. Use it to resolve a curved wall. See [Curved Walls and Interfaces](penta-help://topic/PENTA-mp-curved) for a volume comparison and guidance on selecting the field order separately.
- `quality` contains one shape score per cell. A regular tetrahedron or equilateral triangle scores one. Small values flag slender or flattened cells. Check `min_quality` and compare solutions after refinement.
- `boundary`, `interfaces` and `regions` describe [mesh groups](penta-help://topic/PENTA-cad-fem). Surface mode supplies triangle regions with empty boundary and interface tables.

Use [cadplot](penta-help://topic/PENTA-command-cadplot) with an existing mesh to reuse its exact cells. The two-argument form takes a shape and display size. Start coarse on a new part. If meshing fails, check for tiny gaps and features before requesting a smaller size.
)HELP")},
 {"PENTA-cad-fem","Assign Groups and Solve a Field","Toolboxes · Geometry and Meshing · Assign Groups and Solve a Field",QStringLiteral(R"HELP(
## Identify the region and its boundary

The `regions` column assigns each cell to a geometric entity. Each `boundary` or `interfaces` row lists the nodes of a facet followed by a group ID. Exterior facets carry boundary conditions. Internal facets separate adjacent domains. Use [cadgroups](penta-help://topic/PENTA-command-cadgroups) to locate each group.

```p
record outer_part=cadbox(0,0,0,1,1,1);
record insert_part=cadbox(0.25,0.25,0.25,0.5,0.5,0.5);
record model=cadfragment(outer_part,insert_part);
record grid=cadmesh(model,0.2);
matrix domains=cadgroups(grid,"region");
assert(size(domains,1)==2 && grid.interface_count>0);
display(domains,cadgroups(grid,"interface"));
```

Each row contains a tag, an element count and the minimum and maximum XYZ coordinates. Planar z values are zero. Use `cadgroups(grid,"boundary")` for exterior groups. The options `region_map` and `boundary_map` accept rows of the form [old ID, new ID]. Inspect the groups after editing CAD topology. Entity IDs can change when a face splits.

## Solve a volume problem

Choose a known field u = x² + y² + z². Its negative Laplacian is −6. Pass the exterior triangles and group IDs in the boundary option, and prescribe the exact field at the boundary.

```p
native function real load_term(real x,real y,real z) {
    return -6.0;
}
native function real reference_field(real x,real y,real z) {
    return x*x+y*y+z*z;
}
record grid=cadmesh(cadbox(0,0,0,1,1,1),0.3);
record result=femsolve3(grid.vertices,grid.cells,@load_term,
    options(boundary=grid.boundary,order=2,
            dirichlet=@reference_field,exact=@reference_field));
assert(result.converged==1 && result.l2_error<1e-7);
```

Quadratic elements can represent this field exactly on straight tetrahedra. The small residual error comes from numerical assembly and solution. The [volume FEM example](examples/geometry-and-meshing/volume-fem/volume-fem.p) uses a prism. For XY triangles, wrap the arrays with `trimesh(grid.vertices,grid.cells,options(boundary_tags=grid.boundary))` before calling `femsolve`.

To assign materials to named regions or [couple electrical and heat fields](penta-help://topic/PENTA-mp-joule), start with [Multiphysics Modelling](penta-help://topic/PENTA-multiphysics-modelling). See [Partial Differential Equations](penta-help://topic/PENTA-pde) and [unstructured volume FEM](docs/unstructured-volume-fem.md) for solver limits.
)HELP")},
 {"PENTA-cad-exchange","Exchange CAD and Mesh Files","Toolboxes · Geometry and Meshing · Exchange CAD and Mesh Files",QStringLiteral(R"HELP(
## Choose a representation

| File | Commands | Use |
| --- | --- | --- |
| BREP | [cadwrite](penta-help://topic/PENTA-command-cadwrite), [cadread](penta-help://topic/PENTA-command-cadread) | Save and reload OpenCASCADE geometry |
| STEP or STP | cadwrite, cadread | Exchange CAD shape geometry between applications |
| IGES or IGS | cadwrite, cadread, [cadsew](penta-help://topic/PENTA-command-cadsew) | Exchange faces and recover a solid when the shell is closed |
| VTK | [cadmeshwrite](penta-help://topic/PENTA-command-cadmeshwrite) | View an existing mesh as a legacy unstructured grid |

```p
record part=cadbox(0,0,0,2,1,1);
if (!fs.exists("example-part.brep")) {
    cadwrite(part,"example-part.brep");
}
record restored=cadread("example-part.brep");
display(restored.bounds,restored.solids,restored.volume);
record grid=cadmesh(restored,0.25);
if (!fs.exists("example-part.vtk")) {
    cadmeshwrite(grid,"example-part.vtk");
}
```

Run in a writable project folder. The guards keep the original files on subsequent runs. Choose fresh names if you change the part. STEP and IGES exchange uses the OpenCASCADE support in Gmsh.

## Check an imported part

Compare the bounds against a known physical dimension. A unit mismatch of a factor of ten changes volume by a factor of a thousand. Verify the solid count separately. A collection of disconnected faces may look closed on screen.

For faces that should form one closed shell, try `cadsew(imported,1e-6)` with a tolerance chosen in model units. Choose a value smaller than any intentional clearance. If the shell stays open, locate the missing faces in the source CAD model. Recheck groups after exchange.

[Try the file exchange project](examples/geometry-and-meshing/cad-exchange/cad-exchange.p).
)HELP")},
 {"PENTA-cad-cells","Model Cells and Branching Vessels","Toolboxes · Geometry and Meshing · Model Cells and Branching Vessels",QStringLiteral(R"HELP(
These idealised geometries use micrometres for cells and millimetres for vessels. Read each project's README for assumptions. The tube calculation estimates flow fractions without solving a three-dimensional flow field.

| Project | What to try |
| --- | --- |
| [Branched cell](examples/geometry-and-meshing/branched-cell/branched-cell.p) | Start with a soma and four primary processes. Change `nucleus_radius` while keeping the nucleus inside the soma and smaller than the display opening. Expect two regions. |
| [Cell with organelles](examples/geometry-and-meshing/cell-with-organelles/cell-with-organelles.p) | Locate the nucleus, three rods and three vesicles. Keep all seven inclusions disjoint. The cytosol forms the eighth region. The ring in the figure marks the cell radius. |
| [Neuron with dendrites](examples/geometry-and-meshing/neuron-with-dendrites/neuron-with-dendrites.p) | Edit the centreline table. Place each parent before its children and keep adjacent segments overlapping. Compare total length with the longest path. |
| [Vascular bifurcation](examples/geometry-and-meshing/vascular-bifurcation/vascular-bifurcation.p) | Vary `left_share` between zero and one. It splits the cube of the inlet radius. Check inlet 101 and outlets 102 and 103 before comparing estimated tube flows. |

## Keep the nucleus in the mesh

The short example below uses a spherical body. The branched project builds `cell_body` from joined processes before the same `cadfragment(cell_body,nucleus)` step. A union alone erases the internal boundary.

```p
record cell_body=cadsphere(0,0,0,4);
record nucleus=cadsphere(0,0,0,1.6);
record model=cadfragment(cell_body,nucleus);
record grid=cadmesh(model,0.65);
matrix domains=cadgroups(grid,"region");
assert(size(domains,1)==2 && grid.interface_count>0);

record cutter=cadcylinder(0,0,0,2.4,5);
record opened=caddifference(cell_body,cutter);
record view_body=cadunion(opened,nucleus);
figure(1);
clf();
cadplot(view_body,0.4);
```

Inspect `grid` for the two regions and shared interface triangles. Only the display shape uses the cylindrical cutter. Meshing the cutaway would change the material volumes and create artificial boundaries. `figure(1); clf();` selects and clears figure 1 before plotting. Select a different figure number to preserve an earlier plot.
)HELP")},
 {"PENTA-cad-design","Design Mechanical Parts","Toolboxes · Geometry and Meshing · Design Mechanical Parts",QStringLiteral(R"HELP(
All four projects use millimetres. The gear and blade check the geometry. The heat sink and coil also solve steady scalar conduction problems with `femsolve3`.

| Project | What to try |
| --- | --- |
| [Mechanical gear](examples/geometry-and-meshing/mechanical-gear/mechanical-gear.p) | Increase `samples` to resolve the involute flanks. Reducing the mesh size alone leaves the polygonal tooth profile unchanged. |
| [Turbine blade](examples/geometry-and-meshing/turbine-blade/turbine-blade.p) | Change `twist` in radians or adjust `taper`. Check that the cylindrical bore stays inside the loft. Follow any change in bore position with the refinement box. |
| [Heat sink](examples/geometry-and-meshing/heat-sink/heat-sink.p) | Vary `fin_count` while keeping `root_width` smaller than the pitch. Compare peak temperature rise at fixed power and fixed tip temperature. |
| [Helical coil](examples/geometry-and-meshing/helical-coil/helical-coil.p) | Increase `steps` per turn to reduce the chord error. Leave clearance between turns and compare the computed voltage with the straight-wire estimate. |

## Resolve a narrow passage

This small version of the blade bore passes through both ends of a block. Extend the cutter beyond each end so the faces do not coincide.

```p
record block=cadbox(-4,-2,0,8,4,3);
record bore=cadcylinder(0,0,-1,1,5);
record part=caddifference(block,bore);
record grid=cadmesh(part,0.85,options(refine_box=[-1.3,-1.3,0,1.3,1.3,3,0.32]));
real expected=96-3*acos(-1);
assert(abs(part.volume-expected)<1e-7);
display("Tetrahedra, minimum quality",grid.cell_count,grid.min_quality);
display("Relative volume error",abs(grid.measure/expected-1));
```

The exact volume is the block volume minus the cylinder inside the block. Reduce the final entry in `refine_box` from 0.32 to 0.24 and compare relative volume error, cell count and minimum quality. If the CAD volume is already wrong, check the cutter and its position before refining.
)HELP")},
 {"PENTA-cad-applications","Check Physical Models","Toolboxes · Geometry and Meshing · Check Physical Models",QStringLiteral(R"HELP(
Choose the quantity you want to verify before refining. The cavity and porous sample use scalar finite elements. The mixer and layered sphere illustrate estimates from geometry and physical assumptions.

| Project | What to try |
| --- | --- |
| [Microfluidic mixer](examples/geometry-and-meshing/microfluidic-mixer/microfluidic-mixer.p) | Double `inlet_flow` for both inlets. The nominal residence time halves. This volume-to-flow ratio cannot predict mixing efficiency. |
| [Electromagnetic cavity](examples/geometry-and-meshing/electromagnetic-cavity/electromagnetic-cavity.p) | Compare the scalar potential on a 270-degree sector with the logarithmic reference. The TEM frequency comes from the ideal full cavity length, independently of the potential solve. |
| [Porous material](examples/geometry-and-meshing/porous-material/porous-material.p) | Change `pore_radius` while keeping the 19 holes separate and inside the hexagon. Compare CAD and mesh porosity, then inspect the temperature error. |
| [Multilayer spherical domain](examples/geometry-and-meshing/multilayer-spherical-domain/multilayer-spherical-domain.p) | Keep `0 < a < b < c`. Use the intact sphere for region checks and the analytical heat resistance calculation. A separate stepped cutaway reveals the layers. |

## Verify the whole sphere first

Each new spherical interface separates two materials. Fragment nested solids to mesh all three regions in a single call.

```p
record outer=cadsphere(0,0,0,5);
record middle=cadsphere(0,0,0,3.5);
record core=cadsphere(0,0,0,2);
record model=cadfragment(cadfragment(outer,middle),core);
record grid=cadmesh(model,0.8);
assert(size(cadgroups(grid,"region"),1)==3 && grid.interface_count>0);
display(cadgroups(grid,"interface"));
display("Relative volume error",abs(grid.measure/outer.volume-1));
```

Expect three regions and two interface groups. The outer sphere fixes the total volume, so counting the inner volumes again would overestimate it. Keep this mesh for calculations. Use a [separate display shape](penta-help://topic/PENTA-cad-cells) to reveal the core. After changing a radius, check both the enclosed volume and the group bounds.
)HELP")},

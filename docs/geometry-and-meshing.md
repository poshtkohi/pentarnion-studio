# Geometry and Meshing

A CAD shape stores faces and solids, including curved boundaries. A finite element mesh replaces those boundaries with edges and facets and fills a domain with simple cells. Store both records. A change in the mesh size requires remeshing, while a change in the applied load can reuse the existing mesh.

Use **Help → Toolboxes → Geometry and Meshing** for short lessons or open one of the [18 example projects](../examples/geometry-and-meshing/). In the editor choose **Run File**. From the command line pass `--headless-figures` so the runner can collect plot data, for example `penta-run --headless-figures volume-fem.p` from the prism project folder. The examples require a build with the OpenCASCADE worker and a separate Gmsh executable. The six finite element projects also need Studio’s native compiler and FEM module. See [Build and dependency setup](cad-build.md) for instructions.

## Start with a drilled plate

Suppose a rectangular plate measures 2 by 1 in the chosen length unit. A tool cuts a circular hole of radius 0.2 at the centre. Sketch both faces, subtract the tool, then extrude the result by 0.3.

```p
record blank=cadrectangle(0,0,2,1);
record cutter=caddisk(1,0.5,0.2);
record plate=caddifference(blank,cutter);
record part=cadextrude(plate,0,0,0.3);
real expected=(2-acos(-1)*0.2^2)*0.3;
assert(abs(part.volume-expected)<1e-8);

record filled=cadmesh(part,0.14);
display("CAD volume and volume of the tetrahedra",part.volume,filled.measure);
display("Cells and poorest quality",filled.cell_count,filled.min_quality);
cadplot(filled);
title("Through-hole in a solid plate");
```

The model volume should be about 0.562301. The tetrahedral volume can differ slightly because flat triangular facets approximate the cylindrical wall. Halve the target size and compare the two numbers. Repeat the comparison for the field of interest before relying on a computed solution.

## Build a profile or solid

Use one length unit for every coordinate, size and tolerance. Changing units also changes the interpretation of the solver coefficients. Keep each design dimension in a named `real` variable if you plan to vary it. Re-evaluate the script after changing the dimensions.

| Constructor | Parameters and placement |
| --- | --- |
| `cadrectangle(x,y,w,h)` | Lower-left corner and positive side lengths |
| `caddisk(x,y,r)` | Filled circle with the given centre and radius |
| `cadellipse(x,y,rx,ry)` | Filled ellipse with semi-axes along x and y |
| `cadpolygon(points)` | A simple closed loop specified in traversal order by rows of [x,y] |
| `cadbox(x,y,z,dx,dy,dz)` | Corner and three positive extents |
| `cadsphere(x,y,z,r)` | Centre and radius |
| `cadcylinder(x,y,z,r,h)` | Base centre, radius and height along positive z |
| `cadcone(x,y,z,r1,r2,h)` | Base centre, bottom and top radii, and height along positive z. One radius may be zero. Use `cadcylinder` for equal radii. |
| `cadtorus(x,y,z,major,minor)` | Ring centre and the radius to the tube centreline, followed by the smaller tube radius. The axis is z. |

Planar constructors create faces at z = 0. For a polygon use at least three distinct points. The closing edge is automatic. Use `caddifference` to introduce holes.

### Understand a shape record

- `dimension` is 2 for a face or surface and 3 for a solid.
- `vertices`, `edges`, `faces` and `solids` are topological counts. A curved edge can require many mesh nodes.
- `bounds` is a single row [xmin,ymin,zmin,xmax,ymax,zmax]. Allow for geometric tolerances near zero.
- `length` sums the distinct edges, including seams. On a solid it can differ from a silhouette perimeter.
- `area` sums distinct faces. A shared internal face of a partition counts once. For a solid this can differ from the outer surface area.
- `volume` sums positive solid volumes. A face has zero volume.
- `format` and `brep` hold the representation for the CAD worker. Pass the whole record to subsequent operations.

## Combine shapes and keep interfaces

| Expression | Result |
| --- | --- |
| `cadunion(a,b)` | Fused material with the overlap counted once |
| `cadintersect(a,b)` | The common area or volume |
| `caddifference(a,b)` | The part of a outside b |
| `cadfragment(a,b)` | A partition whose neighbouring regions share their interface |

Use two solids or two coplanar profiles. A face contact between solids has no volume. If an intersection or subtraction leaves no region of the original dimension, revise the placement or the operation. Extend a through-hole cutter beyond both ends of a solid to avoid coincident end faces.

For two materials, partition the geometry **before** meshing. Independently meshed touching solids may have different node locations on their common surface. The [partitioned cube](../examples/geometry-and-meshing/partitioned-domains/) keeps both the inclusion and the surrounding material.

## Move, finish and sweep

| Operation | Convention |
| --- | --- |
| `cadtranslate(s,dx,dy,dz)` | Three signed offsets |
| `cadrotate(s,ox,oy,oz,ax,ay,az,angle)` | A point on the axis, a nonzero direction and an angle in radians |
| `cadmirror(s,ox,oy,oz,nx,ny,nz)` | A point on the mirror plane and a nonzero normal |
| `cadscale(s,factor)` | Uniform positive scaling about the coordinate origin |
| `cadfillet(s,radius)` | Round the eligible sharp edges of a solid |
| `cadchamfer(s,distance)` | Bevel the eligible sharp edges of a solid |
| `cadextrude(profile,dx,dy,dz)` | Extrude a planar face along a vector with a component normal to the face |
| `cadrevolve(profile,ox,oy,oz,ax,ay,az,angle)` | Turn a face about the specified axis through a nonzero angle of at most one revolution |
| `cadloft(a,b)` | Ruled loft between two separated faces, each with a single closed loop |
| `cadsweep(profile,path_points)` | Sweep a single-loop face along an open path of absolute XYZ coordinates with mitred bends |

A sweep starts in the plane of the section. A useful first test places the starting point at its centre and chooses a first segment along its normal. A tight turn or self-intersection can make a solid invalid. The [profile example](../examples/geometry-and-meshing/profile-modelling/) compares the operations side by side.

## Control the discretisation

Use `cadmesh(shape,h)` for a target length h or `cadmesh(shape,h,options(...))` to select a mode or add local controls.

| Mode | Node coordinates | Cell connectivity | Measure |
| --- | --- | --- | --- |
| `"auto"` | Inferred from the shape | Choose automatically | Depends on the result |
| `"planar"` | [x,y] at z = 0 | Three nodes per triangle | Area |
| `"surface"` | [x,y,z] | Three nodes per triangle | Surface area |
| `"volume"` | [x,y,z] | Four nodes per tetrahedron | Volume |

The default `"auto"` mode selects volume tetrahedra for solids, planar triangles for profiles in the XY plane and surface triangles for tilted or vertically displaced faces. Planar mode requires both z bounds and every mesh node to satisfy `abs(z) <= 1e-12` in model units. Choose `"surface"` explicitly to preserve a smaller offset or inspect the outer surface of a solid. A three-dimensional field solve requires volume tetrahedra.

```p
record body=cadbox(0,0,0,2,1,1);
record surface_grid=cadmesh(body,0.2,options(mode="surface"));
record volume_grid=cadmesh(body,0.25,options(mode="volume",
    refine_box=[0,0,0,0.5,1,1,0.1],optimize=1));
assert(abs(surface_grid.measure-10)<1e-8);
assert(abs(volume_grid.measure-2)<1e-8);
cadplot(volume_grid);
```

The first six numbers in `refine_box` give the lower and upper corners of an axis-aligned box. The box must intersect the model bounds and have positive extents along all three axes. The seventh entry gives the finer size, 0.1 in this case. Choose a local size greater than 1e-7 and smaller than h. The refined zone covers the first quarter of the block along x. In a planar model, include z = 0 between the box limits. The default `optimize=1` requests mesh optimisation. Set it to 0 to turn it off. Geometry, curvature and size transition constraints affect the final edge lengths.

`cadplot(shape,h)` generates a preview. `cadplot(mesh)` uses existing cells and draws the exterior of a tetrahedral mesh. Compare a coarse and a fine mesh on the same model to identify under-resolved features.

### Compare local refinement with a volume mesh

![A refined triangle mesh around a circular cut and the exterior facets of a drilled solid](geometry-and-meshing.png)

The left panel puts smaller triangles around the hole. The right panel shows the exterior of a separate tetrahedral mesh of the extruded plate. The hole runs all the way through the plate. You can reproduce this Studio figure with the following script.

```p
record cut=caddifference(cadrectangle(0,0,2,1.8),caddisk(1,0.9,0.38));
record part=cadextrude(cut,0,0,0.45);
record planar=cadmesh(cut,0.18,options(refine_box=[0.45,0.35,-0.1,1.55,1.45,0.1,0.08]));
record filled=cadmesh(part,0.19);
figure(1);
clf();
subplot(1,2,1);
cadplot(planar);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.4));
title("Local refinement around a hole");
subplot(1,2,2);
cadplot(filled);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.4));
title("Boundary of the tetrahedral mesh");
figcamera(1,2,options(azimuth=-36,elevation=50));
```

### Read quality and connectivity

The mesh has `node_count` rows in `vertices` and `cell_count` rows in `cells`. Node indices start at 1. The field `dimension` is 2 for triangles and 3 for tetrahedra. Use `size(mesh.vertices,2)` to get the embedding dimension.

The `quality` column assigns each cell a dimensionless shape score. Let S be the sum of squared edge lengths. For triangle area A the score is 4√3 A/S. For tetrahedron volume V it is 12(3V)^(2/3)/S. Equilateral triangles and regular tetrahedra score one. Scores near zero indicate slender or nearly flat elements. Use `min_quality` to flag the poorest cell and inspect the surrounding geometry. Quality alone cannot establish solution accuracy.

### Resolve curved edges

Use `cadmesh(shape,h,options(geometry_order=2))` to request quadratic geometry. Inspect `mesh.measure` against a known area or volume. The [spherical shell](../examples/multiphysics/mesh-refinement/curved-spherical-shell/README.md) compares straight and curved boundaries at the same target size.

The corner tables keep their usual shape. Each row of `midpoints` gives two vertex numbers and the coordinates of their shared control point. The quality score describes the corner simplex. Studio separately checks the curved map and rejects folded elements. Reduce the element size around the bend or round the junction if the model geometry allows it.

Pass the complete mesh to `mpcomponent` to retain the curvature. Set the field order independently in `mpstudy`. Passing only the corner coordinates and cells to another solver loses the curved edges. Use `cadmeshwrite` for quadratic VTK cells.

## Locate groups before assigning data

A group identifies an entity in the generated mesh. CAD edits and file exchange can change the numbering. Use geometry to check each tag before attaching a boundary condition or a material.

| Data | Meaning |
| --- | --- |
| `regions` | One region ID per cell |
| `boundary` | Exterior edges [v1,v2,group] or exterior triangles [v1,v2,v3,group] |
| `interfaces` | Interior facets between regions, using the same row convention |
| `boundary_count`, `interface_count` | Number of rows in the corresponding tables |

The embedded surface mode uses triangle region IDs and leaves the boundary and interface tables empty. Query `cadgroups(mesh,"region")`, `cadgroups(mesh,"boundary")` or `cadgroups(mesh,"interface")`. Each row gives [group,element_count,xmin,ymin,zmin,xmax,ymax,zmax]. For a planar mesh both z entries are zero. Overlapping bounds alone may be ambiguous, so inspect the cell coordinates when needed.

```p
record panel=cadrectangle(0,0,2,1);
record first_grid=cadmesh(panel,0.2);
matrix tags=cadgroups(first_grid,"boundary");
display("Boundary IDs, edge counts and bounds",tags);
real chosen=tags(1,1);
record labelled=cadmesh(panel,0.2,options(boundary_map=[chosen,101]));
display("Remapped exterior groups",cadgroups(labelled,"boundary"));
```

This assigns ID 101 to the first listed group as a demonstration. Choose a specific location for physical data. Both `boundary_map` and `region_map` take a matrix with one [old,new] pair per row. Use positive integer IDs, with each original ID present in the mesh and listed once at most. Mapping identifies groups. The PDE model supplies the actual material properties and loads.

## Pass the mesh to a solver

For a planar triangle mesh, preserve the external edge tags when forming the input to `femsolve`. This example has unit conductivity, unit heat generation and zero boundary temperature.

```p
native function real source_term(real x,real y) {
    return 1.0;
}
record grid=cadmesh(cadrectangle(0,0,2,1),0.18);
record domain=trimesh(grid.vertices,grid.cells,options(boundary_tags=grid.boundary));
record temperature=femsolve(domain,@source_term,options(order=1));
assert(temperature.converged==1);
femplot(temperature);
```

For a solid, use the one-based tetrahedra directly. The following quadratic field has a constant negative Laplacian of −6. Supplying the exact Dirichlet values lets the solver reproduce that field to numerical accuracy on straight tetrahedra.

```p
native function real quadratic_load(real x,real y,real z) {
    return -6.0;
}
native function real solution_field(real x,real y,real z) {
    return x*x+y*y+z*z;
}
record grid=cadmesh(cadbox(0,0,0,1,1,1),0.3);
record result=femsolve3(grid.vertices,grid.cells,@quadratic_load,
    options(boundary=grid.boundary,order=2,
            dirichlet=@solution_field,exact=@solution_field));
assert(result.converged==1 && result.l2_error<1e-7);
display("L2 error",result.l2_error);
```

Pass exterior facets only in the `boundary` option. The [prism project](../examples/geometry-and-meshing/volume-fem/) also locates the top and bottom surfaces by their z coordinates, then imposes a known flux on one and a fixed value on the other. See the [2D FEM specification](../specs/mfem_v0_2.txt) and [3D FEM guide](unstructured-volume-fem.md) for supported boundary conditions and solver budgets.

## Exchange geometry and meshes

`cadwrite(shape,path)` and `cadread(path)` use the file extension to select the representation. OpenCASCADE handles BREP directly. Gmsh provides STEP and IGES exchange using its OpenCASCADE support. After importing, check the bounds, face and solid counts, and expected volume before choosing a mesh size.

| Format | Typical use |
| --- | --- |
| `.brep` | Save a model for exact CAD operations and future remeshing |
| `.step`, `.stp` | Exchange a part with another CAD system |
| `.iges`, `.igs` | Exchange surface geometry, which may arrive as separate faces |
| `.vtk` | Export the generated cells and group data with `cadmeshwrite(mesh,path)` |

If a set of faces should enclose one solid, use `cadsew(faces,tolerance)`. The tolerance must be at least 1e-7 in the chosen length unit and smaller than the clearances to preserve. Sewing requires one closed shell without detached faces, free edges or nonmanifold joins. Missing faces require repair in the source model.

The [exchange example](../examples/geometry-and-meshing/cad-exchange/) writes BREP and STEP files and compares the reloaded volumes. Writers require a fresh path. Use `fs.exists` to check first. Relative paths resolve from the project or source directory.

The legacy ASCII VTK unstructured grid contains domain cells, exterior facets and interface facets. The four cell arrays `region`, `quality`, `boundary` and `interface` use zero for rows belonging to a different element type. Filter on a positive `region` when inspecting only domain cells.

## Explore the advanced projects

The [illustrated gallery](../examples/geometry-and-meshing/) groups the projects by application. Start with the [branched cell](../examples/geometry-and-meshing/branched-cell/) to see how a visible cutaway can coexist with an intact computational mesh. The [gear](../examples/geometry-and-meshing/mechanical-gear/) separates tooth-profile sampling from mesh refinement. The [heat sink](../examples/geometry-and-meshing/heat-sink/) selects the heated base and cooled fins by position before solving for temperature.

To model a smaller solid embedded inside a larger one, use `cadfragment` and mesh the result once. Check the counts of `cadgroups(grid,"region")` and `cadgroups(grid,"interface")`. A Boolean union can erase the boundary. Generate any cutaway for inspection from a separate shape so that you preserve the volume and boundary conditions of the original.

## Practical limits and troubleshooting

- The examples reuse Figure 1. Save any plot you need there before running a project. In your own scripts, use `figure(1); clf();` before switching subplot layouts, or select a different figure number to keep the earlier panels.
- Open **Help → About Pentarnion Studio → Native Modules** to check `opencascade` and `gmsh`. From a script run `record tools=module_info(); display(tools.opencascade.status,tools.gmsh.status);`. These commands check the configured files without launching the tools. A small CAD operation tests the actual worker.

- Start with a coarse mesh and a known volume or area. Reject a model with unexpected dimensions before requesting a very small size.
- Model coordinates are finite and bounded in magnitude by 1e12. Use lengths and radii greater than 1e-7. Choose working units that keep dimensions well away from both extremes.
- The CAD worker accepts up to 4,096 profile or path points. A BREP is limited to 16 MiB, 4,096 solids, 16,384 faces, 65,536 edges and 65,536 vertices.
- The mesher reads at most 200,000 nodes and 300,000 elements including lower-dimensional entities. Studio matrices support up to 100,000 rows per table. Script, plot and solver limits may be tighter. The unstructured scalar volume solver accepts at most 16,384 tetrahedra and 100,000 degrees of freedom.
- Work from scripts or worksheets. CAD calls run outside numerical callbacks and parallel tasks. Stop an oversized run in Studio, simplify the model or increase the target size, and try again.
- A missing OpenCASCADE worker or Gmsh executable requires a build with the relevant component available. Opening Help does not launch either program.

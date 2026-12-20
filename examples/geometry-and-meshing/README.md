# Geometry and Meshing

Start with the [perforated plate](perforated-plate/) to follow a shape from a sketch to a temperature field. For a model with internal boundaries, try the [branched cell](branched-cell/). Each of the 18 projects has a runnable script and a guide to the numerical checks.

1. Check **Help → About Pentarnion Studio → Native Modules** for `opencascade` and `gmsh`. The six finite element examples also require the native compiler and FEM module.
2. Open a folder's `project.pprj`, select its `.p` script and choose **Run File**. Each script clears Figure 1 before drawing. Save any plot you want to keep in that figure first.
3. Inspect the Command Window and rotate the mesh. Change one parameter and compare the new volume, cell count or field error with the original result.

## First projects

| Project | What to try |
| --- | --- |
| [Planar heat flow around a circular hole](perforated-plate/) | Control triangle size near a hole and solve a heat problem. |
| [Boolean operations on a drilled solid](solid-operations/) | Compare a surface mesh and a volume mesh of the same part. |
| [From planar profiles to solids](profile-modelling/) | Choose an extrusion, revolution, loft or sweep. |
| [Shared interfaces and material groups](partitioned-domains/) | Keep interfaces and assign region IDs. |
| [An elliptic solve on an extruded domain](volume-fem/) | Recover a known solution on tetrahedra. |
| [Exchange CAD geometry and export a VTK mesh](cad-exchange/) | Read and write BREP and STEP, then save a VTK grid. |

## Cells and branching vessels

| [Branched cell](branched-cell/) | [Cell with organelles](cell-with-organelles/) | [Neuron with dendrites](neuron-with-dendrites/) | [Vascular bifurcation](vascular-bifurcation/) |
| :--- | :--- | :--- | :--- |
| [![Soma cutaway exposing a nucleus between four tapered processes](branched-cell/preview.png)](branched-cell/) | [![Nucleus, three elongated organelles and three vesicles inside an equatorial guide ring](cell-with-organelles/preview.png)](cell-with-organelles/) | [![Tapered apical and basal branches around a central cell body](neuron-with-dendrites/preview.png)](neuron-with-dendrites/) | [![Meshed Y-shaped lumen with two different outlet diameters](vascular-bifurcation/preview.png)](vascular-bifurcation/) |
| Reveal a nucleus while preserving the two-region volume mesh. | Check seven inclusions and the surrounding cytosol. | Build a connected tree from a table of parent points. | Identify three ports and refine the junction. |

## Mechanical design and conduction

| [Involute gear](mechanical-gear/) | [Turbine blade](turbine-blade/) | [Heat sink](heat-sink/) | [Helical coil](helical-coil/) |
| :--- | :--- | :--- | :--- |
| [![18-tooth spur gear with a drilled web](mechanical-gear/preview.png)](mechanical-gear/) | [![Twisted blade on a rectangular mounting foot](turbine-blade/preview.png)](turbine-blade/) | [![Tapered fins rising from a common base](heat-sink/preview.png)](heat-sink/) | [![Three-turn swept helical conductor](helical-coil/preview.png)](helical-coil/) |
| Sample a tooth flank and repeat the profile around the pitch circle. | Loft four twisted sections and drill a cooling passage. | Solve for the temperature rise under a 25 W load. | Compare a 3D voltage drop with a straight-wire estimate. |

## Physical models

| [Microfluidic mixer](microfluidic-mixer/) | [Coaxial cavity](electromagnetic-cavity/) | [Porous material](porous-material/) | [Spherical layers](multilayer-spherical-domain/) |
| :--- | :--- | :--- | :--- |
| [![Two inlet arms feeding a meandering channel with six posts](microfluidic-mixer/preview.png)](microfluidic-mixer/) | [![Cutaway sector of an annular resonator](electromagnetic-cavity/preview.png)](electromagnetic-cavity/) | [![Hexagonal heat spreader with a triangular array of bores](porous-material/preview.png)](porous-material/) | [![Stepped cutaway of a spherical core and two coatings](multilayer-spherical-domain/preview.png)](multilayer-spherical-domain/) |
| Calculate the nominal residence time from volume and flow rate. | Check the transverse potential against a logarithmic solution. | Measure the volume fraction of 19 pores and check heat conduction. | Check two interfaces and calculate radial thermal resistance. |

## Run from a terminal

From the `geometry-and-meshing` directory, with Studio's command-line tools on your path, run

```sh
penta-check branched-cell/branched-cell.p
penta-run --headless-figures branched-cell/branched-cell.p
```

The headless runner evaluates the script and its assertions. Open the project in Studio to explore the interactive plot. The images above were exported from Studio with the default project parameters.

See the [Geometry and Meshing guide](../../docs/geometry-and-meshing.md) for solver limits and the [build guide](../../docs/cad-build.md) for the optional workers. The [geometry and physical models collection](../geometry-and-physical-models/) covers differential geometry and mesh queries.

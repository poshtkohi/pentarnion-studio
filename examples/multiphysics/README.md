# Multiphysics Modelling

Explore 138 Pentarnion Studio projects in 15 topic folders. Each project includes a model, a short guide and numerical checks.

## Run a first model

1. Open [Heat across a plate](model-builder/builder-heated-plate/) and select `project.pprj` in Studio.
2. Select `builder-heated-plate.p` and choose **Run File**. To inspect the model tree, choose **Modelling → Open from Editor**.
3. Try [Joule heating](model-builder/builder-joule-heating/) next. Choose **Solve** in Model Builder, then **Compare** to see how the voltage drop affects temperature.

Keep the files in each project together. Save any figures you want to keep before running a project that reuses a figure number.

## Browse by topic

| Topic | Projects | First project |
| --- | ---: | --- |
| [Model Builder](model-builder/) | 18 | [Heat across a plate](model-builder/builder-heated-plate/) |
| [Heat transfer](heat-transfer/) | 8 | [Heat flow through a two-layer slab](heat-transfer/multilayer-slab/) |
| [Electricity and Joule heating](electricity/) | 10 | [Steady current through a conducting block](electricity/conducting-block/) |
| [Transport and reactions](transport/) | 12 | [Nonlinear diffusion with an exact solution](transport/nonlinear-diffusion/) |
| [Electrochemistry](electrochemistry/) | 4 | [Nernst equilibrium across a channel](electrochemistry/ion-equilibrium/) |
| [Membrane dynamics](membrane-dynamics/) | 7 | [Passive membrane charging](membrane-dynamics/membrane-passive/) |
| [Cell modelling](cell-modelling/) | 14 | [Transport across a nuclear envelope](cell-modelling/cell-with-nucleus/) |
| [Solid mechanics](solid-mechanics/) | 14 | [Bending of a clamped cantilever](solid-mechanics/cantilever-beam/) |
| [Fluid flow](fluid-flow/) | 11 | [Plane Poiseuille flow between fixed walls](fluid-flow/plane-poiseuille-flow/) |
| [Moving meshes](moving-meshes/) | 3 | [Mesh motion in a piston chamber](moving-meshes/moving-piston/) |
| [Fluid–structure interaction](fluid-structure-interaction/) | 5 | [Deformation of an elastic cell layer under flow](fluid-structure-interaction/flow-induced-cell-deformation/) |
| [Algebra-valued fields](algebra-valued-fields/) | 5 | [Quaternion rotation across two coupled regions](algebra-valued-fields/quaternion-subdomains/) |
| [Mesh refinement](mesh-refinement/) | 14 | [Heat loss from a perforated plate](mesh-refinement/adaptive-perforated-plate/) |
| [Study controls](study-controls/) | 6 | [Starting a transient from a stationary temperature field](study-controls/stationary-to-transient/) |
| [Equations and solvers](equations-and-solvers/) | 7 | [One balance law in general and coefficient form](equations-and-solvers/general-and-coefficient-pde/) |

## Explore coupled models

- [Thermal expansion](solid-mechanics/thermal-expansion/) and the [electrothermal actuator](solid-mechanics/electrothermal-actuator/) connect heating to deformation.
- [Prescribed wall motion](moving-meshes/moving-piston/) and [a compliant microchannel](fluid-structure-interaction/compliant-microchannel/) show how a prescribed trajectory differs from a wall that responds to fluid load.
- [Membrane charging](membrane-dynamics/membrane-passive/) and [branched cell kinetics](cell-modelling/cell-branched-kinetics/) introduce local electrical activity and its spatial distribution.

See the [Multiphysics Modelling guide](../../docs/multiphysics-modelling.md) for equations, solver settings and limitations.

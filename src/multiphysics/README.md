# Multiphysics Modelling in a C++ host

This directory is a standalone C++20 project. It contains the public [headers](include/penta/), 72 static libraries, an optional IDAS library and host examples covering [linear](examples/host.cpp), [coupled](examples/coupled_host.cpp), [transient](examples/transient_host.cpp), [interface](examples/interface_host.cpp), [electrothermal](examples/physics_host.cpp), [adaptive time](examples/adaptive_host.cpp), [mesh refinement](examples/spatial_host.cpp), [goal-oriented hp](examples/hp_host.cpp), [elasticity](examples/solid_host.cpp), [fluid flow](examples/flow_host.cpp), [moving domains](examples/motion_host.cpp), [weak equations](examples/weak_host.cpp), [interactive model construction](examples/builder_host.cpp), [live geometry](examples/preview_host.cpp), [transforms and model files](examples/transform_host.cpp) and [cellular kinetics](examples/cellular_host.cpp). You can copy the directory into another build. No Studio runtime, GUI, scripting language, CAD program or global registry is required.

| CMake target | Responsibility |
| --- | --- |
| `penta::mp_model` | SI units, named components, selections, materials, field definitions and compilation to a checked scalar problem |
| `penta::mp_fem` | Stationary P1 conduction, prescribed values, flux, Robin exchange, translated periodicity, contact traces and result recovery |
| `penta::mp_expressions` | Immutable scalar formula programs and forward derivatives over a chosen range of symbols |
| `penta::mp_coupled` | Model-to-equation compilation, spatial transfer, sparse nonlinear assembly and three stationary coupling modes |
| `penta::mp_surface` | Exterior edge and face extraction, ownership, trace connectivity, areas and tangential gradients |
| `penta::mp_transient` | Model compilation, backward Euler and BDF2 integration, nonlinear surface equations, conservative transfer and saved states |
| `penta::mp_domain` | Selected triangles, tetrahedra and facets, compact node numbering, owners, gradients and quadrature weights |
| `penta::mp_kinetics` | Local ODE and algebraic laws, SI parameters, state derivatives and time coefficients |
| `penta::mp_observables` | Field integrals, averages, interpolated histories, traces, jumps and outward fluxes |
| `penta::mp_physics` | Named physics interfaces, SI conventions and translation into ordinary fields and equations |
| `penta::mp_assembly` | Coordinate expansion, volume fluxes, local derivatives and electrical power |
| `penta::mp_interface` | Fully coupled stationary and transient subdomains, interface states and conservative transfer |
| `penta::mp_time` | Adaptive integration options, saved times and diagnostics |
| `penta::mp_events` | Continuous roots, scheduled and repeating actions |
| `penta::mp_idas` (optional) | Variable-order BDF, consistent initial conditions, analytic Jacobian products and sparse preconditioning |
| `penta::mp_studies` | Cartesian or paired parameter sweeps and continuation with midpoint retries |
| `penta::mp_checkpoint` | Bounded, versioned binary state encoding and decoding |
| `penta::mp_estimation` | Per-element source, flux jump and recovered gradient indicators on one support |
| `penta::mp_refinement` | Conforming simplex subdivision with parent maps, tags and original vertex IDs |
| `penta::mp_transfer` | Interpolate a P1 coordinate between nested domains and verify each parent integral |
| `penta::mp_convergence` | Solve, compare and refine a domain study with mesh and work limits |
| `penta::mp_basis` | Linear and quadratic simplex functions and reference derivatives |
| `penta::mp_quadrature` | Positive interior integration rules on segments, triangles and tetrahedra |
| `penta::mp_geometry` | Map points and gradients, validate the Jacobian and restrict curved cells to their children |
| `penta::mp_spaces` | Shared edge unknowns, linear trace constraints, field evaluation and moment weights |
| `penta::mp_projection` | Prolong a coordinate into a nested mixed-order space |
| `penta::mp_sampling` | Probe histories, evaluate traces, add facet fluxes and sample display geometry |
| `penta::mp_goal` | Estimate changes in a stationary mean or integral with the transposed linearisation |
| `penta::mp_adaptation` | Combine spatial comparisons, local order changes and scheduled transient refinement |
| `penta::mp_tensor` | Three-dimensional tensor operations and principal axes |
| `penta::mp_stress` | Stress invariants, maximum shear and von Mises stress |
| `penta::mp_hyperelasticity` | Finite-strain energies and consistent material tangents |
| `penta::mp_thermomechanics` | Thermal and concentration-induced free expansion |
| `penta::mp_constitutive` | Combined material interface, small and finite strains, plane-stress condensation |
| `penta::mp_mechanical_bc` | Supports, projected free directions, loads and rigid mode checks |
| `penta::mp_incompressibility` | Pressure null spaces and zero-mean gauges |
| `penta::mp_block_solver` | Scaled sparse direct, GMRES and MINRES solves |
| `penta::mp_elasticity` | Equilibrium, load stepping, stress recovery and coupled residual assembly |
| `penta::mp_deformation` | Free strain sampled on an existing field, tensor results and reaction sums |
| `penta::mp_field_sampling` | Volume sections, clipped views, displaced shapes and vector overlays |
| `penta::mp_flow_bc` | Flow boundaries, projected constraints, translated periodicity and pressure gauges |
| `penta::mp_flow` | P2/P1 Stokes and laminar Navier–Stokes assembly, rheology, block solvers, stresses and rates |
| `penta::mp_flow_transport` | Conservative P1 transport of real coordinates with wall exchange |
| `penta::mp_flow_coupled` | Sequential transport and segregated or monolithic thermal buoyancy |
| `penta::mp_flow_time` | Stationary and transient plans, time-step control and snapshots |
| `penta::mp_streamlines` | Streamlines, pathlines and streamtube geometry |
| `penta::mp_fluid_structure` | One-way fluid traction projection onto a solid |
| `penta::mp_moving_mesh` | Prescribed motion, element quality, swept volume and local refinement |
| `penta::mp_moving_transport` | Conservative volume and surface transport, exchange and coordinate fields |
| `penta::mp_dynamics` | Transient solid and membrane response, modes and harmonic response |
| `penta::mp_ale_flow` | Unsteady incompressible flow with prescribed motion |
| `penta::mp_fsi` | Steady or transient two-way coupling of a fluid and an elastic solid |
| `penta::mp_motion_view` | Deformed line overlays and particle paths through moving fields |
| `penta::mp_weak` | Weak residuals on regions, facets and global rows, automatic derivatives and direct tangent products |
| `penta::mp_coupling_map` | Conservative P1 transfer on coincident nonmatching supports and transpose transfer of loads |
| `penta::mp_nonlinear` | Sparse and segregated Newton, matrix-free GMRES, block and multigrid preconditioning, optional host backend |
| `penta::mp_material_laws` | SI conversion, spatial laws, tensor data, temperature tables and mechanical material reuse |
| `penta::mp_weak_study` | Coupled systems on multiple meshes, continuation, transient integration, restart and parameter sensitivity |
| `penta::mp_verification` | Nodal and integrated errors, convergence rates, tangent checks and JSON reports |
| `penta::mp_builder` | Versioned script parser and writer, with source-order steps and rejection of unsupported constructs |
| `penta::mp_builder_catalog` | Context-sensitive presets, property editors, equations and unit hints expressed as ordinary C++ data |
| `penta::mp_scene` | Mesh validation, spatial search, picks, interpolation, cuts, isosurfaces, field statistics, streamlines and particle paths |
| `penta::mp_builder_study` | Prepare execution prefixes, translate entity picks to selections, refine a mesh and read typed results |
| `penta::mp_preview` | Resolve geometry parameters and ordered CAD operations, map visible parts to model steps and identify whole-body materials |
| `penta::mp_gizmo` | Project axis and plane handles, pick a drag constraint, resolve snapping and compute a transform |
| `penta::mp_transform_edit` | Group generated transforms, inspect the combined placement and record an edit while preserving parameter expressions and downstream names |
| `penta::mp_model_file` | Read and write versioned `.pmp` models with optional meshes and numerical fields |
| `penta::mp_electrodiffusion` | Compute ionic profiles, electrode current and electroosmotic slit flow |
| `penta::mp_resolved_ions` | Solve three-dimensional Poisson and ionic transport on a fixed tetrahedral mesh |
| `penta::mp_membrane` | Integrate membrane charge and per-site channel states under current or voltage control |
| `penta::mp_cell_domain` | Exchange solute across compartments and couple conducting volumes through capacitive faces |
| `penta::mp_cell_motion` | Update osmotic volume, geometry, charge and stretch-dependent kinetics |
| `penta::mp_cellular` | Validate and dispatch cellular studies and accept per-face kinetics from a host |

The transient target brings in the coupled solver and surface library. Eigen is a private dependency of the numerical solvers. No Eigen types cross the interface. Use matching C++ toolchains and standard libraries in the host and libraries.

## Host a model editor

The [minimal editor host](examples/builder_host.cpp) builds and inspects a model without Qt. Link `penta::mp_builder_study` for study execution and inspection. A client that already has display triangles can link `penta::mp_scene` alone.

For live geometry, link `penta::mp_preview` and follow the [preview host](examples/preview_host.cpp). Pass a model and a signature lookup to `preview::plan`. The letters `r`, `s`, `p` and `t` describe a real value, a shape, a point table and a file name respectively. Optionally supply the last source step to show an intermediate shape.

Construct objects in plan order with the host's geometry engine. Keep intermediate shapes for later operations. For each visible shape, pass its triangles, edges and optional per-triangle part identifiers to `preview::append`. Construct a `scene::BodyScene` from the resulting bodies to validate the surfaces and pick a body with a ray. Use `Display::steps` to find its source step. Part identifiers belong to the drawing. Use the numerical mesh for physical tags. Studio's [OpenCASCADE adapter](../science/model_preview.cpp) implements this workflow on the worker thread.

### Edit a shape and store the model

The [standalone example](examples/transform_host.cpp) translates a sphere whose centre depends on a parameter. Link `penta::mp_transform_edit` and `penta::mp_model_file`. A host can reproduce the same interaction with a mouse or another input device.

1. Set a `gizmo::Frame` from the orthographic camera and the selected step's bounding-box centre. Use `paths` for drawing and `pick` for hit testing. Pixel coordinates start at the top left. Set `planar` for an XY sketch.
2. Freeze the frame and pointer position on press. Call `drag` with the current pixel position on each move. Pass the other visible bodies for snapping and exclude all parts owned by the selected step. Use `gizmo::apply` on original points for the transient drawing. Vertex, edge and surface targets are sampled from the display geometry.
3. On release, pass the transform, model and step index to `gizmo::commit` in the order shown in the example. Keep one undo snapshot per changed model. Regenerate the numerical mesh after the edit. A cancelled gesture leaves the model unchanged.
4. To build a compact list, call `gizmo::bodyGroups(model)`. Each group spans inclusive source indices `first` through `last`. Display the shape from the first step under the public name from the last. The full model still contains every individual operation.
5. Copy `group.placement`, change the position, axis and angle (radians) or uniform factor, then call `gizmo::setPlacement(model, group, placement)`. The returned index selects the updated output. Refresh the groups after each edit. Position tracks the transformed centre, base or corner of a primitive with literal coordinates. If `gizmo::usesOrigin(model.steps[group.first])` is true, position tracks the transformed origin. Editing rotation or scale preserves this reference point.
6. Use `builder::encode` to create a binary `.pmp` file. Provide the editable model and context. Supply `mesh` for the numerical grid and `resultMesh` together with `fields` for saved viewer data. `builder::decode` validates the archive and reconstructs these values without running a script. The host handles safe file replacement and resolves relative CAD paths.

### Build a study

To construct a study from the model, follow these steps.

1. Parse the text with `builder::parse`. Maintain the resulting `Model::steps` in source order. Present groups with `group` and `title`. Generate an additional step from `preset` with the declarations preceding its insertion point.
2. Use `arguments` and `settings` for input hints. Validate every changed model with `source` before accepting it. The single-line `statement` formatter only provides a preview. The host still needs to check types, resolve expressions and run its solver.
3. Choose `prepare(model,true)` for the mesh prefix, `prepare(model,false)` for the solve prefix or pass a third argument of `true` for all trailing checks. Use an isolated environment. Pass a `Reader` with table, text and key enumeration callbacks to `inspect` during evaluation of the results. This copies the visible fields, leaving no dependence on the interpreter's object lifetimes.
4. Tables use row-major storage. The grid record contains `vertices`, `cells`, `regions` and `boundary`. Connectivity starts at one and the last boundary column is the positive CAD tag. A solution supplies `points`, `cells`, `regions`, `values`, `field` and `unit`. Scalar histories interleave components within time on each row of `samples`. In multivariate studies, the `solutions` record maps field names to their data. See the [reader tests](../../tests/multiphysics_builder_study_tests.cpp) in the Studio repository for synthetic data.
5. Alternatively, construct `scene::Mesh` and `scene::Field` directly. Use zero-based indices, SI spatial coordinates for fields and a consistent time axis. Construct `scene::Geometry` once and reuse it for slicing, statistics and picking. Do not reuse a geometry index after remeshing. A view of a higher-order solution uses only corner data. Use the original finite element solver for quantitative high-order results.

## Run a weak study

The [weak host](examples/weak_host.cpp) constructs a five-node plate and a temperature-dependent conductivity. It checks the field against a linear solution and tests the tangent. To embed it, supply a C++20 target and link the two libraries below. The study target brings in the assembler, coupling, nonlinear solver and verification targets.

```cmake
target_link_libraries(my_host PRIVATE penta::mp_weak_study penta::mp_material_laws)
```

1. Add a `WeakBlock` per mesh to [WeakStudy](include/penta/weak_study.hpp). Populate `component.mesh` with zero-based triangles or tetrahedra. Name the selections. Set the length unit and planar thickness. Each [WeakField](include/penta/weak.hpp) names one scalar coordinate. Use a unique name across all blocks.
2. Add `WeakTerm` contributions and `WeakFixed` constraints. Every `WeakProperty` callback returns its value and its derivative with respect to its input. [MaterialLibrary](include/penta/material_laws.hpp) can evaluate these from a table or a formula. Its `addMechanical` and `addRegion` operations also supply density, elastic data and relaxation parameters to a `DynamicStudy`. Keep captured host data valid while solving.
3. Give a [coupling map](include/penta/coupling_map.hpp) two domains covering the same physical volume or surface. Use `apply` for field values and `transpose` for integrated loads. A `WeakLink` creates and reuses the map within a study. Mean feedback permits disjoint domains.
4. Set `solver.method` in the [nonlinear plan](include/penta/nonlinear.hpp). For `petsc` the host must supply `linearBackend`, which receives read-only CSR arrays and a writable solution span. The standalone libraries have no PETSc dependency. The unpreconditioned Newton–Krylov method uses direct tangent products. Block and multigrid preconditioning and explicit tangent verification require assembled entries.
5. Call `solveWeakStudy(study, check)`. Throw from the optional check callback to cancel. Index each field with `offsets` in declaration order within each frame. The last offset is the total size. Global variables have no spatial mesh. For a restart populate `restart` with one vector per field and begin `times` at the saved time.
6. Compare a spatial slice against an independent function with [verifyField](include/penta/verification.hpp). Its `maximum` is a nodal discrepancy and `l2` includes the interior. Provide a separate physical balance check for sources, reservoirs or prescribed values.

Straight P1 elements and coherent SI fields are required. Adaptive weak time integration uses backward Euler step doubling and works without the separate SUNDIALS IDAS option. State derivatives include the rate derivative scaled by the integration coefficient. Parameter sensitivities use two perturbed solves.

## Run a moving study

The [motion host](examples/motion_host.cpp) stretches a triangle by 25% along one axis. An initial concentration of 1 falls to 0.8 as its area grows, preserving the amount. The program then solves the steady Turek–Hron beam problem and constructs deformed line segments. Link these targets in the host application.

```cmake
target_link_libraries(my_host PRIVATE
    penta::mp_moving_transport penta::mp_fsi penta::mp_motion_view)
```

Use the standalone build commands below with `BUILD_TESTING=ON` to produce `mp_motion_host`. Run it without arguments for a quick check. For a longer, separate FSI2 run from rest use the following command from the build directory. Use the Release subdirectory for multi-configuration builds.

```sh
./mp_motion_host --fsi2 > ramp.csv
```

The program advances 252 steps of 0.01 s, retaining only the last complete state. Each CSV row reports time, two beam-tip displacements, drag and lift on the combined cylinder and beam, minimum relative Jacobian, iteration count and final displacement mismatch. The inlet reaches full speed at 2 s. Reaching that time tests continuation. Establish periodicity separately before measuring oscillation amplitude or frequency.

### Keep the accepted state

* **Prescribed motion.** Use [moveMesh](include/penta/moving_mesh.hpp) with the original component, total displacement in metres, and the previous accepted component and time. Advance [moveTransport](include/penta/moving_transport.hpp) between matching meshes. To change connectivity, call `remeshMoving` on the accepted configuration and transfer all volume and boundary fields together before the next step. [restoreMotion](include/penta/moving_restart.hpp) reconstructs geometry from a deterministic profile and the time grid. Restore field coordinates separately.
* **Structural dynamics.** Start with `initialDynamics` and keep the entire [DynamicState](include/penta/dynamics.hpp), including internal relaxation and imbalance variables. `stepDynamics` returns the next state. For a trial load always start from the previous accepted state.
* **Moving fluid.** [solveAleFlowFrom](include/penta/motion_restart.hpp) takes the accepted mesh displacement, velocity and pressure. Pass the preceding frame as well for BDF2. Start the new time grid at the last accepted time.
* **Two-way coupling.** [solveFsi](include/penta/fsi.hpp) takes separate fluid and solid components. Use coincident exterior patches with opposite normals. Keep the full `FsiFrame` and call `solveFsiFrom` to continue. The first returned frame repeats the accepted state. Aitken, condensed Newton and Newton–Krylov solve a displacement residual on the interface. Dense Newton uses finite differences for up to 128 free interface coordinates. For larger interfaces use `method="newton_krylov"` for restarted GMRES with directional differences. Flow and interaction studies preserve mesh connectivity.
* **Display.** [motion_view.hpp](include/penta/motion_view.hpp) produces data for a host renderer. Keep referenced snapshots alive while tracing a particle. The host chooses the drawing and movie backends.

## Embed the flow solver

The [channel host](examples/flow_host.cpp) builds a triangular mesh directly. It drives a two-metre duct with a 16 Pa pressure difference. The exact axial speed is `4 y (1 − y)` m/s and the outlet carries 2/3 m³/s at unit thickness. The executable checks both quantities.

```cmake
add_subdirectory(multiphysics)
target_link_libraries(my_solver PRIVATE penta::mp_flow_time
    penta::mp_streamlines penta::mp_fluid_structure)
```

The host owns the `Component`, material parameters, time plan and any data captured by callbacks. For the channel above, include [flow_time.hpp](include/penta/flow_time.hpp) and use the two end selections defined in the example.

```cpp
penta::mp::FlowPlan plan;
plan.momentum.stokes = true;
plan.momentum.regions = {{"", 1.0, 1.0}};
plan.momentum.boundaries = {{"left", "normal_pressure", {16, 0}},
                            {"right", "normal_pressure"}};
auto history = penta::mp::solveFlowStudy(channel, plan);
const auto& state = history.frames.back().flow;
```

- **Mesh and units.** Use triangles or tetrahedra with exterior facets. The domain is fixed. The component supplies the mesh length unit and planar thickness. Coordinates seen by callbacks are metres, time is in seconds, density in kg/m³, viscosity in Pa s, body force in N/m³ and pressure in Pa. Unspecified walls have zero velocity. An imposed flow rate is positive inward. Integrated facet rates are positive outward.
- **Momentum.** With `stokes=false` the equations include convective inertia. [flow.hpp](include/penta/flow.hpp) provides `solveFlow` and `linearizeFlow`. The latter emits additive residual derivatives on the constrained velocity space and corner pressure space. `directions` maps reduced increments to nodal velocities, including slip directions. Inspect the gauge indices when assembling your own block system. The flow solver chooses direct factorisation for eligible systems up to 6,000 unknowns, otherwise restarted GMRES with a velocity block solve and pressure mass approximation.
- **Transport.** Add a `FlowScalar` per real coordinate, using [flow_transport.hpp](include/penta/flow_transport.hpp). The scalar nodes follow `state.space.domain.points`. Supply boundary facet indices and keep the order of the original algebra basis. The transport law includes advection, diffusion, drift, prescribed potential, production, decay and wall exchange. The optional Boussinesq term couples one temperature back to momentum. Compare `balance` with the physical flux scale and inspect each coordinate separately.
- **Time.** Leave `times` empty for equilibrium. Otherwise include the initial time and all requested snapshots, with optional internal `events` at discontinuities. Prescribe the left limit of a discontinuous load at each stop. The next step restarts at order one. For a continuation, fill `initial` with the last velocity, pressure and scalar arrays. Adaptive error control uses step doubling. Refining the saved times separately matters for pathlines.
- **Postprocessing.** [traceFlow](include/penta/streamlines.hpp) uses one velocity frame for streamlines and multiple frames for pathlines. Keep the source arrays alive while using their spans. C++ offsets start at zero and end at the total point count. [projectFluidLoad](include/penta/fluid_structure.hpp) maps integrated fluid forces onto a coincident solid boundary. Add the projected vector to `SolidStudy::nodalLoads` and call `solveSolid`. The transfer is one-way. It assumes piecewise constant facet traction and does not move the fluid mesh. Check the pressure datum and refine the interface before interpreting small forces.

## Embed the solid solver

The [standalone square](examples/solid_host.cpp) uses a uniaxial traction with two roller supports. Its exact displacement in metres is (0.001 x, −0.0003 y). It checks every vertex and edge value and the total horizontal reaction of −2 MN. The model uses SI units, with mesh length converted from the component unit.

```cmake
add_subdirectory(multiphysics)
target_link_libraries(my_solver PRIVATE penta::mp_elasticity penta::mp_field_sampling)
```

- Set up the mesh, boundary selections and regions as in the square. Include [mechanics.hpp](include/penta/mechanics.hpp) and call `solveSolid`. Its optional cancellation callback can throw. There are no GUI callbacks or global model handles. Use a matching `Component` and `SolidStudy` for subsequent assemblies.
- For local response alone, link `penta::mp_constitutive` and use [SolidLaw](include/penta/constitutive.hpp). Supply a 3 × 3 row-major displacement gradient, optional pressure and free strain. The two-dimensional modes take zeros outside the in-plane block. The returned `tangent` differentiates the first Piola stress with respect to the gradient at fixed pressure.
- For a prescribed scalar driver, populate [ExpansionField](include/penta/deformation.hpp) with a space on the same reference mesh, a value at each field node, a coefficient per original cell and a reference level. Have `SolidStudy::freeStrain` call `extension(cell,bary)`. This keeps the driver's polynomial order at quadrature points. The driver and solid can have different numbers of degrees of freedom.
- To assemble a coupled system in an independent host, call [linearizeSolid](include/penta/solid_linearization.hpp) with nodal displacements and corner pressures. The returned state packs free directions, then pressure. Accumulate tangent entries by row and column. For a thermal or chemical input pass [`expansionBlock(field, emit)`](include/penta/thermomechanics.hpp) as the expansion callback. It multiplies each weighted derivative by the local expansion coefficient and the driver basis value at the supplied barycentric point. Accumulate these entries in the block with solid rows and driver columns. The host supplies any feedback equations, global Newton loop and pressure datum. Gauge rows are identified but left unchanged. The Studio scripts use forward substitution for one-way mechanical loading.
- Use `deriveFields` for invariants of the cell averages, `supportForce` for selected reactions, and `sampleField` for display. The display tessellation is approximate. Use `probe` or `probeSeries` for numerical comparisons. See the [modelling guide](../../docs/multiphysics-modelling.md) for the conventions and analytical comparisons.

## Build and verify independently

Provide CMake 3.21 or later, a C++20 compiler and an Eigen3 CMake package. From this directory run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

If CMake cannot locate Eigen, add `-DEigen3_DIR=/path/to/eigen3/cmake` at configure time. The example supplies a mesh in memory. Its test checks 310 K, 80,000 W/m² and conservation of heat through a layered strip. The coupled test checks that a 3 V supply delivers 6 W, deposited at 4 and 2 W/m³ in the two layers. The transient host checks the expected frame count, equal and opposite exchange rates and conservation of one mole in a closed chamber. The interface host verifies a heat rate of 20 W, a 20 K temperature jump and mean temperatures of 325 K and 295 K. The electrothermal host compares a three-layer conductor against its series circuit and checks both heat sinks independently.

### Enable adaptive integration

Configure with `-DPENTA_MP_WITH_IDAS=ON` to add a twelfth test. Flow time integration also works with IDAS disabled. Supply matching double-precision SUNDIALS 7 libraries, including IDAS, the serial vector library and SPGMR. Set `SUNDIALS_DIR` to the directory containing the SUNDIALS CMake configuration. If IDAS is in a separate matching installation, set `PENTA_IDAS_ROOT` to its prefix with `include/idas` and `lib`. Keep the same ABI and index size. For example

```sh
cmake -S . -B adaptive -DPENTA_MP_WITH_IDAS=ON -DCMAKE_BUILD_TYPE=Release \
  -DSUNDIALS_DIR=/path/to/lib/cmake/sundials -DPENTA_IDAS_ROOT=/path/to/idas
cmake --build adaptive --config Release
ctest --test-dir adaptive -C Release --output-on-failure
```

The [adaptive host](examples/adaptive_host.cpp) first heats a sheet at 4 K/s, halves its input at 0.5 s and saves the post-switch state. The restarted heater reaches 302.5 K at 0.75 s. A rising threshold then turns off the source. The test checks the switch time, the event count and the final temperature at each node.

## Link from another CMake project

```cmake
add_subdirectory(multiphysics)
add_executable(my_solver main.cpp)
target_link_libraries(my_solver PRIVATE penta::mp_fem)
```

The host includes `<penta/mp.hpp>`. Call `penta::mp::solve(model,study,check)` for the high-level workflow. There is one returned `Solution` per real coordinate of the field. For preassembled material and load data use `solveStationary(problem,check)`. The lower-level `Problem` is already in SI units and accepts a conductivity tensor and source for every cell. A host can call `compile(model,study,coordinate,check)` first to obtain that problem.

### Coupled studies

For a nonlinear or coupled host, link `penta::mp_coupled` and include `<penta/equations.hpp>`. The [coupled host](examples/coupled_host.cpp) demonstrates the complete flow from group tags to integrated power. For example, after defining a model with heat and electric fields, run

```cpp
penta::mp::SystemStudy study{"strip", {"V","T"}};
study.options.coupling = penta::mp::Coupling::FullyCoupled;
auto problem = penta::mp::compileSystem(model, study);
auto result = penta::mp::solveCoupled(problem);
double heatWatts = result.integrals.at(1);
```

The compiled problem owns its mesh, constraints, initial data and immutable volume laws. The caller may discard the source model. Each scalar equation has one entry in `result.fields`, `result.sources` and `result.integrals`, in study order and then basis order. The last two hold cell-average source densities and their volume integrals. Each individual `Solution` also exposes `cellSource` and `integratedSource`. These members work for both `solveStationary` and `solveCoupled`. A nonempty `SystemProblem::initial` supplies one vector of guesses per equation in solution-point order.

A second route allows the host to supply a [point law](include/penta/coupled.hpp) directly. Provide one `Problem` per scalar coordinate on the same SI mesh. A point law replaces the constant volume arrays. The solver passes the cell ID, SI location, field values and gradients. Fill the physical flux, volume source and their partial derivatives for each response. Use `jac[j]` for derivatives with respect to coordinate j. Entry `fluxGradient[3*a+b]` differentiates flux component a with respect to gradient component b. The solver assembles these blocks with P1 basis functions, their gradients and degree-two quadrature.

For scripts and hosts that prefer formulas, `compileSystem` constructs this callback and differentiates the expressions automatically. The [formula API](include/penta/expression.hpp) also works independently. Active symbol ranges are half-open. Position and material constants remain fixed during a Newton update. See the [equation examples and conventions](../../docs/multiphysics-modelling.md) in the Studio source tree.

### Transient studies and surface fields

Link `penta::mp_transient` and include [penta/evolution.hpp](include/penta/evolution.hpp). The [transient host](examples/transient_host.cpp) builds a two-triangle mesh in memory, declares concentrations `u` in the volume and `s` on a boundary selection, and adds one reversible exchange. Given its component `c`, the solver calls are

```cpp
using namespace penta::mp;
TimeOptions time;
time.method = TimeMethod::BDF2;
time.end = 1.0;
time.step = 0.025;
time.saveEvery = 4;
auto problem = compileTransient({"exchange",{c}}, {"sample",{"u","s"}}, time);
auto result = solveTransient(problem);
const auto& last = result.frames.back();
double totalMoles = last.stored.at(0) + last.stored.at(1);
```

`compileTransient` copies and validates the model and prepares its timed volume law. Supply region fields first, then scalar exterior boundary equations. A capacity multiplies the time derivative. Its unit is the source unit times seconds divided by the field unit. Surface capacity must be positive. A volumetric entry of zero denotes a quasi-static equation. At least one field must have positive storage.

For direct assembly use [penta/transient.hpp](include/penta/transient.hpp). Supply a `TransientProblem` with one capacity array per volume coordinate, either uniform or in cell order. A `TimedPointLaw` receives the current time in seconds and takes precedence over the stationary point law. For each `SurfaceProblem` supply zero-based rows of `Mesh::boundary` and the index of the volume coordinate that supplies its exchange. `buildSurface` from [penta/surface.hpp](include/penta/surface.hpp) returns the point order for nonuniform initial data, the original vertex IDs, each parent cell and its local corner numbers. The geometry library also works on its own.

The `SurfaceLaw` callback receives time, position, the surface value and the volume traces from the owning cell. Fill `source` for local generation and `exchange` for transfer from volume to surface, both per unit area. Fill the corresponding partial derivatives with respect to the surface and each volume coordinate. The solver adds the exchange with opposite signs to both equations. Surface diffusion is constant, tangential and nonnegative. The surface rim has natural zero flux.

Time steps are uniform and no larger than `time.step` apart from round-off. BDF2 starts with backward Euler. The system uses lumped nodal capacity, fixed geometry and a fully coupled Newton solve at each step. The initial frame holds the supplied initial data subject to prescribed values. Initialise quasi-static variables consistently if the initial diagnostics matter. Every frame has `values`, capacity-weighted `stored` amounts, inward `exchange` rates and signed discrete `balance` defects, with the initial defect zero by convention. `result.final` has the last step's fields and solver diagnostics. `result.iterations` and `result.backtracks` count the entire run.

### Fields on different domains

Link `penta::mp_interface` and include `<penta/interfaces.hpp>` to use all four domain libraries. In the [interface example](examples/interface_host.cpp), two materials share a geometric edge. The two temperatures have independent values on the edge. The conductance law removes heat from the first component of the solution and adds exactly the same amount to the second.

```cpp
using namespace penta::mp;
SystemStudy study{"strip", {"Ta", "Tb"}};
const auto steady = solveDomains(model, study);
const auto& a = steady.final.fields.at(0);
const auto& b = steady.final.fields.at(1);
const auto& strip = model.components.at(0);
auto left = domainSupport(strip, Entity::Region, "left");
auto right = domainSupport(strip, Entity::Region, "right");
auto joint = domainSupport(strip, Entity::Interface, "joint");
auto drop = jump(left, right, joint, a.values, b.values);
double watts = outwardFlux(left, joint, a.flux);
```

For a transient calculation, set initial values and capacities, then pass `TimeOptions` as the third argument to `solveDomains`. The fourth argument is a cancellation callback. The host can reuse the same model with different time settings. A stationary result has only `final`. A transient result also has `frames` in increasing time order. `frames[k].values[j]` belongs to field `study.fields[j]`. Each entry in `frames[k].exchange` is positive for net transfer into that field. A positive `outwardFlux` indicates flow out of the selected domain and estimates the flux from cell gradients.

- Set `Field::selection` to a named region, or pair a face selection with `Entity::Interface` or `Entity::Boundary`. Use `Domain::vertices` to map local data back to original nodes. Use `trace` and `jump` to compare fields at the same physical points.
- Add `Parameter` values to the component. A `Transfer` specifies selection, donor, receiver, rate and rate unit. A `KineticLaw` specifies a local source or algebraic residual. Give the latter consistent initial data, zero capacity and a nonsingular local derivative block. No field in the model retains a callback into Studio.
- For a custom host loop, include [kinetics.hpp](include/penta/kinetics.hpp). Construct a `LocalLaw` once, then pass SI position, time and state spans to `evaluate`. An optional output span receives derivatives in state order. [observables.hpp](include/penta/observables.hpp) accepts SI domains and arrays. `probeHistory` expects node-major data with consecutive frame values per node.
- Use one fixed conforming mesh, up to 16 real coordinates, positive heat and electrical conductivities, and nonnegative scalar diffusivity for general transport. Local nonlinear terms use nodal quadrature. Use the shared-field solver for periodic constraints.

### Named physics and common assembly

Link `penta::mp_interface` and include [physics.hpp](include/penta/physics.hpp) and [interfaces.hpp](include/penta/interfaces.hpp). Declare the component geometry, selections and materials first. For example, on a component `bar` with terminal selections `lead` and `ground`, a connected conductor and one material per cell, use

```cpp
using namespace penta::mp;
addPhysics(bar,{"electric_currents","V",{{"conductivity","2"}}});
addPhysics(bar,{"heat_transfer","T",{{"conductivity","1"},{"initial","300"}}});
bar.conditions={{"V","lead","fixed",{{3},"V"},{},{}},
                {"V","ground","fixed",{{0},"V"},{},{}},
                {"T","ground","fixed",{{300},"K"},{},{}}};
bar.couplings={{"joule_heating","V","T"}};
auto result=solveDomains({"Conductor",{bar}},{bar.name,{"V","T"},{},{}});
const auto& heat=result.final.fields.at(1);
double watts=heat.jouleBulk+heat.jouleContact;
```

`addPhysics` appends ordinary fields and equation data to the component. Option values in C++ are strings containing SI numbers, identifiers or formulas. The same solver can combine these declarations with explicit equations. See the [physics guide](../../docs/multiphysics-modelling.md) for the eight interfaces. Supply `Component::reactions` for species on the same support and `Component::transfers` for exchange across supports.

The [complete electrical contact example](examples/physics_host.cpp) supplies 10 W at 5 V. It deposits 7 W in the conductors and 3 W at the two contacts. For a resistive interface, couple both current fields to temperature. A shared receiver gets the full contact power once. Two separate receivers get half each. The volume source integral excludes contact contributions. Use the final thermal reactions to check power removed by prescribed sinks.

For use in a different assembler, [assembly.hpp](include/penta/assembly.hpp) provides `SpatialLaw` and `evaluateLaw`. Pass local value and gradient samples in study order. The response contains physical flux, source, optional electrical power and requested partial derivatives. For vector or algebra fields, `expandCoordinates` gives a scalar system in the declared basis order. Define products as ordered coordinate expressions. Each multicoordinate transfer identifies a one-based coordinate.

### Supply a mesh

- Supply a conforming, non-overlapping triangle or tetrahedron mesh. The host owns mesh generation. Local validation checks connectivity, degeneracy, shared facet incidence and group labels. It does not perform a global intersection search.
- Set `dimension` to 2 or 3. Planar coordinates have zero z. Use the first d+1 entries of each cell and the first d entries of each face. Use zero-based indices. Positive group tags are independent of row numbers.
- Populate `boundary` with exterior edges or faces and `interfaces` with internal faces the host needs to address. A contact uses one shared geometric face and splits degrees of freedom during assembly. Leave internal vertices shared.
- The optional tag filter for vertices or edges uses positive entity numbers starting at one. The rows returned by `select` are zero-based. Edge rows are ordered by their sorted endpoint pairs.
- Selection boxes use the original mesh units. The model compiler converts the mesh and properties to SI. The low-level tensor is row-major 3 by 3. For a planar problem set its upper-left block.

### Adaptive domain studies

Link `penta::mp_interface` and include [penta/advanced.hpp](include/penta/advanced.hpp). The same `solveStudy` call takes an empty `StudyPlan` for a stationary study, `plan.fixed` for uniform steps or `plan.adaptive` for IDAS. Set `plan.initial` to a vector of node values for each real coordinate, in study order, on the same mesh. The adaptive integrator limits Newton iteration with `maxNewtonIterations` (8 per step) and `maxInitialIterations` (15 during consistent initialisation). Both limits accept integers from 1 to 1000. The domain solver treats free positive-mass rows as differential and the others as algebraic. Use index-one systems. At startup and after switches IDAS solves for consistent algebraic values and differential rates.

`AdaptiveOptions::outputTimes` holds strictly increasing physical times. The solver stops at each one, automatically adding endpoints. Additional internal steps are recorded in `StudyResult::diagnostics`. Set `rtol` and either one positive `atol` or one per real coordinate. A `ParameterEvent` sets a declared parameter in its original unit. Set `time` and optionally `period` for a schedule, or `field`, `threshold` and `direction` for a crossing of a scalar P1 mean. Simultaneous actions follow declaration order and precede output. Reduce `maxStep` if a root may be crossed twice during one step.

To integrate a host-defined system directly, link `penta::mp_idas` and include [penta/idas.hpp](include/penta/idas.hpp). Supply residuals, a mask and a sparse Jacobian callback emitting entries of `dF/dy + cj*dF/dy'`. The solver uses a scaled sparse LU or incomplete LU preconditioner and GMRES. The caller controls any external state changed by event actions. Keep callbacks alive until the solve returns. Use the frame callback to consume samples without retaining a trajectory.

### Parameter studies and restart

Link `penta::mp_studies` for [sweep](include/penta/studies.hpp). Provide named axes and a callback returning metrics and a state snapshot. The last Cartesian axis varies fastest. Paired axes must be equally long. In continuation mode, return immutable state and report its storage size. Throw `SweepRetry` only when a smaller change of parameters can recover the solve. Intermediate values do not add rows to the returned table.

Link `penta::mp_checkpoint` for [encodeCheckpoint and decodeCheckpoint](include/penta/checkpoint.hpp). The host defines the compatibility identifier, validates its payload schema and owns storage. Include a mesh and model identifier when restoring into an existing model. Save the final frame, parameter values and time. On resume supply those values, set `plan.restarting=true` and advance from that time. A fresh integrator recomputes consistent data. Compare restarted trajectories to a continuous run within tolerance. The checksum detects accidental corruption. Use trusted data only.

### Compare meshes

Link `penta::mp_convergence` and include [penta/convergence.hpp](include/penta/convergence.hpp). The [spatial host](examples/spatial_host.cpp) checks 20 W through the cold wall of a unit plate. Only adaptive **time** integration needs IDAS. Local mesh refinement also works for stationary and fixed-step studies in the default build.

```cpp
penta::mp::SpatialOptions mesh;
mesh.adaptive = true;
mesh.field = "T";
mesh.quantity = "mean";
mesh.markFraction = 0.5;
mesh.levels = 4;
mesh.rtol = 1e-4;
mesh.fieldRtol = 1e-3;
const auto result = penta::mp::solveConvergence(model, study, plan, mesh);
```

Supply a `Model`, a `SystemStudy` and a `StudyPlan` as for `solveStudy`. `SpatialOptions::coordinate` counts from zero. Native quantity and field tolerances are independent. Use `study.limits` to bound the mesh, DOFs and estimated memory and `mesh.maxWork` to bound the sum of DOFs solved. Each `SpatialLevel` reports a metric and field RMS changes relative to the previous grid. Read `rate` only when `rateValid` is true. The first entry has no preceding grid.

Use `result.component` with `result.solved`. Selections on refined cells and facets follow the original parents, including box selections. When building a different mesh from scratch, construct fresh selections without inherited row IDs. The native mesh retains its length units. The solution uses metres. A budget stop after a completed solve returns that mesh and a nonconverged status. Numerical failures and cancellation still throw.

For a custom refinement loop, evaluate [estimateSpatial](include/penta/estimation.hpp) on a single real coordinate. Map element indicators to parent volume cells via the domain owners. Pass selected volume cell IDs to [refineMesh](include/penta/refinement.hpp). An empty list requests uniform refinement. The result includes child-to-parent rows for cells, boundary facets and interface facets and vertex ancestry. Rebuild each distinct support on the refined geometry. Call [transferP1](include/penta/transfer.hpp) once per coordinate with its old and new domains. This leaves the two sides of a discontinuity independent, even where their vertex positions coincide.

The indicators describe the computed final state. They provide no certified bound on errors in time, curved geometry, interface laws or a pointwise extremum. Every transient level starts again with the original problem, initial state and events. The returned time history belongs to the final grid.

### Use quadratic fields or change the mesh during a solve

Link `penta::mp_interface` and include [high_order.hpp](include/penta/high_order.hpp) for `solveHigher(model, study, plan, space)`. The order of each field in `Discretization::orders` applies to all of its real coordinates. An optional `localOrders` row gives one degree per element in the selected support. A P2 edge bordering a P1 cell has a linear trace. Use `buildSpace` from [spaces.hpp](include/penta/spaces.hpp) to recover the independent unknowns. `Solution::cells` contains corners. `Solution::faceFlux` indexes outward integrals by support cell and opposite vertex.

For curved geometry, supply `Mesh::midpoints` keyed by sorted pairs of zero-based vertex indices in the component's length unit. An omitted point is the straight midpoint. All incident elements must share the same map. Check the result on successively finer CAD geometries when geometry error matters. Subdivision restricts the current map exactly. For nonlinear laws, check quadrature sensitivity separately.

For [an adaptive host](examples/hp_host.cpp), link `penta::mp_adaptation` and include [adaptation.hpp](include/penta/adaptation.hpp). With a stationary model and study, the following call estimates the mean of the first coordinate.

```cpp
penta::mp::Adaptation a;
a.hp = true;
a.control.indicator = "goal";
a.control.quantity = "mean";
auto result = penta::mp::solveAdaptiveMesh(model, study, {}, a, true);
```

Check `result.converged` and `result.status`. The host predicts the missing 4/3 V on a two-triangle, four-unknown initial grid. Elevating to nine unknowns recovers 19/3 V. This test uses a linear equation with a quadratic solution. A nonlinear goal correction is a first-order estimate.

For transient refinement set `a.times` on a fresh request, supply a fixed or adaptive time plan and leave the comparison flag false. Use one time tolerance for all coordinates or one per real coordinate. Each stop transfers all saved fields to the new grid, restores the current parameter values and starts a fresh time integrator. `result.changes` lists the stop times, cell and unknown counts and the number of cells marked. Keep separate copies of earlier meshes if you need to display their original connectivity.

### Use results safely

The host retains its model. The libraries own all returned arrays. The solver retains no references beyond its synchronous call. For custom callbacks keep captured data alive for the lifetime of the problem. For cancellation pass a function that throws when the host requests a stop. Invalid input, singular systems and failed iterations throw standard exceptions. Direct single-grid calls also throw on exhausted budgets. A failed call yields no partial solution.

Each solution preserves cell order. Plot or transfer values through its own point and cell arrays, since contact may duplicate points. Flux includes the negative conductivity times the field gradient and any extra equation flux. The reaction sign is positive for supply into the system. `balance` includes volumetric generation, flux inputs, Robin exchange and prescribed reactions. Periodic constraints merge equations, so a shared prescribed reaction appears once.

The linear solver uses independent real coordinates. A system law can couple up to 16 real coordinates, including the components of an algebra-valued field. The host specifies any basis products. Transient studies count each surface field toward the same 16-coordinate limit.

For a domain violation in a custom point law, throw `std::domain_error` so that a Newton trial can backtrack. Other exceptions propagate. The solver uses row and column scaling, sparse LU for eligible systems of up to 4,096 active unknowns and restarted GMRES for larger systems or tighter memory budgets. Memory checks are estimates. A singular Jacobian or unsuccessful line search can still prevent convergence.

## Ionic transport, membrane kinetics and cell mechanics

The [cellular host](examples/cellular_host.cpp) runs a tetrahedral example with an externally supplied kinetic law. Build the standalone project with examples enabled or link its interface from another CMake project.

```cmake
add_subdirectory(multiphysics)
target_link_libraries(my_solver PRIVATE penta::mp_cellular)
```

Include [penta/cellular.hpp](include/penta/cellular.hpp) and call `penta::mp::cell::simulate(input)`. Set `Input::mode`, a zero-based `scene::Mesh`, and a map of finite numeric parameters. A `check` callback may throw to cancel the study. The input is read-only. The returned `Output` owns its nodal fields, optional vectors, metrics and traces. Field frames use seconds. Trace lengths depend on the mode. A profile can have two samples at the same membrane coordinate.

Use [penta/cell_host.hpp](include/penta/cell_host.hpp) for `simulate(input,factory)` with `branched`, `coupled` or `swelling`. The factory receives one reference face centre in metres and returns a `ChannelKinetics` carrying independent initial state, an advance function and a response function. Keep mutable per-site state in the supplied span. The context uses ms, mV and dimensionless strain. The domain consumes only `open_probability` in [0,1] and computes its own current from the local driving force. For an isolated patch use [initialMembrane and stepMembrane](include/penta/membrane.hpp), which accept a full conductance and current law.

The [compartment model](include/penta/cell_domain.hpp) uses positive face-area to centroid-distance links and split stepping. Inspect one-sided traces when testing interface jumps. The displayed vertex field averages adjoining cell data. The [motion model](include/penta/cell_motion.hpp) has a single uniform dilation mode and reports displacements in mesh units. [Resolved ion transport](include/penta/resolved_ions.hpp) uses a separate binary electrolyte model with blocking boundary conditions. See the [mode and unit reference](../../specs/multiphysics_v0_2.txt) under L199 for the complete parameter lists.

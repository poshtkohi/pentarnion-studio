 {"PENTA-multiphysics-modelling","Multiphysics Modelling","Toolboxes · Multiphysics Modelling",QStringLiteral(R"HELP(
Use planar triangles or volume tetrahedra to find an equilibrium or track how fields change over time.

## Build a first study

1. Generate a mesh in [Geometry and Meshing](penta-help://topic/PENTA-geometry-and-meshing). [Name the component and selections](penta-help://topic/PENTA-mp-components), then [assign materials, units and fields](penta-help://topic/PENTA-mp-materials).
2. Start with [heat conduction](penta-help://topic/PENTA-mp-heat) or [electrical potential](penta-help://topic/PENTA-mp-electric). [Plot results and check flux balance](penta-help://topic/PENTA-mp-results).
3. [Define a stationary equation](penta-help://topic/PENTA-mp-equations) or pass a comma-separated field list such as `"V,T"` to `mpstudy` to [couple fields](penta-help://topic/PENTA-mp-feedback).
4. For separate compartments, define [restricted region fields](penta-help://topic/PENTA-mp-domains). Use [time-dependent boundary conditions](penta-help://topic/PENTA-mp-loads) for changing loads and [interface fields](penta-help://topic/PENTA-mp-internal) for storage on a joint.
5. Choose a [physics interface](penta-help://topic/PENTA-mp-physics) to supply the equation from physical coefficients. Check [contact losses](penta-help://topic/PENTA-mp-contact-power), [reactants and products](penta-help://topic/PENTA-mp-chemistry) or [algebra coordinates](penta-help://topic/PENTA-mp-algebra).
6. Run an [adaptive study](penta-help://topic/PENTA-mp-adaptive), [schedule a switch](penta-help://topic/PENTA-mp-events), [compare parameters](penta-help://topic/PENTA-mp-sweep) or [resume a saved state](penta-help://topic/PENTA-mp-restart).
7. [Check mesh convergence](penta-help://topic/PENTA-mp-spatial), [refine locally](penta-help://topic/PENTA-mp-refinement), [compare indicators](penta-help://topic/PENTA-mp-indicators) or [repeat a transient](penta-help://topic/PENTA-mp-replay).
8. [Solve with quadratic elements](penta-help://topic/PENTA-mp-orders), [curve the walls](penta-help://topic/PENTA-mp-curved), [mix approximation orders](penta-help://topic/PENTA-mp-mixed) and [check quadrature](penta-help://topic/PENTA-mp-quadrature).
9. [Adapt during a transient](penta-help://topic/PENTA-mp-remesh), [combine mesh and order refinement](penta-help://topic/PENTA-mp-hp) or [estimate error in a chosen output](penta-help://topic/PENTA-mp-goal).
10. Start with [solid mechanics](penta-help://topic/PENTA-mp-solid) and [check reactions](penta-help://topic/PENTA-mp-solid-loads). Explore [thermal expansion](penta-help://topic/PENTA-mp-solid-thermal), [mixed pressure](penta-help://topic/PENTA-mp-solid-mixed) or [finite strain](penta-help://topic/PENTA-mp-hyperelastic).
11. Use [creeping flow](penta-help://topic/PENTA-mp-flow), [set boundary conditions](penta-help://topic/PENTA-mp-flow-bc) and choose a [viscosity law](penta-help://topic/PENTA-mp-flow-materials). Solve [laminar flow](penta-help://topic/PENTA-mp-flow-laminar) and check [drag and lift](penta-help://topic/PENTA-mp-flow-force).
12. Inspect [transient flow](penta-help://topic/PENTA-mp-flow-time) and [streamlines](penta-help://topic/PENTA-mp-flow-paths). Model [species transport](penta-help://topic/PENTA-mp-flow-transport), [natural convection](penta-help://topic/PENTA-mp-flow-heat) or [fluid loading](penta-help://topic/PENTA-mp-flow-solid).
13. Check [mesh motion](penta-help://topic/PENTA-mp-moving-mesh), [moving transport](penta-help://topic/PENTA-mp-moving-transport), [structural dynamics](penta-help://topic/PENTA-mp-dynamics) and [frequency response](penta-help://topic/PENTA-mp-vibration).
14. Model [ALE flow](penta-help://topic/PENTA-mp-ale) and [two-way coupling](penta-help://topic/PENTA-mp-fsi). Run the [beam benchmarks](penta-help://topic/PENTA-mp-benchmark), then [inspect, animate and resume](penta-help://topic/PENTA-mp-motion-results).
15. [Define a weak equation](penta-help://topic/PENTA-mp-weak), [fix its mean](penta-help://topic/PENTA-mp-global), or [couple surface and bulk fields](penta-help://topic/PENTA-mp-weak-surface) in a [membrane DAE](penta-help://topic/PENTA-mp-weak-dae).
16. [Link independent meshes](penta-help://topic/PENTA-mp-weak-links) and [specify material laws](penta-help://topic/PENTA-mp-weak-materials). [Choose a solver](penta-help://topic/PENTA-mp-weak-solvers) or [continue a load](penta-help://topic/PENTA-mp-weak-continuation).
17. [Use an ordered algebra product](penta-help://topic/PENTA-mp-weak-product) and [verify a field and its sensitivity](penta-help://topic/PENTA-mp-weak-verify).
18. [Open Model Builder](penta-help://topic/PENTA-mp-builder), [preview live geometry](penta-help://topic/PENTA-mp-builder-geometry), [edit object dimensions, position, rotation and scale](penta-help://topic/PENTA-mp-builder-gizmo), [save and open models](penta-help://topic/PENTA-mp-builder-file), [build a mesh and pick entities](penta-help://topic/PENTA-mp-builder-mesh) and [assign physics](penta-help://topic/PENTA-mp-builder-physics). [Edit the generated source](penta-help://topic/PENTA-mp-builder-source) or [compare results and export a report](penta-help://topic/PENTA-mp-builder-results).
19. Study [ion flux](penta-help://topic/PENTA-mp-ions), [double layers](penta-help://topic/PENTA-mp-pnp), [membrane charging](penta-help://topic/PENTA-mp-patches) and [active channels](penta-help://topic/PENTA-mp-channels). Add [compartments](penta-help://topic/PENTA-mp-compartments), [electrodiffusion](penta-help://topic/PENTA-mp-cell-electric), [osmotic swelling](penta-help://topic/PENTA-mp-cell-swelling) or [native kinetics](penta-help://topic/PENTA-mp-cell-host).

## Compare 138 projects

Choose a topic under `examples/multiphysics`, open a project, select its script and choose **Run File**. Check **Help > About Pentarnion Studio > Libraries** for OpenCASCADE and Gmsh.

### Model Builder

| Project | What to check |
| --- | --- |
| [Model Builder plate](examples/multiphysics/model-builder/builder-heated-plate/builder-heated-plate.p) | [Change the prescribed temperature](penta-help://topic/PENTA-mp-builder) |
| [Window cutout](examples/multiphysics/model-builder/builder-window/builder-window.p) | [Inspect a Boolean cut as you edit](penta-help://topic/PENTA-mp-builder-geometry) |
| [Move and snap](examples/multiphysics/model-builder/builder-move/builder-move.p) | [Align the sample with a reference object](penta-help://topic/PENTA-mp-builder-gizmo) |
| [Rotate a solid](examples/multiphysics/model-builder/builder-rotate/builder-rotate.p) | [Compare the voltage span after a quarter turn](penta-help://topic/PENTA-mp-builder-gizmo) |
| [Scale a solid](examples/multiphysics/model-builder/builder-scale/builder-scale.p) | [Relate pad dimensions to current](penta-help://topic/PENTA-mp-builder-gizmo) |
| [Model Builder bore](examples/multiphysics/model-builder/builder-perforated-plate/builder-perforated-plate.p) | [Refine a Boolean cut locally](penta-help://topic/PENTA-mp-builder-mesh) |
| [Model Builder wall](examples/multiphysics/model-builder/builder-layered-wall/builder-layered-wall.p) | [Match the flux across two materials](penta-help://topic/PENTA-mp-builder-physics) |
| [Two-part assembly](examples/multiphysics/model-builder/builder-assembly/builder-assembly.p) | [Identify and isolate two materials](penta-help://topic/PENTA-mp-builder-geometry) |
| [Heated sphere](examples/multiphysics/model-builder/builder-sphere/builder-sphere.p) | [Change a radius before meshing](penta-help://topic/PENTA-mp-builder-geometry) |
| [Model Builder conductor](examples/multiphysics/model-builder/builder-conducting-block/builder-conducting-block.p) | [Check the voltage drop in SI units](penta-help://topic/PENTA-mp-builder-physics) |
| [Model Builder strip](examples/multiphysics/model-builder/builder-joule-heating/builder-joule-heating.p) | [Couple electric losses to heat transfer](penta-help://topic/PENTA-mp-builder-physics) |
| [Model Builder thermal mode](examples/multiphysics/model-builder/builder-transient-heat/builder-transient-heat.p) | [Compare peak temperatures across saved frames](penta-help://topic/PENTA-mp-builder-results) |
| [Model Builder sweep](examples/multiphysics/model-builder/builder-load-sweep/builder-load-sweep.p) | [Vary the heat source in a slab](penta-help://topic/PENTA-mp-builder-results) |
| [Model Builder channel](examples/multiphysics/model-builder/builder-channel-flow/builder-channel-flow.p) | [Inspect the steady velocity profile](penta-help://topic/PENTA-mp-builder-results) |
| [Model Builder inlet](examples/multiphysics/model-builder/builder-pulse/builder-pulse.p) | [Track a time-dependent flow rate](penta-help://topic/PENTA-mp-builder-results) |
| [Model Builder beam](examples/multiphysics/model-builder/builder-solid-beam/builder-solid-beam.p) | [Balance the load and support reaction](penta-help://topic/PENTA-mp-builder-physics) |
| [Model Builder slice](examples/multiphysics/model-builder/builder-slice/builder-slice.p) | [Inspect the interior of a block](penta-help://topic/PENTA-mp-builder-mesh) |
| [Model Builder weak equation](examples/multiphysics/model-builder/builder-weak-equation/builder-weak-equation.p) | [Round trip the source for a Poisson problem](penta-help://topic/PENTA-mp-builder-source) |

### Heat transfer

| Project | What to check |
| --- | --- |
| [Multilayer slab](examples/multiphysics/heat-transfer/multilayer-slab/multilayer-slab.p) | [Predict the joint temperature](penta-help://topic/PENTA-mp-slab) of 310 K. |
| [Thermal contact](examples/multiphysics/heat-transfer/thermal-contact/thermal-contact.p) | Inspect the 15 K jump. |
| [Composite heat transfer](examples/multiphysics/heat-transfer/composite-heat-transfer/composite-heat-transfer.p) | [Heat a layered plate](penta-help://topic/PENTA-mp-physics). |
| [Composite thermal sphere](examples/multiphysics/heat-transfer/composite-thermal-sphere/composite-thermal-sphere.p) | [Assign fields to domains](penta-help://topic/PENTA-mp-domains) on a partitioned mesh. |
| [Anisotropic conduction](examples/multiphysics/heat-transfer/anisotropic-conduction/anisotropic-conduction.p) | [Rotate the heat flux with a symmetric tensor](penta-help://topic/PENTA-mp-weak-materials) |
| [Tabulated conductivity](examples/multiphysics/heat-transfer/tabulated-conductivity/tabulated-conductivity.p) | [Evaluate conductivity and its temperature derivative](penta-help://topic/PENTA-mp-weak-materials) |
| [Transient heat](examples/multiphysics/heat-transfer/transient-heat/transient-heat.p) | [Set heat capacity](penta-help://topic/PENTA-mp-transient-heat) and step through time. |
| [Adaptive heat transfer](examples/multiphysics/heat-transfer/adaptive-heat-transfer/adaptive-heat-transfer.p) | [Compare cooling with an analytical solution](penta-help://topic/PENTA-mp-adaptive). |

### Electricity and Joule heating

| Project | What to check |
| --- | --- |
| [Conducting block](examples/multiphysics/electricity/conducting-block/conducting-block.p) | A 1 V drop drives 5 mA. |
| [Multilayer conductor](examples/multiphysics/electricity/multilayer-conductor/multilayer-conductor.p) | [Check transfer across a joint](penta-help://topic/PENTA-mp-transfers). |
| [Parallel-plate capacitor](examples/multiphysics/electricity/plate-capacitor/plate-capacitor.p) | [Calculate capacitance](penta-help://topic/PENTA-mp-capacitor). |
| [Joule heating](examples/multiphysics/electricity/joule-heating/joule-heating.p) | Convert 20 mW to a uniform heat source. |
| [Nonuniform Joule heating](examples/multiphysics/electricity/nonuniform-joule/nonuniform-joule.p) | [Transfer local losses](penta-help://topic/PENTA-mp-joule) from voltage to temperature. |
| [Electrical busbar](examples/multiphysics/electricity/joule-busbar/joule-busbar.p) | [Balance heat and power](penta-help://topic/PENTA-mp-contact-power). |
| [Temperature-dependent resistor](examples/multiphysics/electricity/temperature-dependent-resistor/temperature-dependent-resistor.p) | [Track a warming resistor](penta-help://topic/PENTA-mp-feedback). |
| [Resistive contact heating](examples/multiphysics/electricity/resistive-contact-heating/resistive-contact-heating.p) | [Include contact losses](penta-help://topic/PENTA-mp-contact-power). |
| [Electrothermal feedback](examples/multiphysics/electricity/electrothermal-feedback/electrothermal-feedback.p) | Let temperature change the conductivity. |
| [Pulsed Joule heating](examples/multiphysics/electricity/pulsed-joule-heating/pulsed-joule-heating.p) | [Apply a timed electrical load](penta-help://topic/PENTA-mp-events). |

### Transport and reactions

| Project | What to check |
| --- | --- |
| [Nonlinear diffusion](examples/multiphysics/transport/nonlinear-diffusion/nonlinear-diffusion.p) | Check a field-dependent transport law. |
| [Coupled reaction and diffusion](examples/multiphysics/transport/coupled-reaction-diffusion/coupled-reaction-diffusion.p) | [Check two reacting fields](penta-help://topic/PENTA-mp-reactions). |
| [Transient reaction](examples/multiphysics/transport/transient-reaction/transient-reaction.p) | [Check BDF2 and saved frames](penta-help://topic/PENTA-mp-transient-reaction). |
| [Stiff reaction and diffusion](examples/multiphysics/transport/stiff-reaction-diffusion/stiff-reaction-diffusion.p) | [Inspect the internal time steps](penta-help://topic/PENTA-mp-diagnostics). |
| [Two-compartment diffusion](examples/multiphysics/transport/two-compartment-diffusion/two-compartment-diffusion.p) | [Measure concentrations and amounts](penta-help://topic/PENTA-mp-probes). |
| [Surface diffusion](examples/multiphysics/transport/surface-diffusion/surface-diffusion.p) | [Follow a field along a face](penta-help://topic/PENTA-mp-surface). |
| [Bulk and surface diffusion](examples/multiphysics/transport/bulk-surface-diffusion/bulk-surface-diffusion.p) | [Compare dissolved and bound amounts](penta-help://topic/PENTA-mp-weak-surface) |
| [Membrane exchange](examples/multiphysics/transport/membrane-exchange/membrane-exchange.p) | [Balance bulk and surface amounts](penta-help://topic/PENTA-mp-exchange). |
| [Selective membrane](examples/multiphysics/transport/selective-membrane/selective-membrane.p) | Compare the concentrations on opposite sides. |
| [Catalytic interface](examples/multiphysics/transport/catalytic-interface/catalytic-interface.p) | [Follow surface kinetics](penta-help://topic/PENTA-mp-kinetics). |
| [Core–shell particle](examples/multiphysics/transport/core-shell-particle/core-shell-particle.p) | Inspect the core and shell separately. |
| [Reactive chamber](examples/multiphysics/transport/reactive-chamber/reactive-chamber.p) | [Define a shared rate](penta-help://topic/PENTA-mp-chemistry). |

### Electrochemistry

| Project | What to check |
| --- | --- |
| [Nernst equilibrium](examples/multiphysics/electrochemistry/ion-equilibrium/ion-equilibrium.p) | [Check zero net current](penta-help://topic/PENTA-mp-ions) |
| [Selective ion diffusion](examples/multiphysics/electrochemistry/ion-membrane-diffusion/ion-membrane-diffusion.p) | [Measure a potential jump](penta-help://topic/PENTA-mp-ions) |
| [Electrical double layer](examples/multiphysics/electrochemistry/ion-double-layer/ion-double-layer.p) | [Compare equilibrium and charging](penta-help://topic/PENTA-mp-pnp) |
| [Electroosmotic channel](examples/multiphysics/electrochemistry/ion-electroosmosis/ion-electroosmosis.p) | [Check the slit velocity](penta-help://topic/PENTA-mp-pnp) |

### Membrane dynamics

| Project | What to check |
| --- | --- |
| [Passive membrane charging](examples/multiphysics/membrane-dynamics/membrane-passive/membrane-passive.p) | [Compare two RC time constants](penta-help://topic/PENTA-mp-patches) |
| [Voltage clamp](examples/multiphysics/membrane-dynamics/membrane-voltage-clamp/membrane-voltage-clamp.p) | [Separate capacitive and ionic currents](penta-help://topic/PENTA-mp-patches) |
| [Hodgkin–Huxley spike](examples/multiphysics/membrane-dynamics/membrane-action-potential/membrane-action-potential.p) | [Count spikes](penta-help://topic/PENTA-mp-channels) |
| [Markov channel](examples/multiphysics/membrane-dynamics/membrane-markov/membrane-markov.p) | [Check probability conservation](penta-help://topic/PENTA-mp-channels) |
| [Voltage clamp at a membrane](examples/multiphysics/membrane-dynamics/voltage-clamp-membrane/voltage-clamp-membrane.p) | [Track the response to a voltage switch](penta-help://topic/PENTA-mp-events). |
| [Voltage-gated membrane](examples/multiphysics/membrane-dynamics/voltage-gated-membrane/voltage-gated-membrane.p) | [Couple current to a gate](penta-help://topic/PENTA-mp-gating). |
| [Membrane DAE](examples/multiphysics/membrane-dynamics/membrane-dae/membrane-dae.p) | [Compare charging with the discrete recurrence](penta-help://topic/PENTA-mp-weak-dae) |

### Cell modelling

| Project | What to check |
| --- | --- |
| [Cell with nucleus](examples/multiphysics/cell-modelling/cell-with-nucleus/cell-with-nucleus.p) | [Model an internal membrane](penta-help://topic/PENTA-mp-internal). |
| [Branched cell with organelles](examples/multiphysics/cell-modelling/branched-cell-organelles/branched-cell-organelles.p) | Check the balance across several compartments. |
| [Nuclear calcium exchange](examples/multiphysics/cell-modelling/cell-nuclear-calcium/cell-nuclear-calcium.p) | [Track nuclear uptake](penta-help://topic/PENTA-mp-compartments) |
| [Branched cell kinetics](examples/multiphysics/cell-modelling/cell-branched-kinetics/cell-branched-kinetics.p) | [Map local channel activity](penta-help://topic/PENTA-mp-cell-electric) |
| [Intracellular and extracellular transport](examples/multiphysics/cell-modelling/cell-electrodiffusion/cell-electrodiffusion.p) | [Check charge and solute balances](penta-help://topic/PENTA-mp-cell-electric) |
| [Osmotic swelling](examples/multiphysics/cell-modelling/cell-osmotic-swelling/cell-osmotic-swelling.p) | [Relate strain, volume and gating](penta-help://topic/PENTA-mp-cell-swelling) |
| [Multiscale cell](examples/multiphysics/cell-modelling/multiscale-cell/multiscale-cell.p) | [Follow a 3D illustrative model at several time scales](penta-help://topic/PENTA-mp-adaptive). |
| [Adaptive nuclear transport](examples/multiphysics/cell-modelling/adaptive-nuclear-transport/adaptive-nuclear-transport.p) | [Track transport across compartments](penta-help://topic/PENTA-mp-replay). |
| [Curved nuclear transport](examples/multiphysics/cell-modelling/curved-nuclear-transport/curved-nuclear-transport.p) | [Inspect a surface gate](penta-help://topic/PENTA-mp-mixed). |
| [Adaptive branched cell](examples/multiphysics/cell-modelling/adaptive-branched-cell/adaptive-branched-cell.p) | [Refine a complex shape](penta-help://topic/PENTA-mp-refinement). |
| [Curved branched cell](examples/multiphysics/cell-modelling/curved-branched-cell/curved-branched-cell.p) | [Check the tracer inventory](penta-help://topic/PENTA-mp-curved). |
| [Deformable cell with a nucleus](examples/multiphysics/cell-modelling/deformable-cell-with-nucleus/deformable-cell-with-nucleus.p) | [Inspect a clipped volume](penta-help://topic/PENTA-mp-solid-results) with a stiff inclusion. |
| [Deforming cell](examples/multiphysics/cell-modelling/deforming-cell-transport/deforming-cell-transport.p) | [Check conservation across a deforming cell boundary](penta-help://topic/PENTA-mp-moving-transport) |
| [Perfusion](examples/multiphysics/cell-modelling/perfusion-around-branched-cell/perfusion-around-branched-cell.p) | [Measure tracer uptake at a fixed surface](penta-help://topic/PENTA-mp-flow-transport). |

### Solid mechanics

| Project | What to check |
| --- | --- |
| [Cantilever beam](examples/multiphysics/solid-mechanics/cantilever-beam/cantilever-beam.p) | [Check the tip deflection](penta-help://topic/PENTA-mp-solid) against beam theory. |
| [Perforated plate stress](examples/multiphysics/solid-mechanics/perforated-plate-stress/perforated-plate-stress.p) | [Measure stress concentration](penta-help://topic/PENTA-mp-solid) at the circular edge. |
| [Pressurised cylinder](examples/multiphysics/solid-mechanics/pressurised-cylinder/pressurised-cylinder.p) | [Apply internal pressure](penta-help://topic/PENTA-mp-solid-loads) to a quarter section. |
| [Pressurised spherical shell](examples/multiphysics/solid-mechanics/pressurised-spherical-shell/pressurised-spherical-shell.p) | [Use three symmetry planes](penta-help://topic/PENTA-mp-solid-loads) and compare radial motion. |
| [Composite elastic block](examples/multiphysics/solid-mechanics/composite-elastic-block/composite-elastic-block.p) | [Join two materials](penta-help://topic/PENTA-mp-solid-materials) with a common displacement. |
| [Nearly incompressible solid](examples/multiphysics/solid-mechanics/nearly-incompressible-solid/nearly-incompressible-solid.p) | [Inspect volumetric locking](penta-help://topic/PENTA-mp-solid-mixed) under bending. |
| [Hyperelastic compression](examples/multiphysics/solid-mechanics/hyperelastic-compression/hyperelastic-compression.p) | [Check the reaction](penta-help://topic/PENTA-mp-hyperelastic) against an [energy derivative](penta-help://topic/PENTA-mp-energy). |
| [Thermal expansion](examples/multiphysics/solid-mechanics/thermal-expansion/thermal-expansion.p) | [Compare free and restrained motion](penta-help://topic/PENTA-mp-solid-thermal) at 350 K. |
| [Bimetallic strip](examples/multiphysics/solid-mechanics/bimetallic-strip/bimetallic-strip.p) | [Animate the bend](penta-help://topic/PENTA-mp-solid-movie) as the temperature rises. |
| [Electrothermal actuator](examples/multiphysics/solid-mechanics/electrothermal-actuator/electrothermal-actuator.p) | [Link three fields](penta-help://topic/PENTA-mp-solid-thermal) and verify power and extension. |
| [Chemical swelling](examples/multiphysics/solid-mechanics/chemical-swelling/chemical-swelling.p) | [Drive strain with concentration](penta-help://topic/PENTA-mp-solid-swelling) and check a cubic displacement. |
| [Vibrating cantilever](examples/multiphysics/solid-mechanics/vibrating-cantilever/vibrating-cantilever.p) | [Track kinetic and strain energy](penta-help://topic/PENTA-mp-dynamics) |
| [Elastic membrane](examples/multiphysics/solid-mechanics/elastic-membrane/elastic-membrane.p) | [Find modes and a resonance peak](penta-help://topic/PENTA-mp-vibration) |
| [Stress relaxation](examples/multiphysics/solid-mechanics/viscoelastic-relaxation/viscoelastic-relaxation.p) | [Compare stored energy with exponential decay](penta-help://topic/PENTA-mp-dynamics) |

### Fluid flow

| Project | What to check |
| --- | --- |
| [Poiseuille flow](examples/multiphysics/fluid-flow/plane-poiseuille-flow/plane-poiseuille-flow.p) | [Check a quadratic profile and the pressure gradient in a channel](penta-help://topic/PENTA-mp-flow). |
| [Couette flow](examples/multiphysics/fluid-flow/couette-flow/couette-flow.p) | [Measure the friction force on a moving wall](penta-help://topic/PENTA-mp-flow-bc). |
| [Circular pipe](examples/multiphysics/fluid-flow/circular-pipe-flow/circular-pipe-flow.p) | [Recover the flow rate in a pipe with a curved wall](penta-help://topic/PENTA-mp-flow). |
| [Lid-driven cavity](examples/multiphysics/fluid-flow/lid-driven-cavity/lid-driven-cavity.p) | [Compare the primary vortex for creeping and inertial flow](penta-help://topic/PENTA-mp-flow-laminar). |
| [Cylinder drag and lift](examples/multiphysics/fluid-flow/flow-around-cylinder/flow-around-cylinder.p) | [Compare the integrated load with the DFG reference](penta-help://topic/PENTA-mp-flow-force). |
| [Flow around a sphere](examples/multiphysics/fluid-flow/flow-around-sphere/flow-around-sphere.p) | [Account for the finite outer radius in the drag estimate](penta-help://topic/PENTA-mp-flow-paths). |
| [Vortex shedding](examples/multiphysics/fluid-flow/transient-vortex-shedding/transient-vortex-shedding.p) | [Follow the wake and export a short movie](penta-help://topic/PENTA-mp-flow-time). |
| [Microfluidic mixer](examples/multiphysics/fluid-flow/microfluidic-mixer/microfluidic-mixer.p) | [Compare concentration profiles at two diffusivities](penta-help://topic/PENTA-mp-flow-transport). |
| [Microfluidic transport](examples/multiphysics/fluid-flow/microfluidic-transport/microfluidic-transport.p) | [Combine drift and flow](penta-help://topic/PENTA-mp-species). |
| [Heated microchannel](examples/multiphysics/fluid-flow/heated-microchannel/heated-microchannel.p) | [Compare outlet profiles at two inlet speeds](penta-help://topic/PENTA-mp-flow-heat). |
| [Natural convection](examples/multiphysics/fluid-flow/natural-convection-cavity/natural-convection-cavity.p) | [Measure the circulation driven by a temperature difference](penta-help://topic/PENTA-mp-flow-heat). |

### Moving meshes

| Project | What to check |
| --- | --- |
| [Piston](examples/multiphysics/moving-meshes/moving-piston/moving-piston.p) | [Check piston displacement and volume](penta-help://topic/PENTA-mp-moving-mesh) |
| [Deforming mesh](examples/multiphysics/moving-meshes/deforming-mesh/deforming-mesh.p) | [Inspect quality before and after refinement](penta-help://topic/PENTA-mp-moving-mesh) |
| [Oscillating cylinder](examples/multiphysics/moving-meshes/oscillating-cylinder/oscillating-cylinder.p) | [Follow a particle near a translating wall](penta-help://topic/PENTA-mp-ale) |

### Fluid–structure interaction

| Project | What to check |
| --- | --- |
| [Fluid loading](examples/multiphysics/fluid-structure-interaction/flow-induced-cell-deformation/flow-induced-cell-deformation.p) | [Apply fluid traction to a solid and measure its reaction](penta-help://topic/PENTA-mp-flow-solid). |
| [Compliant microchannel](examples/multiphysics/fluid-structure-interaction/compliant-microchannel/compliant-microchannel.p) | [Check deformation under known pressure](penta-help://topic/PENTA-mp-fsi) |
| [Pulsatile duct](examples/multiphysics/fluid-structure-interaction/pulsatile-elastic-tube/pulsatile-elastic-tube.p) | [Apply a pulse to an elastic duct roof](penta-help://topic/PENTA-mp-fsi) |
| [Turek–Hron FSI1](examples/multiphysics/fluid-structure-interaction/turek-hron-fsi1/turek-hron-fsi1.p) | [Measure the stationary beam deflection](penta-help://topic/PENTA-mp-benchmark) |
| [Turek–Hron FSI2](examples/multiphysics/fluid-structure-interaction/turek-hron-fsi2/turek-hron-fsi2.p) | [Inspect the first 6 ms of inlet acceleration](penta-help://topic/PENTA-mp-benchmark) |

### Algebra-valued fields

| Project | What to check |
| --- | --- |
| [Quaternion subdomains](examples/multiphysics/algebra-valued-fields/quaternion-subdomains/quaternion-subdomains.p) | [Couple quaternion coordinates](penta-help://topic/PENTA-mp-algebra). |
| [Quaternion reaction](examples/multiphysics/algebra-valued-fields/quaternion-weak-reaction/quaternion-weak-reaction.p) | [Distinguish left and right multiplication](penta-help://topic/PENTA-mp-weak-product) |
| [Adaptive quaternion diffusion](examples/multiphysics/algebra-valued-fields/adaptive-quaternion-diffusion/adaptive-quaternion-diffusion.p) | [Select an algebra coordinate](penta-help://topic/PENTA-mp-indicators). |
| [Quadratic quaternion diffusion](examples/multiphysics/algebra-valued-fields/quadratic-quaternion-diffusion/quadratic-quaternion-diffusion.p) | [Track a rotating field](penta-help://topic/PENTA-mp-orders). |
| [Quaternion transport](examples/multiphysics/algebra-valued-fields/algebra-valued-moving-domain/algebra-valued-moving-domain.p) | [Track all four quaternion inventories](penta-help://topic/PENTA-mp-moving-transport) |

### Mesh refinement

| Project | What to check |
| --- | --- |
| [Adaptive perforated plate](examples/multiphysics/mesh-refinement/adaptive-perforated-plate/adaptive-perforated-plate.p) | [Refine a plate near the hole](penta-help://topic/PENTA-mp-refinement). |
| [L-shaped domain](examples/multiphysics/mesh-refinement/l-shaped-domain/l-shaped-domain.p) | [Check mesh changes at the corner](penta-help://topic/PENTA-mp-spatial). |
| [Adaptive Joule heating](examples/multiphysics/mesh-refinement/adaptive-joule-heating/adaptive-joule-heating.p) | [Compare heat and electrical indicators](penta-help://topic/PENTA-mp-indicators). |
| [Adaptive capacitor](examples/multiphysics/mesh-refinement/adaptive-capacitor/adaptive-capacitor.p) | [Resolve the electric field](penta-help://topic/PENTA-mp-refinement). |
| [Multilayer interface](examples/multiphysics/mesh-refinement/multilayer-interface-refinement/multilayer-interface-refinement.p) | [Inspect a material boundary](penta-help://topic/PENTA-mp-indicators). |
| [Adaptive reaction and diffusion](examples/multiphysics/mesh-refinement/adaptive-reaction-diffusion/adaptive-reaction-diffusion.p) | [Repeat a transient on finer meshes](penta-help://topic/PENTA-mp-replay). |
| [Adaptive spherical shell](examples/multiphysics/mesh-refinement/adaptive-spherical-shell/adaptive-spherical-shell.p) | [Check a tetrahedral study](penta-help://topic/PENTA-mp-spatial). |
| [Quadratic heat transfer](examples/multiphysics/mesh-refinement/quadratic-heat-transfer/quadratic-heat-transfer.p) | [Check a parabolic profile](penta-help://topic/PENTA-mp-orders). |
| [Quadratic capacitor](examples/multiphysics/mesh-refinement/quadratic-capacitor/quadratic-capacitor.p) | [Verify an exact 3D potential](penta-help://topic/PENTA-mp-orders). |
| [Quadratic convergence](examples/multiphysics/mesh-refinement/quadratic-convergence/quadratic-convergence.p) | [Compare P1, P2 and hp](penta-help://topic/PENTA-mp-hp). |
| [Curved spherical shell](examples/multiphysics/mesh-refinement/curved-spherical-shell/curved-spherical-shell.p) | [Check radial conduction](penta-help://topic/PENTA-mp-curved). |
| [Curved cylinder](examples/multiphysics/mesh-refinement/curved-cylinder/curved-cylinder.p) | [Estimate current on the end cap](penta-help://topic/PENTA-mp-curved). |
| [Quadratic Joule heating](examples/multiphysics/mesh-refinement/quadratic-joule-heating/quadratic-joule-heating.p) | [Resolve nonlinear feedback](penta-help://topic/PENTA-mp-quadrature). |
| [Mixed-order reaction and diffusion](examples/multiphysics/mesh-refinement/mixed-order-reaction-diffusion/mixed-order-reaction-diffusion.p) | [Refine during conversion](penta-help://topic/PENTA-mp-remesh). |

### Study controls

| Project | What to check |
| --- | --- |
| [Stationary to transient](examples/multiphysics/study-controls/stationary-to-transient/stationary-to-transient.p) | [Start from an equilibrium](penta-help://topic/PENTA-mp-sequence). |
| [Consistent electrothermal start](examples/multiphysics/study-controls/consistent-electrothermal-start/consistent-electrothermal-start.p) | [Compute a starting potential before heating](penta-help://topic/PENTA-mp-initialisation). |
| [Threshold-controlled heater](examples/multiphysics/study-controls/threshold-controlled-heater/threshold-controlled-heater.p) | [Switch a heater at a target temperature](penta-help://topic/PENTA-mp-events). |
| [Conductivity sweep](examples/multiphysics/study-controls/conductivity-sweep/conductivity-sweep.p) | [Compare several material values](penta-help://topic/PENTA-mp-sweep). |
| [Cubic continuation](examples/multiphysics/study-controls/nonlinear-continuation/nonlinear-continuation.p) | [Reuse each equilibrium at the next load](penta-help://topic/PENTA-mp-weak-continuation) |
| [Simulation restart](examples/multiphysics/study-controls/simulation-restart/simulation-restart.p) | [Continue from a saved state](penta-help://topic/PENTA-mp-restart). |

### Equations and solvers

| Project | What to check |
| --- | --- |
| [General and coefficient form PDEs](examples/multiphysics/equations-and-solvers/general-and-coefficient-pde/general-and-coefficient-pde.p) | [Compare two formulations](penta-help://topic/PENTA-mp-forms). |
| [Weak Poisson](examples/multiphysics/equations-and-solvers/weak-poisson/weak-poisson.p) | [Test the sign of a distributed source](penta-help://topic/PENTA-mp-weak) |
| [Prescribed mean](examples/multiphysics/equations-and-solvers/global-mean-constraint/global-mean-constraint.p) | [Remove the constant ambiguity of a Neumann problem](penta-help://topic/PENTA-mp-global) |
| [Heat exchange](examples/multiphysics/equations-and-solvers/nonmatching-heat-exchange/nonmatching-heat-exchange.p) | [Conserve energy between independent meshes](penta-help://topic/PENTA-mp-weak-links) |
| [Nonlocal feedback](examples/multiphysics/equations-and-solvers/nonlocal-feedback/nonlocal-feedback.p) | [Connect separated regions through their means](penta-help://topic/PENTA-mp-weak-links) |
| [Matrix-free diffusion](examples/multiphysics/equations-and-solvers/matrix-free-diffusion/matrix-free-diffusion.p) | [Compare GMRES with and without multigrid](penta-help://topic/PENTA-mp-weak-solvers) |
| [Manufactured solution](examples/multiphysics/equations-and-solvers/manufactured-convergence/manufactured-convergence.p) | [Measure error, convergence and sensitivity](penta-help://topic/PENTA-mp-weak-verify) |

## Use a mesh from C++

Use `penta::mp_cellular` for the shared study interface in `penta/cell_host.hpp`. Choose `penta::mp_electrodiffusion` for ion profiles, `penta::mp_resolved_ions` for 3D PNP, `penta::mp_membrane` for capacitive patches and host kinetics, `penta::mp_cell_domain` for conducting compartments or `penta::mp_cell_motion` for swelling. See [native channel kinetics](penta-help://topic/PENTA-mp-cell-host).

Link `penta::mp_preview` to plan CAD operations from the model and attach material names to partitioned display surfaces. Supply the CAD engine in your host. See `penta/preview.hpp`.

The [transformation tools](penta-help://topic/PENTA-mp-builder-gizmo) use `penta::mp_gizmo` for drag calculations and `penta::mp_transform_edit` for the source edit. See `penta/gizmo.hpp` and `penta/transform_edit.hpp`. Link `penta::mp_model_file` for the `.pmp` reader and writer in `penta/model_file.hpp`. The standalone example `src/multiphysics/examples/transform_host.cpp` moves a parameterised shape and reopens the saved model.

Use `penta::mp_builder` and `penta/builder.hpp` for a model tree. `penta::mp::builder::parse` reads declarative source. `source` writes a checked sequence of steps. Neither function runs Studio. Link `penta::mp_builder_catalog` for presets and property descriptions, `penta::mp_scene` for mesh inspection and `penta::mp_builder_study` for study data. The headers are `penta/builder_catalog.hpp`, `penta/scene.hpp` and `penta/builder_study.hpp`. Try `src/multiphysics/examples/builder_host.cpp` to generate source from presets, prepare the mesh steps and refine a selection. A host supplies its own execution service and reads the resulting tables through `penta::mp::builder::Reader`.

In `src/multiphysics/examples/weak_host.cpp` a host supplies a mesh, a conductivity law and a manufactured solution. Link `penta::mp_weak_study` for time stepping and coupling. The independent targets `penta::mp_weak`, `penta::mp_coupling_map`, `penta::mp_nonlinear`, `penta::mp_material_laws` and `penta::mp_verification` expose the assembler, transfer maps, solver, material data and checks. The public headers have matching names without the `mp_` prefix.

The standalone `src/multiphysics/examples/motion_host.cpp` combines `penta::mp_moving_mesh`, `penta::mp_moving_transport`, `penta::mp_dynamics`, `penta::mp_ale_flow`, `penta::mp_fsi` and `penta::mp_motion_view`. Use the corresponding headers in `penta/` and the restart functions in `penta/moving_restart.hpp` and `penta/motion_restart.hpp`.

Use `penta::mp_flow` with `penta/flow.hpp` for a steady solve and `penta::mp_flow_bc` for constraints. Link `penta::mp_flow_time` for `solveFlowStudy` in `penta/flow_time.hpp`. The transport and feedback libraries are `penta::mp_flow_transport` and `penta::mp_flow_coupled`. For wall loads and traces use `penta::mp_fluid_structure` and `penta::mp_streamlines`. See `src/multiphysics/examples/flow_host.cpp`.

For solids, link `penta::mp_elasticity`, include `penta/mechanics.hpp` and pass a component and a `SolidStudy` to `penta::mp::solveSolid`. See `src/multiphysics/examples/solid_host.cpp`. Material evaluation uses `penta::mp_constitutive` with `penta::mp_tensor`, `penta::mp_stress`, `penta::mp_hyperelasticity` and `penta::mp_thermomechanics`. Constraints and the linear system use `penta::mp_mechanical_bc`, `penta::mp_incompressibility` and `penta::mp_block_solver`. For independent sampling, link `penta::mp_field_sampling` and include `penta/deformation.hpp`. The `penta::mp_deformation` library prepares display geometry.

Include `penta/mp.hpp` and link `penta::mp_fem` in a C++20 host. For a coupled system with a custom point law, see `penta/coupled.hpp` and `penta::mp::solveCoupled`. C++ connectivity is zero-based. Studio scripts use one-based indices. For time integration link `penta::mp_transient` and include `penta/evolution.hpp`. Call `compileTransient` then `solveTransient`. Use `penta::mp_surface` alone to extract a boundary mesh.

The `penta::mp_physics` library builds physical laws and `penta::mp_assembly` prepares coupled equations. For multi-domain systems, link `penta::mp_interface`, include `penta/interfaces.hpp` and call `penta::mp::solveDomains`. The native targets `penta::mp_domain`, `penta::mp_kinetics` and `penta::mp_observables` supply geometry, local kinetics and measurement operations.

In `penta/high_order.hpp`, `penta::mp::solveHigher` takes a `Discretization` with one order per declared field. Link `penta::mp_interface`. Host libraries for higher orders include `penta::mp_basis`, `penta::mp_spaces`, `penta::mp_quadrature`, `penta::mp_geometry` and `penta::mp_projection`. See [finite element spaces](penta-help://topic/PENTA-mp-orders) and [curved geometry](penta-help://topic/PENTA-mp-curved).

Use `penta::mp_adaptation` and `penta/adaptation.hpp` for `penta::mp::solveAdaptiveMesh`. The `penta::mp_sampling` library supplies `sampleSpace` and `probeSeries`. For a stationary goal, `penta::mp_goal` provides `penta::mp::dualEstimate` in `penta/goal.hpp`.

For mesh studies link `penta::mp_convergence`, include `penta/convergence.hpp` and call `penta::mp::solveConvergence`. The separate targets are `penta::mp_refinement`, `penta::mp_transfer` and `penta::mp_estimation`.

For adaptive integration with IDAS, see `penta/advanced.hpp`, `penta::mp_time`, `penta::mp_idas` and `penta::mp_events`. Use `penta::mp_studies` for parameter sweeps and `penta::mp_checkpoint` for state archives. See `src/multiphysics/examples/host.cpp`, `src/multiphysics/examples/transient_host.cpp` and the [modelling guide](docs/multiphysics-modelling.md).
)HELP")},
 {"PENTA-mp-components","Create Components and Named Selections","Toolboxes · Multiphysics Modelling · Create Components and Named Selections",QStringLiteral(R"HELP(
A [model](penta-help://topic/PENTA-command-mpmodel) holds named [components](penta-help://topic/PENTA-command-mpcomponent). Give each component a complete [cadmesh](penta-help://topic/PENTA-command-cadmesh) record of XY triangles or solid tetrahedra. A triangulated surface in space cannot fill a volume.

## Separate the interior from the exterior

Use [cadfragment](penta-help://topic/PENTA-command-cadfragment) to retain a shared interface between adjacent layers. Mesh them together. The following model is 2 mm long and has an internal joint at x = 1 mm.

```p
record slab=cadrectangle(0,0,2,1);
record left_part=cadrectangle(0,0,1,1);
record grid=cadmesh(cadfragment(slab,left_part),0.25);
record m=mpmodel("Layers");
m=mpcomponent(m,"part",grid,
    options(length_unit="mm",thickness=1,thickness_unit="mm"));
m=mpselect(m,"first","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"joint","interface");
matrix ids=mpindices(m,"joint");
display(cadgroups(grid,"interface"),ids);
```

Each update applies to the latest component. Finish its materials, fields and conditions before adding another. Use `options(component="part")` in a study to identify the component explicitly.

## Select by geometry or tag

[mpselect](penta-help://topic/PENTA-command-mpselect) stores a name. [mpindices](penta-help://topic/PENTA-command-mpindices) returns the matching one-based entity indices. Compare these with the original mesh.

| Kind | Selected entities |
| --- | --- |
| `"region"` | Cells supporting a material or a restricted field |
| `"boundary"` | Exterior edges in 2D or exterior triangles in 3D |
| `"interface"` | Shared edges or faces between regions |
| `"vertex"`, `"edge"` | Individual mesh vertices or unique edges |

A box lists minimum x, y, z followed by maximum x, y, z in the original mesh units. Every vertex of an entity must lie inside or on the box. Set both z bounds to zero for an XY mesh. Omitting the options selects all entities of that kind.

Use [cadgroups](penta-help://topic/PENTA-command-cadgroups) to inspect group IDs before using `options(tags=[1,2])`. For vertices and edges, tags identify one-based entities. The edge list consists of sorted, unique pairs of vertex indices in lexicographic order. When you supply a box and tags together, both tests must pass. Recheck tags and counts after a geometry edit or remesh. A boundary selection cannot describe the interior joint.
)HELP")},
 {"PENTA-mp-materials","Assign Materials, SI Units and Typed Fields","Toolboxes · Multiphysics Modelling · Assign Materials, SI Units and Typed Fields",QStringLiteral(R"HELP(
## Keep dimensions consistent

Declare the original length unit on the component. It defaults to metres. For 2D models, specify the out-of-plane thickness to obtain total power or current. The default thickness is 1 m. For 3D, the tetrahedra already include the full volume.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.25);
record m=mpmodel("Plate");
m=mpcomponent(m,"part",grid,
    options(length_unit="mm",thickness=1,thickness_unit="mm"));
m=mpselect(m,"bulk","region");
m=mpmaterial(m,"ceramic","bulk",
    options(conductivity=2,conductivity_unit="W/(m*K)",
            source=0,source_unit="W/m^3"));
m=mpproperty(m,"ceramic","density",2700,"kg/m^3");
m=mpfield(m,"T","heat");
assert(abs(mpconvert(1,"mm","m")-0.001)<1e-12);
```

[mpconvert](penta-help://topic/PENTA-command-mpconvert) converts between compatible units. A component already marked `length_unit="mm"` needs the original millimetre coordinates. Converting those coordinates first would scale them twice.

## Cover each cell once

Use [mpmaterial](penta-help://topic/PENTA-command-mpmaterial) on region selections. Assign exactly one material to every cell of the study. Supply a positive conductivity, or a symmetric positive definite conductivity tensor for directional transport. A volumetric source defaults to zero. Give each supplied quantity its unit.

| Quantity | Heat | Electric |
| --- | --- | --- |
| Field | K | V |
| Conductivity | W/(m*K) | S/m |
| Volumetric source | W/m^3 | A/m^3 |
| Inward flux | W/m^2 | A/m^2 |
| Surface conductance | W/(m^2*K) | S/m^2 |

[mpproperty](penta-help://topic/PENTA-command-mpproperty) adds a named quantity to a material. Conduction uses conductivity and source. Density alone leaves the stationary solution unchanged. Give a numeric constant or a [field-dependent expression](penta-help://topic/PENTA-mp-feedback) for a conductivity or source.

To reuse a material in two independent studies, add `thermal_conductivity` and `electrical_conductivity` with their respective units. Each study looks for its own property before falling back to `conductivity`. Likewise, `heat_source` and `current_source` take precedence over `source`. Use kelvin for absolute temperatures.

In a standard coupled study, a material formula reads coordinates, fields, gradients and named scalar constants in SI. Its **output** uses the unit supplied to `mpproperty`. For example, a constant `k_ref` of 5000 mW/(m*K) enters a formula as 5. If the formula returns `k_ref` unchanged, declare the output in `W/(m*K)`. Declaring it in milliwatts would apply the conversion a second time. Direct `mpequation` terms always return SI values. In a domain study use [mpparameter](penta-help://topic/PENTA-command-mpparameter) for a named constant in an expression.

## Choose a field

[mpfield](penta-help://topic/PENTA-command-mpfield) defaults to a real field over the entire region. For a [restricted region field](penta-help://topic/PENTA-mp-domains), set `selection` to the region name. For a [shared membrane](penta-help://topic/PENTA-mp-internal), set `location="interface"` with an interface selection. A transient study can also evolve an independent [surface field](penta-help://topic/PENTA-mp-surface) on a named exterior boundary.

For stationary heat, `initial=300` gives a starting guess in K. In a [transient study](penta-help://topic/PENTA-mp-transient-heat), the initial value is the physical starting state.

Uncoupled stationary linear conduction supports 1 to 64 independent real coordinates. Complex fields use two. A vector can use `options(type="vector",width=3)`. A tensor uses a square width. Algebra fields retain their algebra identity. Supply common data or one value per coordinate.

The stationary system solver accepts **16 real coordinates in total** for [coupled equations](penta-help://topic/PENTA-mp-reactions), nonlinear studies and components with equation terms, explicit couplings or material expressions. Include each receiving field's donor.

For a vector field named u, expressions can refer to `u_1`, `u_2` and their gradients, such as `u_1_x`. Use `coordinate=2` in `mpequation` to apply a term only to the second coordinate. Referencing `u_1` in that term couples the two equations.
)HELP")},
 {"PENTA-mp-heat","Solve Stationary Heat Conduction","Toolboxes · Multiphysics Modelling · Solve Stationary Heat Conduction",QStringLiteral(R"HELP(
## Heat a plate from one end

A 2 mm plate receives 60,000 W/m² at the left edge. The right edge stays at 290 K. The other edges are insulated. With thermal conductivity 2 W/(m·K), the expected temperature rise is 60,000 × 0.002 / 2 = 60 K. Look for 350 K at the heated edge.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.25);
record m=mpmodel("Heated plate");
m=mpcomponent(m,"part",grid,
    options(length_unit="mm",thickness=1,thickness_unit="mm"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"ceramic","bulk",
    options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","hot","flux",options(value=60000,unit="W/m^2"));
m=mpboundary(m,"T","cold","fixed",options(value=290,unit="K"));
record study=mpstudy(m,"T");
record sol=mpsolve(study);
display(min(sol.values),max(sol.values),sol.balance);
mpplot(sol);
```

## Choose an exterior condition

[mpboundary](penta-help://topic/PENTA-command-mpboundary) uses the field name, a boundary selection and a condition type. A face with no condition or [exchange](penta-help://topic/PENTA-mp-exchange) carries zero normal flux.

| Condition | Meaning |
| --- | --- |
| `"fixed"` | Prescribe temperature in K. This is a Dirichlet condition. |
| `"flux"` | Prescribe heat per area. Positive values enter the component. |
| `"insulated"` | Prevent heat transfer across the face. Omit the options. |
| `"robin"` | Give the ambient temperature and a heat transfer coefficient. |
| `"periodic"` | Match translated boundaries with the same facet mesh and opposite normals. Use `options(paired="other")` to name the partner. |

In this stationary conduction model each connected part needs a fixed value or a Robin condition with positive conductance. In a [transient insulated model](penta-help://topic/PENTA-mp-transient-heat), the initial state and heat capacity determine the temperature evolution. Assign a face at most once per field.

To model cooling at the right end, replace the fixed condition with `m=mpboundary(m,"T","cold","robin",options(value=290,unit="K",coefficient=4000,coefficient_unit="W/(m^2*K)"));`. The right edge must now sit 15 K above ambient to discharge the applied flux. Expect 305 K at the right and 365 K at the left.

For a resistance between two materials, define an [internal contact](penta-help://topic/PENTA-mp-slab) on their shared interface.
)HELP")},
 {"PENTA-mp-electric","Solve for Electrical Potential","Toolboxes · Multiphysics Modelling · Solve for Electrical Potential",QStringLiteral(R"HELP(
## Pass current through a block

The [conducting block](examples/multiphysics/electricity/conducting-block/conducting-block.p) has length 2 mm and cross-sectional area 1 mm². Apply 1 V to the left face and ground the right face. With electrical conductivity 10 S/m, a constant electric field of 500 V/m produces a current density of 5,000 A/m² in the positive x direction.

```p
record grid=cadmesh(cadbox(0,0,0,2,1,1),0.35);
record m=mpmodel("Conducting block");
m=mpcomponent(m,"part",grid,options(length_unit="mm"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"supply","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"ground","boundary",options(box=[2,0,0,2,1,1]));
m=mpmaterial(m,"conductor","bulk",
    options(conductivity=10,conductivity_unit="S/m"));
m=mpfield(m,"V","electric");
m=mpboundary(m,"V","supply","fixed",options(value=1,unit="V"));
m=mpboundary(m,"V","ground","fixed",options(value=0,unit="V"));
record study=mpstudy(m,"V",options(component="part"));
record sol=mpsolve(study);
display(sol.flux(1,1),sol.balance);
mpplot(sol);
```

## Check the units

Multiply the x component of current density by the area in square metres to obtain 0.005 A. The expected resistance is 1 / 0.005 = 200 ohms. The first cell represents the whole cross-section here because the analytical current density is uniform. In a general geometry, inspect reactions on a terminal to find the total current.

A prescribed current density uses `"flux"` in A/m² with positive current directed inward. A volumetric source uses A/m³. Grounding fixes the reference potential. This electrical study returns potential and current density. To predict a temperature rise, add a heat field and specify how it receives power.

## Transfer electrical power to a heat study

The [Joule heating project](examples/multiphysics/electricity/joule-heating/joule-heating.p) sums the electrical reactions at the supply terminal. Multiplying this current by the voltage drop gives power in watts. Divide by the volume to obtain a uniform heat source in W/m³, then add the material property `heat_source` and create a second study for temperature. Check that the local loss in every cell agrees with that uniform value. This one-way calculation assumes a uniform conductor with constant properties. For a varying current density, use [spatial Joule heating](penta-help://topic/PENTA-mp-joule) to transfer the local loss.
)HELP")},
 {"PENTA-mp-results","Plot Results and Check Flux Balance","Toolboxes · Multiphysics Modelling · Plot Results and Check Flux Balance",QStringLiteral(R"HELP(
## Solve the selected field

Create a stationary study with [mpstudy](penta-help://topic/PENTA-command-mpstudy). For example, `record study=mpstudy(m,"T",options(component="part",tolerance=1e-10,max_iterations=5000));` selects the temperature in the component called part. Use `record sol=mpsolve(study);` to [solve](penta-help://topic/PENTA-command-mpsolve) it. Rebuild the study after changing the model.

Use [mpplot](penta-help://topic/PENTA-command-mpplot) to display the field. For a field with several coordinates, `mpplot(sol,options(coordinate=1));` selects the first real coordinate. Give the figure a title with the field unit.

For a [transient result](penta-help://topic/PENTA-mp-transient-reaction), use `times` and `samples` to inspect earlier frames. The usual field values describe the final time.

For a study of `"V,T"`, the main result exposes the first field, V. Extract T with `record temp=mpresult(sol,"T");` or use `mpplot(sol,options(field="T"));` to plot it directly. [mpresult](penta-help://topic/PENTA-command-mpresult) selects an existing result without solving again. Inspect `temp.sources` for the cell averages and `temp.integral` for the integrated volume source, in watts for a heat field. Use `temp.joule_power` to include both electrical volume losses and [contact heating](penta-help://topic/PENTA-mp-contact-power) in a domain heat study.

| Result | How to read it |
| --- | --- |
| `sol.points`, `sol.cells` | Coordinates in metres and one-based cell connectivity for this solution |
| `sol.values` | Nodal values in the field unit, such as K or V |
| `sol.flux` | Cell flux vector, including any added flux in the equation |
| `sol.face_flux` | On the higher-order path for a scalar volume field, outward flux integrated over each cell face. Column `j` refers to the face opposite local corner `j`. |
| `sol.measure` | Volume in m³, including thickness for a planar model |
| `sol.reactions` | Supplies at prescribed degrees of freedom, in W for heat or A for electricity |
| `sol.balance` | Signed net supply from sources, boundary loads and reactions |
| `sol.converged`, `sol.iterations`, `sol.residual` | Iterative solver status, work and remaining linear equation error |

## Check the physics separately

1. Check the residual and convergence. A small residual tells you that the assembled equations were solved accurately.
2. Compare the net balance with the magnitude of the incoming supply. The [heated plate](penta-help://topic/PENTA-mp-heat) receives 60,000 W/m² over 1 mm², or 0.06 W. The cold end must remove that power. The signed sum should be close to zero.
3. Halve the target mesh size. Rebuild the selections and compare temperatures, potentials and total transfer. A wrong length unit can give an excellent residual and the wrong current.

At finite contact resistance, two solution points can have the same position and different values. Keep the returned connectivity when [checking the joint](penta-help://topic/PENTA-mp-slab). Combining those points would hide the jump.
)HELP")},
 {"PENTA-mp-slab","Check a Multilayer Slab and Thermal Contact","Toolboxes · Multiphysics Modelling · Check a Multilayer Slab and Thermal Contact",QStringLiteral(R"HELP(
## Predict the interface temperature

In the [multilayer slab](examples/multiphysics/heat-transfer/multilayer-slab/multilayer-slab.p), each layer is 1 mm long. Their conductivities are 2 and 4 W/(m·K). With insulated sides and no internal generation, the same heat flux crosses both layers. Divide the temperature difference by the sum of the two resistances per unit area.

```p
record slab=cadrectangle(0,0,2,1);
record layer=cadrectangle(0,0,1,1);
record grid=cadmesh(cadfragment(slab,layer),0.25);
record m=mpmodel("Slab");
m=mpcomponent(m,"part",grid,
    options(length_unit="mm",thickness=1,thickness_unit="mm"));
m=mpselect(m,"first","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"second","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[2,0,0,2,1,0]));
m=mpselect(m,"joint","interface");
m=mpmaterial(m,"layer_a","first",
    options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpmaterial(m,"layer_b","second",
    options(conductivity=4,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","hot","fixed",options(value=350,unit="K"));
m=mpboundary(m,"T","cold","fixed",options(value=290,unit="K"));
m=mpinterface(m,"T","joint","continuity");
record study=mpstudy(m,"T");
record sol=mpsolve(study);
real expected=(350-290)/(0.001/2+0.001/4);
assert(abs(sol.flux(1,1)/expected-1)<1e-5);
display("Computed flux (W/m^2)",sol.flux(1,1));
display("Predicted temperature left of the joint (K)",350-expected*0.001/2);
mpplot(sol);
```

The heat flux is 80,000 W/m². The first layer drops 40 K and the second drops 20 K. Both meet at 310 K. A cross-section of 1 mm² carries 0.08 W.

## Introduce a contact resistance

The [thermal contact project](examples/multiphysics/heat-transfer/thermal-contact/thermal-contact.p) uses a 3D block with the same dimensions. To try finite contact in the planar script, replace its [mpinterface](penta-help://topic/PENTA-command-mpinterface) line with `m=mpinterface(m,"T","joint","contact",options(coefficient=4000,coefficient_unit="W/(m^2*K)"));` and add `1/4000` to the denominator of `expected`.

| Interface | Flux (W/m²) | Left side (K) | Right side (K) |
| --- | --- | --- | --- |
| Perfect continuity | 80,000 | 310 | 310 |
| Finite contact | 60,000 | 320 | 305 |

At finite conductance, the 15 K jump times 4,000 W/(m²·K) gives the same flux as either layer. Inspect both sides at x = 0.001 m in `sol.points`. The two temperatures belong to distinct degrees of freedom.
)HELP")},
 {"PENTA-mp-equations","Define a Nonlinear Diffusion Equation","Toolboxes · Multiphysics Modelling · Define a Nonlinear Diffusion Equation",QStringLiteral(R"HELP(
## Check a known solution

A stationary equation balances the divergence of a physical flux with a volume source. For a scalar u the flux is minus the diffusion coefficient times the gradient of u, plus any flux terms you supply. Here u is dimensionless, diffusion is in m²/s, the added flux is in m/s and the source is in 1/s.

Set u = 1 on the left and u = 2 on the right of a unit square. Try the profile u = 1 + x with diffusion 1 + u and an added x flux of 0.1u. The total x flux is −1 − 0.9u. Its derivative is −0.9, so a constant source of −0.9 gives an independent check.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.15);
record m=mpmodel("Nonlinear diffusion");
m=mpcomponent(m,"part",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"film","bulk");
m=mpfield(m,"u","equation",options(unit="1",source_unit="1/s",initial=1.5));
m=mpequation(m,"u",options(diffusion="1+u",source="-0.9",flux_x="0.1*u"));
m=mpboundary(m,"u","left","fixed",options(value=1,unit="1"));
m=mpboundary(m,"u","right","fixed",options(value=2,unit="1"));
record study=mpstudy(m,"u",options(coupling="fully_coupled",jacobian="automatic"));
record sol=mpsolve(study);
matrix points=sol.points;
matrix values=sol.values;
matrix error_max=max(abs(values(:,1)-(1+points(:,1))));
display("Maximum nodal error",error_max(1));
mpplot(sol);
```

## Write a coefficient or source

[mpequation](penta-help://topic/PENTA-command-mpequation) accepts optional expressions. `diffusion` replaces the isotropic material coefficient. `source` replaces the material source. `flux_x`, `flux_y` and, in 3D, `flux_z` add to the flux. Use `material="film"` to limit a law to one material.

Use real numbers, field names, position and gradients. Coordinates `x` and `y` are in metres even for a mesh in mm. The symbols `z` and `u_z` require a 3D mesh. For a field called u, `u_x` and `u_y` are its spatial derivatives. The expression compiler accepts arithmetic with `+`, `-`, `*`, `/`, `^` and functions `exp`, `sin`, `cos`, `sqrt` and `log`.

Each `mpequation` expression takes numerical SI inputs and returns an SI result. The compiler does not infer dimensions within the formula. Keep bulk diffusion positive and check the domain of each function and its derivative at the initial guess. [Transient equations](penta-help://topic/PENTA-mp-transient-reaction) can also use `t` in seconds. Powers associate to the right and `-x^2` means `-(x^2)`.

A simple native real function can also supply a law. Define `native function real transport(real u){return 1+u;}` before the example and replace `diffusion="1+u"` with `diffusion=@transport`. Parameters bind by name to the available point variables or scalar material constants. Use explicit real parameters and one scalar return expression. Avoid captured variables and calls to other user functions.

Native laws in `mpequation` and `mpproperty` support scalar arithmetic, parentheses, powers and the functions `sin`, `cos`, `exp`, `log`, `sqrt`, `tanh`, `sinh` and `cosh`. String expressions also support functions such as `atan2` and `hypot`. The name `pi` denotes the mathematical constant in strings. Choose another name for a parameter.

See [nonlinear diffusion](examples/multiphysics/transport/nonlinear-diffusion/nonlinear-diffusion.p).
)HELP")},
 {"PENTA-mp-reactions","Couple Reaction and Diffusion Equations","Toolboxes · Multiphysics Modelling · Couple Reaction and Diffusion Equations",QStringLiteral(R"HELP(
## Exchange between two fields

A unit square holds two dimensionless fields, u and v. Both diffuse at 1 m²/s. A local reaction transfers u to v when u exceeds v, and reverses when v exceeds u. The rate constant is 1/s. The two sources sum to zero at every position.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.15);
record m=mpmodel("Exchange");
m=mpcomponent(m,"part",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"rim","boundary");
m=mpmaterial(m,"film","bulk");
m=mpfield(m,"u","equation",options(unit="1",source_unit="1/s",initial=1));
m=mpfield(m,"v","equation",options(unit="1",source_unit="1/s",initial=0));
m=mpequation(m,"u",options(diffusion="1",source="v-u"));
m=mpequation(m,"v",options(diffusion="1",source="u-v"));
m=mpboundary(m,"u","rim","fixed",options(value=1,unit="1"));
m=mpboundary(m,"v","rim","fixed",options(value=0,unit="1"));
record study=mpstudy(m,"u,v",
    options(coupling="fully_coupled",jacobian="automatic",tolerance=1e-9));
record sol=mpsolve(study);
record first=mpresult(sol,"u");
record second=mpresult(sol,"v");
matrix total=first.values+second.values;
matrix error_max=max(abs(total-1));
display("Largest error in u+v",error_max(1));
display("Net reaction",first.integral+second.integral);
mpplot(sol,options(field="v"));
```

## Why the sum stays at one

Adding the two equations cancels their reaction terms. The sum diffuses with no source and has boundary value one. Its exact value is one throughout the square. Compare the largest nodal error with the solver tolerance, then check that the two source integrals cancel.

The comma-separated field list `"u,v"` names two scalar unknowns. Each source refers to the other field, so both directions matter. The expressions establish those dependencies directly. Use a [fully coupled or segregated study](penta-help://topic/PENTA-mp-feedback) for this feedback loop.

[Open the coupled reaction and diffusion project](examples/multiphysics/transport/coupled-reaction-diffusion/coupled-reaction-diffusion.p).
)HELP")},
 {"PENTA-mp-joule","Transfer Spatial Joule Heating","Toolboxes · Multiphysics Modelling · Transfer Spatial Joule Heating",QStringLiteral(R"HELP(
## Predict the power first

This strip has a 2 V drop over 2 mm. An electrical conductivity of 10 S/m gives a current density of 10,000 A/m². The cross-section is 1 mm², so the strip carries 10 mA and dissipates 0.02 W.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.15);
record m=mpmodel("Local heating");
m=mpcomponent(m,"strip",grid,
    options(length_unit="mm",thickness=1,thickness_unit="mm"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"film","bulk");
m=mpproperty(m,"film","electrical_conductivity",10,"S/m");
m=mpproperty(m,"film","thermal_conductivity",2,"W/(m*K)");
m=mpfield(m,"V","electric");
m=mpfield(m,"T","heat",options(initial=300));
m=mpboundary(m,"V","left","fixed",options(value=2,unit="V"));
m=mpboundary(m,"V","right","fixed",options(value=0,unit="V"));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
m=mpcouple(m,"joule_heating","V","T");
record study=mpstudy(m,"V,T",options(coupling="one_way"));
record sol=mpsolve(study);
record temp=mpresult(sol,"T");
display("Generated power (W)",temp.integral);
display("Cell sources (W/m^3)",min(temp.sources),max(temp.sources));
mpplot(sol,options(field="T"));
```

## Check the transfer

[mpcouple](penta-help://topic/PENTA-command-mpcouple) adds the negative dot product of electrical current density and the potential gradient to the heat source. The order `"V,T"` lets the voltage solve supply local power to the temperature solve. This shared-field study computes volume dissipation. For electrical power released at a joint, connect distinct potential fields in a [domain study with contact heating](penta-help://topic/PENTA-mp-contact-power).

Here each cell should receive about 10 million W/m³ and the integrated power should approach 0.02 W. The uniform strip has an analytical peak of 302.5 K. Refine the mesh to check the peak. Adding a second uniform source for the same power would count it twice.

Use the [nonuniform Joule heating project](examples/multiphysics/electricity/nonuniform-joule/nonuniform-joule.p) to see why a single power divided by volume can hide a local hot spot. To make conductivity depend on temperature, continue with [electrothermal feedback](penta-help://topic/PENTA-mp-feedback).
)HELP")},
 {"PENTA-mp-feedback","Solve Electrothermal Feedback","Toolboxes · Multiphysics Modelling · Solve Electrothermal Feedback",QStringLiteral(R"HELP(
## Let temperature change the current

Start with the [spatial Joule heating script](penta-help://topic/PENTA-mp-joule). Keep the thermal conductivity and replace the line defining electrical conductivity with `m=mpproperty(m,"film","electrical_conductivity","10/(1+0.002*(T-300))","S/m");`. At 300 K the conductivity is 10 S/m. Heating the film lowers the conductivity. The potential field now depends on temperature as well as the applied voltage.

The expression establishes the dependency on T. To check that the conductivity law actually uses T, add `m=mpcouple(m,"temperature_feedback","T","V");` after the Joule heating definition. This optional check does not supply a conductivity law.

Replace the study line with `record study=mpstudy(m,"V,T",options(coupling="fully_coupled",jacobian="automatic",tolerance=1e-9,absolute_tolerance=1e-12,max_iterations=40,relaxation=1));`. Rebuild the model and solve it from the start. Compare the integrated heat and the maximum temperature with the constant-conductivity strip.

## Choose the stationary coupling method

| Method | Use |
| --- | --- |
| `"one_way"` | Solve the listed fields in order. Each field may depend on earlier fields. Feedback and reversed dependencies are rejected. |
| `"segregated"` | Update one field at a time and repeat the sequence. Try a smaller relaxation factor if successive updates oscillate. |
| `"fully_coupled"` | Solve for the fields together. Automatic differentiation includes cross-field derivatives in the Jacobian. |

Transient studies use fully coupled Newton iterations at each time step. See [transient heat](penta-help://topic/PENTA-mp-transient-heat) for the difference between time steps and nonlinear iterations.

## Read the iteration history

Read `sol.iterations` alongside `sol.history`, which records scaled residual norms beginning with the initial guess. If field residuals have very different magnitudes, use `scales` to set a positive residual scale per equation in study order. `sol.backtracks` counts reductions of the trial step. If progress stalls, inspect the initial fields, units and expression denominators before increasing `max_iterations` or `max_backtracks`. Compare a converged segregated result with the fully coupled result on the same mesh.

[Open the electrothermal feedback project](examples/multiphysics/electricity/electrothermal-feedback/electrothermal-feedback.p). These iterations seek a stationary solution. They have no physical time step.
)HELP")},
 {"PENTA-mp-transient-heat","Solve Transient Heat Conduction","Toolboxes · Multiphysics Modelling · Solve Transient Heat Conduction",QStringLiteral(R"HELP(
## Predict the warming rate

A uniformly heated, insulated plate starts at 300 K. Divide the source of 2,000,000 W/m³ by the volumetric heat capacity of 1,000,000 J/(m³·K). The plate warms by 2 K each second, so expect 302 K after one second.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record m=mpmodel("Insulated plate");
m=mpcomponent(m,"plate",grid);
m=mpselect(m,"bulk","region");
m=mpmaterial(m,"solid","bulk",
    options(conductivity=2,conductivity_unit="W/(m*K)",
            source=2e6,source_unit="W/m^3"));
m=mpfield(m,"T","heat",options(initial=300,
    capacity=1e6,capacity_unit="J/(m^3*K)"));
record study=mpstudy(m,"T",options(type="transient",
    start_time=0,end_time=1,step=0.25,method="backward_euler",save_every=2));
record sol=mpsolve(study);
display("Times (s)",sol.times);
display("Final range (K)",min(sol.values),max(sol.values));
mpplot(sol,options(frame=2));
```

## Set storage and initial values

Capacity multiplies the time derivative of a field. Supply a capacity and its unit for heat and equation fields. For a volume field, a constant material property such as `u_capacity` for u overrides the field value. For temperature, multiply density by specific heat to get volumetric heat capacity.

At least one field must have positive capacity. In this study a surface field needs positive capacity. A volume field with zero capacity adjusts quasi-statically and needs a reference condition on each disconnected part.

Electric potential defaults to zero capacity. Use an initial number or a position and time expression, such as `initial="300+2*x"`. Coordinates are in metres and `t` is in seconds.

## Set the clock

For fixed steps, [mpstudy](penta-help://topic/PENTA-command-mpstudy) requires `end_time` and a positive `step` for `type="transient"`. For [adaptive BDF](penta-help://topic/PENTA-mp-adaptive), omit `step` and specify tolerances. The start time defaults to zero. The fixed-step solver uses uniform steps no larger than the requested step to reach the end time. `max_steps` caps the number of time steps and defaults to 10,000. Each step uses a fully coupled Newton solve. The nonlinear iteration limit applies within a step.

Backward Euler is the default. Here four steps give three saved frames at 0, 0.5 and 1 s. The plot shows the second frame at 301 K. Compare the [transient heat project](examples/multiphysics/heat-transfer/transient-heat/transient-heat.p) and the [BDF2 example](penta-help://topic/PENTA-mp-transient-reaction).
)HELP")},
 {"PENTA-mp-transient-reaction","Track a Transient Reaction and Saved Frames","Toolboxes · Multiphysics Modelling · Track a Transient Reaction and Saved Frames",QStringLiteral(R"HELP(
## Compare with an exact transient

Start a dimensionless field at one and apply the time-dependent source `t-u` in 1/s. Uniform initial data and zero normal flux keep the field spatially uniform. The equation reduces to du/dt = t − u, with solution u(t) = t − 1 + 2 exp(−t) when t is expressed in seconds.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record m=mpmodel("Transient reaction");
m=mpcomponent(m,"part",grid);
m=mpselect(m,"bulk","region");
m=mpmaterial(m,"medium","bulk");
m=mpfield(m,"u","equation",options(unit="1",source_unit="1/s",
    initial=1,capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.1",source="t-u"));
record study=mpstudy(m,"u",options(type="transient",start_time=0,
    end_time=1,step=0.05,method="bdf2",save_every=2,max_steps=10000));
record sol=mpsolve(study);
display(sol.method,sol.steps,sol.times);
display("Final time and error",sol.time,abs(sol.values(1,1)-2*exp(-1)));
display("First node at frame 2",sol.samples(1,2));
mpplot(sol,options(field="u",frame=2));
```

BDF2 uses backward Euler for the first step, then a second-order backward difference. Expect a final value close to 0.735759. Halve `step` and compare the final error. Keep `end_time` unchanged.

## Distinguish steps from frames

The default `save_every=1` saves every step. The initial and final frames are always included. Increase `save_every` if the run would exceed 10,000 saved frames or the sample matrix limit. This example takes 20 steps and saves 11 frames, so frame 2 corresponds to 0.1 s. Changing `save_every` changes the retained output. It leaves the integration step unchanged.

| Result | Meaning |
| --- | --- |
| `sol.method`, `sol.steps` | Time method and number of integration steps |
| `sol.times` | Column of saved times in seconds |
| `sol.samples` | One row per solution point, with one block of field coordinates per saved frame |
| `sol.time`, `sol.values` | Final time and final nodal values |
| `sol.step_iterations`, `sol.step_backtracks` | Newton iterations and backtracking counts for saved steps |

For a field of width w, frame n occupies columns (n − 1)w + 1 through nw. [mpplot](penta-help://topic/PENTA-command-mpplot) takes a one-based frame number. Omit `frame` to plot the final field.

[Open the transient reaction project](examples/multiphysics/transport/transient-reaction/transient-reaction.p).
)HELP")},
 {"PENTA-mp-exchange","Check Bulk and Surface Membrane Exchange","Toolboxes · Multiphysics Modelling · Check Bulk and Surface Membrane Exchange",QStringLiteral(R"HELP(
## Follow a conserved amount

A unit square represents a layer 1 m thick. The bulk concentration u starts at 1 mol/m³, giving 1 mol in total. The wall concentration s starts at 0 mol/m². A positive exchange rate removes material from the bulk and adds the same amount to the wall.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record m=mpmodel("Membrane");
m=mpcomponent(m,"part",grid,options(thickness=1,thickness_unit="m"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"wall","boundary");
m=mpmaterial(m,"medium","bulk");
m=mpfield(m,"u","equation",options(unit="mol/m^3",source_unit="mol/(m^3*s)",
    initial=1,capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.1"));
m=mpfield(m,"s","equation",options(location="boundary",selection="wall",
    unit="mol/m^2",source_unit="mol/(m^2*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpexchange(m,"u","s","0.4*u-0.1*s","mol/(m^2*s)");
record study=mpstudy(m,"u,s",options(type="transient",
    end_time=1,step=0.05,method="bdf2",save_every=2));
record sol=mpsolve(study);
record bulk=mpresult(sol,"u");
record wall=mpresult(sol,"s");
display("Total amount (mol)",bulk.stored+wall.stored);
display("Net exchange (mol/s)",bulk.exchange+wall.exchange);
display("Wall balance defects",wall.balance_history);
```

## Check both signs

[mpexchange](penta-help://topic/PENTA-command-mpexchange) takes the bulk field, the surface field, a rate law and the unit of transfer per area per second. Here `u` in the law is the bulk value at the wall. The coefficient 0.4 has units m/s and 0.1 has units 1/s. A negative rate returns material to the bulk. Supply a string expression or a [native scalar law](penta-help://topic/PENTA-mp-equations). Each surface can exchange with one scalar volume field. Include both fields of that link in the same study.

List volume fields before surface fields in the study. Use [mpresult](penta-help://topic/PENTA-command-mpresult) to inspect each field. The matrices below have one row per saved time and one column per field coordinate.

| Result | Expected behaviour |
| --- | --- |
| `stored` | The two amounts add to 1 mol at every saved time. |
| `exchange` | Rates are positive inward for each field. Their sum should be near zero. |
| `balance_history` | Compare each balance defect with the scale of the rates. The initial entry is zero because there is no preceding time step. |

Here the wall obeys a local surface ODE. To move material along the wall, add [surface diffusion](penta-help://topic/PENTA-mp-surface). See the [membrane exchange project](examples/multiphysics/transport/membrane-exchange/membrane-exchange.p).
)HELP")},
 {"PENTA-mp-surface","Solve Surface Diffusion on a Selected Face","Toolboxes · Multiphysics Modelling · Solve Surface Diffusion on a Selected Face",QStringLiteral(R"HELP(
## Restrict a field to the top of a cube

Select the exterior triangles at z = 1 m. The field s has its own values on those triangles. The volume field u stays uniform and supplies no material to the surface. This separates tangential diffusion from [bulk and surface exchange](penta-help://topic/PENTA-mp-exchange).

```p
record grid=cadmesh(cadbox(0,0,0,1,1,1),0.3);
record m=mpmodel("Surface diffusion");
m=mpcomponent(m,"cube",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"top","boundary",options(box=[0,0,1,1,1,1]));
m=mpmaterial(m,"medium","bulk");
m=mpfield(m,"u","equation",options(unit="mol/m^3",source_unit="mol/(m^3*s)",
    initial=1,capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.1"));
m=mpfield(m,"s","equation",options(location="boundary",selection="top",
    unit="mol/m^2",source_unit="mol/(m^2*s)",initial="1+0.5*cos(pi*x)",
    capacity=1,capacity_unit="1"));
m=mpequation(m,"s",options(diffusion="0.01"));
record study=mpstudy(m,"u,s",options(type="transient",
    end_time=1,step=0.1,save_every=5));
record sol=mpsolve(study);
record top=mpresult(sol,"s");
display(top.location,top.times,top.stored);
display("Final concentration range",min(top.values),max(top.values));
mpplot(sol,options(field="s",frame=2));
```

## Interpret the smoothing

The initial concentration ranges from 0.5 to 1.5 mol/m². Diffusion along the face reduces the variation. With no source or exchange, the stored surface amount should stay close to its initial value. Compare the first and last entries of `top.stored`. Plot frames 1 and 3 to see how the endpoints change.

In this exterior problem, include at least one volume field. A standard transient study accepts up to 16 real coordinates in total, including surfaces. Define each exterior surface unknown as a scalar equation on a named boundary. For a shared face see [internal membranes](penta-help://topic/PENTA-mp-internal). The surface has a no-flux rim. Apply `mpboundary` only to volume fields.

Use a constant nonnegative SI expression for tangential diffusion. It defaults to zero. A surface source can use its own value, volume fields evaluated on the boundary, position and time.

To add decay, replace the surface equation with `m=mpequation(m,"s",options(diffusion="0.01",source="-0.2*s"));`. The amount now decreases. Compare with the [surface diffusion project](examples/multiphysics/transport/surface-diffusion/surface-diffusion.p).
)HELP")},
 {"PENTA-mp-domains","Assign Fields to Separate Domains","Toolboxes · Multiphysics Modelling · Assign Fields to Separate Domains",QStringLiteral(R"HELP(
A material sets properties such as conductivity. A field selection says where an unknown exists. The distinction matters when two adjoining parts can have different temperatures at the very same point.

## Insulate two neighbouring solids

Both layers are 1 m long. Their outside ends stay at 330 K and 290 K. Each has its own scalar temperature and there is no transfer across the internal joint. Run the whole block.

```p
record grid=cadmesh(cadfragment(cadrectangle(0,0,2,1),
    cadrectangle(0,0,1,1)),0.25);
record m=mpmodel("Two layers");
m=mpcomponent(m,"part",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"joint","interface");
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"first","left",options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpmaterial(m,"second","right",options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpfield(m,"Ta","heat",options(selection="left",initial=320));
m=mpfield(m,"Tb","heat",options(selection="right",initial=300));
m=mpboundary(m,"Ta","hot","fixed",options(value=330,unit="K"));
m=mpboundary(m,"Tb","cold","fixed",options(value=290,unit="K"));
record a=mpsolve(mpstudy(m,"Ta,Tb",options(type="domains")));
record b=mpresult(a,"Tb");
display("Volumes",a.measure,b.measure);
display("Mean temperatures",mpaverage(a),mpaverage(b));
assert(abs(mpaverage(a)-330)<1e-6 && abs(mpaverage(b)-290)<1e-6);
```

Each layer has volume 1 m³. Its temperature is constant, since the only boundary exchanging heat is its fixed end. Both meshes contain points on the joint, but those points belong to separate fields. Use each result's own `points` and `cells`.

## Choose how to treat the joint

| Physical model | Declaration |
| --- | --- |
| One continuous temperature | One unrestricted `mpfield` across both materials |
| One field with finite contact conductance | [mpinterface](penta-help://topic/PENTA-command-mpinterface) in a standard study |
| Distinct fields on either side | Set `selection` in each [mpfield](penta-help://topic/PENTA-command-mpfield), then define [two-sided transfer](penta-help://topic/PENTA-mp-transfers) if needed |
| A third state stored on the joint | Add an [internal membrane](penta-help://topic/PENTA-mp-internal) |

Assign a material to each cell exactly once. A field selection can span multiple materials. Use `cadfragment` before meshing and inspect `cadgroups(grid,"interface")` to check that adjacent regions share facets. Separate meshes that happen to touch cannot provide this connectivity.

Compare the [composite thermal sphere](examples/multiphysics/heat-transfer/composite-thermal-sphere/composite-thermal-sphere.p) with [two-compartment diffusion](examples/multiphysics/transport/two-compartment-diffusion/two-compartment-diffusion.p).
)HELP")},
 {"PENTA-mp-transfers","Transfer Heat Across an Internal Joint","Toolboxes · Multiphysics Modelling · Transfer Heat Across an Internal Joint",QStringLiteral(R"HELP(
A **trace** is the value of a field as you approach a surface from its own region. The left and right traces provide the two temperatures for the contact law. The rate per unit area equals the conductance times the difference in temperature.

## Predict the heat rate

Each 1 m layer has conductivity 2 W/(m·K). Each contributes a resistance of 0.5 m²·K/W. The joint contributes 1 m²·K/W. The total temperature difference is 40 K, so the heat flux is 40 / (0.5 + 1 + 0.5) = 20 W/m². The area is 1 m².

```p
record grid=cadmesh(cadfragment(cadrectangle(0,0,2,1),
    cadrectangle(0,0,1,1)),0.25);
record m=mpmodel("Two layers");
m=mpcomponent(m,"part",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"joint","interface");
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"first","left",options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpmaterial(m,"second","right",options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpfield(m,"Ta","heat",options(selection="left",initial=320));
m=mpfield(m,"Tb","heat",options(selection="right",initial=300));
m=mpboundary(m,"Ta","hot","fixed",options(value=330,unit="K"));
m=mpboundary(m,"Tb","cold","fixed",options(value=290,unit="K"));
m=mpparameter(m,"hjoint",1,"W/(m^2*K)");
m=mptransfer(m,"joint","Ta","Tb","hjoint*(Ta-Tb)","W/m^2");
record a=mpsolve(mpstudy(m,"Ta,Tb",options(type="domains")));
record b=mpresult(a,"Tb");
display("Outward heat rates",mpflux(a,"joint"),mpflux(b,"joint"));
display("Temperature difference",mpjump(a,"Ta","Tb","joint"));
assert(abs(mpflux(a,"joint")-20)<1e-6 && abs(mpflux(b,"joint")+20)<1e-6);
```

The joint temperatures are 320 K and 300 K. The jump is 20 K. The left domain loses 20 W and the right gains 20 W. The outward rates therefore have opposite signs.

[mptransfer](penta-help://topic/PENTA-command-mptransfer) takes a selection, donor, receiver, expression and physical rate unit after the model. Positive values leave the donor. The solver applies both signs. Adding the reverse term again would duplicate the transfer.

[mpparameter](penta-help://topic/PENTA-command-mpparameter) gives the conductance a name and a unit. Parameter values, field traces and position enter the expression in SI. Formula arithmetic itself has no dimensional inference. Choose distinct field and parameter names.

Try reducing `hjoint` to 0.5 W/(m²·K). The heat rate then becomes 40/3 W. Adjust the assertion to use that prediction. See the [multilayer conductor](examples/multiphysics/electricity/multilayer-conductor/multilayer-conductor.p) for an electrical example and the [selective membrane](examples/multiphysics/transport/selective-membrane/selective-membrane.p) for concentration-dependent transfer.
)HELP")},
 {"PENTA-mp-internal","Store Material on an Internal Membrane","Toolboxes · Multiphysics Modelling · Store Material on an Internal Membrane",QStringLiteral(R"HELP(
An internal membrane lies between two volumes. Material may enter the membrane before it reaches the other side. The two transfer rates can therefore differ while the membrane fills.

## Follow one mole through three compartments

Two regions of volume 1 m³ share a membrane of area 1 m². The first region starts with one mole. The second and the membrane start empty. The membrane stores moles per square metre.

```p
record grid=cadmesh(cadfragment(cadrectangle(0,0,2,1),
    cadrectangle(0,0,1,1)),0.25);
record m=mpmodel("Two layers");
m=mpcomponent(m,"part",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"joint","interface");
m=mpmaterial(m,"first","left");
m=mpmaterial(m,"second","right");
m=mpfield(m,"u","equation",options(selection="left",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=1,capacity=1,capacity_unit="1"));
m=mpfield(m,"v","equation",options(selection="right",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.2"));
m=mpequation(m,"v",options(diffusion="0.2"));
m=mpfield(m,"s","equation",options(location="interface",selection="joint",
    unit="mol/m^2",source_unit="mol/(m^2*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"s",options(diffusion="0.01"));
m=mptransfer(m,"joint","u","s","0.4*u-0.1*s","mol/(m^2*s)");
m=mptransfer(m,"joint","s","v","0.2*s-0.1*v","mol/(m^2*s)");
record a=mpsolve(mpstudy(m,"u,v,s",options(type="transient",end_time=1,step=0.1)));
record b=mpresult(a,"v");
record film=mpresult(a,"s");
matrix total=a.stored+b.stored+film.stored;
matrix drift=max(abs(total-1));
display("Time and total amount",[a.times,total]);
assert(drift(1)<1e-7);
```

The first law initially sends 0.4 mol/s to the membrane. The second initially sends nothing because `s` and `v` are zero. Check the saved amounts in `film.stored` and `b.stored`. The total should remain one mole. Adding the three concentrations directly would mix different units.

[mptransfer](penta-help://topic/PENTA-command-mptransfer) can use both volume traces and the interface state in one expression. Each law acts once on the shared facets. A direct volume-to-volume law is appropriate if the membrane has no storage. Use [mpexchange](penta-help://topic/PENTA-command-mpexchange) for the simpler case of one volume exchanging with its exterior surface.

## Check a more complex geometry

In the [cell with nucleus](examples/multiphysics/cell-modelling/cell-with-nucleus/cell-with-nucleus.p), inspect the joint between the two regions. In the [branched cell with organelles](examples/multiphysics/cell-modelling/branched-cell-organelles/branched-cell-organelles.p), verify each selected interface separately before adding their contributions. These examples illustrate transport models with prescribed coefficients.
)HELP")},
 {"PENTA-mp-kinetics","Couple Local ODEs and Algebraic Constraints","Toolboxes · Multiphysics Modelling · Couple Local ODEs and Algebraic Constraints",QStringLiteral(R"HELP(
A distributed ODE gives every selected node its own evolving state. An algebraic equation fixes a second unknown by requiring a local residual to vanish. Neither unknown needs diffusion.

## Check a state and its square

The fraction `g` starts at zero and approaches 0.6. The exact solution at time t is `0.6*(1-exp(-0.5*t))`. The second state `a` tracks its square at every node.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpmodel("Local kinetics");
m=mpcomponent(m,"part",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"sample","body");
m=mpfield(m,"g","equation",options(selection="body",unit="1",source_unit="1/s",
    initial=0,capacity=1,capacity_unit="1"));
m=mpfield(m,"a","equation",options(selection="body",unit="1",source_unit="1",initial=0));
m=mpkinetics(m,"g","0.3*(1-g)-0.2*g");
m=mpkinetics(m,"a","a-g*g",options(algebraic=1));
record r=mpsolve(mpstudy(m,"g,a",options(type="transient",end_time=1,step=0.05)));
record aux=mpresult(r,"a");
matrix defect=max(abs(aux.values-r.values.*r.values));
display("Gate and its square",mpaverage(r),mpaverage(aux));
assert(defect(1)<1e-7);
```

At 1 s the exact value of `g` is about 0.23608. Backward Euler at this step size gives a slightly smaller value. The algebraic residual should already be close to zero at every node. Decreasing the time step should improve the differential solution independently of the residual check.

Use [mpkinetics](penta-help://topic/PENTA-command-mpkinetics) for a local rate. The ODE here has unit capacity and a source in 1/s. With `algebraic=1` the expression is set to zero. Give the algebraic field no storage and initialise it consistently with the other unknowns. Choose an equation that determines its unknown locally. For instance `a-g*g` has derivative one with respect to `a`.

The same local construction can be used on a selected internal surface. A separate transfer law can depend on that state. Compare the [catalytic interface](examples/multiphysics/transport/catalytic-interface/catalytic-interface.p) and [core–shell particle](examples/multiphysics/transport/core-shell-particle/core-shell-particle.p).
)HELP")},
 {"PENTA-mp-loads","Apply Time-Dependent Boundary Conditions","Toolboxes · Multiphysics Modelling · Apply Time-Dependent Boundary Conditions",QStringLiteral(R"HELP(
A time-dependent boundary condition prescribes a value or load at each new time. A prescribed value fixes the field at the boundary. A flux specifies the rate entering it.

## Ramp the edge temperature

The edge starts at 300 K. A constant ramp of 5 K/s brings it to 305 K in one second. Heat takes time to diffuse into the interior.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record m=mpmodel("Ramp");
m=mpcomponent(m,"part",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"rim","boundary");
m=mpmaterial(m,"solid","body",options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpparameter(m,"ramp",5,"K/s");
m=mpfield(m,"T","heat",options(initial=300,capacity=10,capacity_unit="J/(m^3*K)"));
m=mpboundary(m,"T","rim","fixed",options(value="300+ramp*t",unit="K"));
record r=mpsolve(mpstudy(m,"T",options(type="transient",domains=1,end_time=1,step=0.1)));
matrix surface_values=mptrace(r,"rim");
display("Final rim temperatures",surface_values);
display("Time and centre temperature",[r.times,mpprobe(r,[0.5,0.5])]);
```

The final rim values should all be 305 K. The centre warms more slowly. Each row of the displayed table pairs one saved time with the temperature at that same time.

## Choose the expression inputs

A fixed value can depend on position in metres, `t` in seconds and named model parameters. Start the field consistently with the prescribed value. A flux or Robin load can also use local field values. The unit attached to the condition declares the physical output of the expression.

For example, change the condition to `m=mpboundary(m,"T","rim","flux",options(value="2*(305-T)",unit="W/m^2"));`. A positive flux heats the plate. As the temperature rises the flux diminishes. The edge temperature is now a result of the solve. The original prediction of 305 K at one second applies only to the fixed ramp.

See [probes and conservation](penta-help://topic/PENTA-mp-probes) for the interpretation of saved samples.
)HELP")},
 {"PENTA-mp-probes","Measure Fields, Traces and Conservation","Toolboxes · Multiphysics Modelling · Measure Fields, Traces and Conservation",QStringLiteral(R"HELP(
A nodal average overweights refined regions. A spatial average integrates the field over the elements, then divides by their total measure.

## Compare a local measurement with a global amount

The [two compartments](examples/multiphysics/transport/two-compartment-diffusion/two-compartment-diffusion.p) start with different concentrations. Direct transfer moves material across the joint without storing any on the joint itself.

```p
record grid=cadmesh(cadfragment(cadrectangle(0,0,2,1),
    cadrectangle(0,0,1,1)),0.25);
record m=mpmodel("Two layers");
m=mpcomponent(m,"part",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"joint","interface");
m=mpmaterial(m,"first","left");
m=mpmaterial(m,"second","right");
m=mpfield(m,"u","equation",options(selection="left",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=1,capacity=1,capacity_unit="1"));
m=mpfield(m,"v","equation",options(selection="right",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.2"));
m=mpequation(m,"v",options(diffusion="0.2"));
m=mptransfer(m,"joint","u","v","0.4*(u-v)","mol/(m^2*s)");
record a=mpsolve(mpstudy(m,"u,v",options(type="transient",end_time=1,
    step=0.05,save_every=5)));
record b=mpresult(a,"v");
display("Left trace",mptrace(a,"joint"));
display("Initial jump",mpjump(a,"u","v","joint",options(frame=1)));
display("Final left average and defect",mpaverage(a),mpbalance(a));
matrix history=mpprobe(a,[0.5,0.5]);
display("Time and concentration",[a.times,history]);
assert(abs(mpintegrate(a)+mpintegrate(b)-1)<1e-7);
```

The initial jump is 1 mol/m³. Twenty time steps give five saved frames. The probe should show the left concentration falling. The final integrated amounts sum to one mole.

| Command | Quantity |
| --- | --- |
| [mpintegrate](penta-help://topic/PENTA-command-mpintegrate) | Integral of the field, excluding capacity |
| [mpaverage](penta-help://topic/PENTA-command-mpaverage) | Field integral divided by volume or surface area |
| [mptrace](penta-help://topic/PENTA-command-mptrace) | Field values on the chosen side of a joint or on an exterior boundary |
| [mpjump](penta-help://topic/PENTA-command-mpjump) | First trace minus second, in matching node order |
| [mpprobe](penta-help://topic/PENTA-command-mpprobe) | Finite element interpolation at one or more positions in metres at every saved time |
| [mpflux](penta-help://topic/PENTA-command-mpflux) | Final outward flux integrated over a selected side |
| [mpbalance](penta-help://topic/PENTA-command-mpbalance) | Final signed balance defect |

To sample a profile, give `mpprobe` one position per row, with two columns in the XY plane or three in space. Every point must lie on the selected field’s domain. The result has one column per point in input order and one row per saved time. A stationary study returns a single row.

Use a domain study and select the desired field with `mpresult`. Pass `options(frame=1)` to the integral, average, trace or jump to inspect the first saved frame.

For [quadratic fields](penta-help://topic/PENTA-mp-orders), the gradient generally varies within each element. `mpflux` sums the one-sided outward flux integrated on the selected faces from the final solution. On a curved wall the integration also accounts for the changing normal. Use `sol.flux` for a cell average. The original linear formulation recovers outward flux from cell vectors.

The flux on one side of a coarse interface can differ from the transfer law or from the opposite trace. Check `exchange` and `balance_history` for the rates used by the discrete equations. Compare [the heat transfer test](penta-help://topic/PENTA-mp-transfers).
)HELP")},
 {"PENTA-mp-physics","Choose a Physics Interface","Toolboxes · Multiphysics Modelling · Choose a Physics Interface",QStringLiteral(R"HELP(
A **physics interface** builds a field equation from physical inputs. For example, give `heat_transfer` a thermal conductivity. Studio supplies a temperature in kelvin and a conductive heat flux. The field name is your choice. Use it consistently for loads, equations and plots.

## Begin with a unit cube represented in the plane

This 1 m square has a 1 m out-of-plane thickness. The sides at x = 0 and x = 1 stay at 310 and 300 K. The remaining sides are insulated. With conductivity 2 W/(m·K), expect a 305 K mean and 20 W through the right side.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Conducting plate"),"plate",grid);
m=mpselect(m,"solid","region");
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"alloy","solid");
m=mpphysics(m,"heat_transfer","T",options(selection="solid",
    conductivity=2,initial=300));
m=mpboundary(m,"T","hot","fixed",options(value=310,unit="K"));
m=mpboundary(m,"T","cold","fixed",options(value=300,unit="K"));
record sol=mpsolve(mpstudy(m,"T"));
display("Mean temperature (K) and outward power (W)",mpaverage(sol),mpflux(sol,"cold"));
assert(abs(mpaverage(sol)-305)<1e-6 && abs(mpflux(sol,"cold")-20)<1e-6);
mpplot(sol);
```

## Choose the equation

| Interface | Main inputs in SI |
| --- | --- |
| `creeping_flow` and `laminar_flow` | Density in kg/m³, dynamic viscosity in Pa s and [fluid boundary conditions](penta-help://topic/PENTA-mp-flow-bc). |
| `solid_mechanics` | Elastic coefficients in Pa and [supports and loads](penta-help://topic/PENTA-mp-solid-loads). |
| `heat_transfer` | Conductivity in W/(m·K), source in W/m³. For heat advection specify volumetric heat capacity and velocity components. |
| `electric_currents` | Conductivity in S/m and current source in A/m³. [Convert losses to heat](penta-help://topic/PENTA-mp-contact-power). |
| `electrostatics` | Permittivity in F/m and charge density in C/m³. [Calculate capacitance](penta-help://topic/PENTA-mp-capacitor). |
| `transport_diluted_species` | Diffusivity in m²/s, optional velocity and electric drift. [Compare transport mechanisms](penta-help://topic/PENTA-mp-species). |
| `chemical_reaction` | Concentration in mol/m³. Diffusivity defaults to zero. [Assign a shared reaction rate](penta-help://topic/PENTA-mp-chemistry). |
| `membrane_transport` | Interface or boundary selection, diffusivity and surface source. [Control current with a gate](penta-help://topic/PENTA-mp-gating). |
| `general_form_pde` and `coefficient_form_pde` | Declare the units, source and flux terms. [Compare two forms of one PDE](penta-help://topic/PENTA-mp-forms). |

Declare one field per [mpphysics](penta-help://topic/PENTA-command-mpphysics) call. Set up [materials](penta-help://topic/PENTA-mp-materials) even when all coefficients appear directly in the physics options. Heat and current can also use the corresponding material conductivities. Create the study last. Include every participating field once.

For scalar physics a domain study can solve several fields together. For velocity and pressure, use [a fluid study](penta-help://topic/PENTA-mp-flow). Use [mpfield](penta-help://topic/PENTA-command-mpfield) for a custom field, including [algebra-valued subdomains](penta-help://topic/PENTA-mp-algebra). The same mesh can carry both kinds of declarations.
)HELP")},
 {"PENTA-mp-capacitor","Calculate Capacitance from Electric Displacement","Toolboxes · Multiphysics Modelling · Calculate Capacitance from Electric Displacement",QStringLiteral(R"HELP(
An electrostatic model solves for potential V. The flux is electric displacement D = −ε∇V, measured in C/m². A conduction model instead reports current density in A/m². Choose `electrostatics` to find the charge held by electrodes with a dielectric between them.

## Predict the charge before solving

Take an ideal parallel-plate capacitor with an electrode area of 10 mm² and a gap of 1 mm. The material has absolute permittivity 4 × 10⁻¹¹ F/m. With insulated sides and uniform electrodes, capacitance equals permittivity times area divided by gap. This gives 4 × 10⁻¹³ F. A 5 V supply should store 2 × 10⁻¹² C on the positive electrode.

```p
record grid=cadmesh(cadrectangle(0,0,1,10),0.4);
record m=mpcomponent(mpmodel("Capacitor"),"gap",grid,
    options(length_unit="mm",thickness=1,thickness_unit="mm"));
m=mpselect(m,"body","region");
m=mpselect(m,"high","boundary",options(box=[0,0,0,0,10,0]));
m=mpselect(m,"low","boundary",options(box=[1,0,0,1,10,0]));
m=mpmaterial(m,"dielectric","body");
m=mpphysics(m,"electrostatics","V",options(permittivity=4e-11,
    charge_density=0));
m=mpboundary(m,"V","high","fixed",options(value=5,unit="V"));
m=mpboundary(m,"V","low","fixed",options(value=0,unit="V"));
record r=mpsolve(mpstudy(m,"V",options(absolute_tolerance=1e-23)));
real charge=-mpflux(r,"high");
real capacitance=charge/5;
display("Electrode charge (C) and capacitance (F)",charge,capacitance);
assert(abs(capacitance/4e-13-1)<1e-6);
assert(abs(mpflux(r,"low")/charge-1)<1e-6);
```

The outward normal points out of the dielectric. At the positive electrode, displacement points into the dielectric, so the script negates [mpflux](penta-help://topic/PENTA-command-mpflux). The opposite electrode has the same charge magnitude.

## Check units and scales

- Give `permittivity` in F/m. Multiply relative permittivity by the vacuum permittivity before use.
- Use mesh units for the selection boxes. Studio converts geometry to SI for assembly. The absolute residual tolerance is small here because the charge is on the picocoulomb scale.
- Double `thickness` and the expected charge and capacitance double. The potential stays the same. Update the reference in the first assertion for this exercise.

See the [parallel-plate project](examples/multiphysics/electricity/plate-capacitor/plate-capacitor.p) for a second calculation.
)HELP")},
 {"PENTA-mp-contact-power","Check Volume and Contact Heating","Toolboxes · Multiphysics Modelling · Check Volume and Contact Heating",QStringLiteral(R"HELP(
Electrical resistance can be concentrated at a joint. Even if neighbouring mesh elements each give the correct current density, integrating the heating inside those elements alone misses the power lost at the joint.

## Divide three watts between two solids and one contact

Each 1 m conductor has conductivity 1 S/m, cross-section 1 m² and resistance 1 Ω. A contact of conductance 1 S/m² adds one more ohm. With 3 V applied, the same 1 A crosses all three resistances. The two conductors together release 2 W. The contact releases 1 W because its voltage jump is 1 V.

```p
record shape=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record m=mpcomponent(mpmodel("Contact losses"),"bar",cadmesh(shape,0.25));
m=mpselect(m,"all","region");
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"joint","interface");
m=mpselect(m,"lead","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"ground","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"alloy","all");
m=mpphysics(m,"electric_currents","Va",options(selection="left",conductivity=1));
m=mpphysics(m,"electric_currents","Vb",options(selection="right",conductivity=1));
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"Va","lead","fixed",options(value=3,unit="V"));
m=mpboundary(m,"Vb","ground","fixed",options(value=0,unit="V"));
m=mpboundary(m,"T","lead","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","ground","fixed",options(value=300,unit="K"));
m=mptransfer(m,"joint","Va","Vb","Va-Vb","A/m^2");
m=mpcouple(m,"joule_heating","Va","T");
m=mpcouple(m,"joule_heating","Vb","T");
record sol=mpsolve(mpstudy(m,"Va,Vb,T"));
record heat=mpresult(sol,"T");
display("Bulk, contact and total (W)",heat.joule_bulk,heat.joule_contact,heat.joule_power);
assert(abs(heat.joule_bulk-2)<1e-7 && abs(heat.joule_contact-1)<1e-7);
matrix supply=sum(heat.reactions);
assert(abs(heat.joule_power+supply(1))<1e-7);
```

## Check three independent quantities

1. Use [mptransfer](penta-help://topic/PENTA-command-mptransfer) once for the current across the joint. The heating per unit area is that current density times the potential jump.
2. Link **each** potential to the common temperature with [mpcouple](penta-help://topic/PENTA-command-mpcouple). Studio adds the contact loss once. The volume integral `heat.integral` includes the 2 W generated in the solids. `heat.joule_power` includes all 3 W.
3. Heat leaves only through the fixed ends. Their reactions sum to −3 W. The signs are relative to incoming supply.

Extend this calculation to [three layers](examples/multiphysics/electricity/resistive-contact-heating/resistive-contact-heating.p), or make conductivity depend on temperature in the [resistor project](examples/multiphysics/electricity/temperature-dependent-resistor/temperature-dependent-resistor.p).
)HELP")},
 {"PENTA-mp-species","Combine Diffusion, Flow and Electric Drift","Toolboxes · Multiphysics Modelling · Combine Diffusion, Flow and Electric Drift",QStringLiteral(R"HELP(
A solute moves down its concentration gradient by diffusion. A prescribed fluid velocity carries the solute. An electric potential gradient can add a drift. All three contributions enter the same **physical flux**. Here the species concentration c is in mol/m³ and the molar flux is in mol/(m²·s).

## Make the two velocities cancel

Set the potential to increase from 0 to 1 V over one metre. A positive mobility of 0.25 m²/(V·s) gives a drift of −0.25 m/s. The supplied flow of 0.25 m/s cancels that drift. With diffusivity 0.1 m²/s and concentration decreasing from 2 to 1 mol/m³, the outlet rate should be 0.1 mol/s over a 1 m² outlet.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record m=mpcomponent(mpmodel("Flow and drift"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"medium","fluid");
m=mpphysics(m,"electric_currents","V",options(conductivity=1));
m=mpphysics(m,"transport_diluted_species","c",options(diffusivity=0.1,
    velocity_x=0.25,mobility=0.25,potential="V",initial=1));
m=mpboundary(m,"V","inlet","fixed",options(value=0,unit="V"));
m=mpboundary(m,"V","outlet","fixed",options(value=1,unit="V"));
m=mpboundary(m,"c","inlet","fixed",options(value=2,unit="mol/m^3"));
m=mpboundary(m,"c","outlet","fixed",options(value=1,unit="mol/m^3"));
record r=mpsolve(mpstudy(m,"V,c"));
record solute=mpresult(r,"c");
display("Mean concentration and outlet rate",mpaverage(solute),mpflux(solute,"outlet"));
assert(abs(mpaverage(solute)-1.5)<1e-7 && abs(mpflux(solute,"outlet")-0.1)<1e-7);
```

## Read the signs

The x component is `-D*c_x + velocity_x*c - mobility*c*V_x`. Supply `mobility` and `potential` together. Declare the driving voltage first and include it in the same study. Use a signed mobility. Changing its sign reverses the drift. The model prescribes velocity directly. It does not solve a fluid-flow problem.

Compare the [microfluidic transport project](examples/multiphysics/fluid-flow/microfluidic-transport/microfluidic-transport.p). Check sensitivity to mesh spacing when drift or flow dominates diffusion. Inspect the minimum concentration for unphysical oscillations.
)HELP")},
 {"PENTA-mp-chemistry","Apply a Reaction Rate to Multiple Species","Toolboxes · Multiphysics Modelling · Apply a Reaction Rate to Multiple Species",QStringLiteral(R"HELP(
A reaction converts reactants to products. Its **stoichiometric coefficients** tell Studio how much of each species disappears or forms for one unit of reaction. Negative coefficients consume a species. Positive coefficients make a product.

## Follow a first-order conversion

One mole of A becomes one mole of B. The rate is k A with k = 0.4 per second. The vessel contains one cubic metre. With no inflow or outflow, the sum of both amounts must stay at one mole. The exact amount of A at 1 s is exp(−0.4) mol.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Conversion"),"vessel",grid);
m=mpselect(m,"liquid","region");
m=mpmaterial(m,"mixture","liquid");
m=mpparameter(m,"k",0.4,"1/s");
m=mpphysics(m,"chemical_reaction","A",options(initial=1));
m=mpphysics(m,"chemical_reaction","B",options(initial=0));
m=mpreaction(m,"A,B",[-1,1],"k*A","mol/(m^3*s)");
record r=mpsolve(mpstudy(m,"A,B",options(type="transient",
    end_time=1,step=0.025,method="bdf2")));
record product=mpresult(r,"B");
matrix drift=max(abs(r.stored+product.stored-1));
display("Time and amounts in mol",[r.times,r.stored,product.stored]);
assert(drift(1)<1e-8 && abs(mpintegrate(r)-exp(-0.4))<1e-4);
```

## Check the reaction and its numerical solution

The [mpreaction](penta-help://topic/PENTA-command-mpreaction) list and coefficient vector must have the same order. `"A,B"` and `[-1,1]` describe A → B. For 2A → B the vector would be `[-2,1]` and the conserved amount in an isolated system would be A + 2B. A constant total alone cannot check the rate. Compare with the exact solution and reduce the time step separately.

Use the same support for all participants. Each concentration is in mol/m³ and has unit storage by default. For a temperature-dependent reaction include T on that support. A heat source in W/m³ can convert reaction rate to released heat using joules per mole. The [reactive chamber](examples/multiphysics/transport/reactive-chamber/reactive-chamber.p) shows how heat can feed back into conversion.
)HELP")},
 {"PENTA-mp-gating","Drive a Membrane State with a Potential Jump","Toolboxes · Multiphysics Modelling · Drive a Membrane State with a Potential Jump",QStringLiteral(R"HELP(
A thin interface can carry its own state. The field g below is a dimensionless opening fraction living **on the shared edge**. Two conducting regions supply the electrical potentials on its sides. This example uses a prescribed conductance so we can check the response analytically before letting the gate control the current.

## Predict the opening fraction

Each of two equal conductors has resistance 1 Ω, and the contact adds a third ohm. With an applied 3 V, the potential jump across the contact is 1 V. For a constant jump of 1 V the chosen rate reduces to `1-2*g` per second. Starting at zero gives `(1-exp(-2*t))/2`.

```p
record part=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record m=mpcomponent(mpmodel("Gate response"),"bar",cadmesh(part,0.25));
m=mpselect(m,"body","region");
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"joint","interface");
m=mpselect(m,"high","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"low","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"metal","body");
m=mpphysics(m,"electric_currents","Va",options(selection="left",
    conductivity=1,initial="3-x"));
m=mpphysics(m,"electric_currents","Vb",options(selection="right",
    conductivity=1,initial="2-x"));
m=mpphysics(m,"membrane_transport","g",options(selection="joint",
    unit="1",source_unit="1/s",initial=0,capacity=1));
m=mpkinetics(m,"g","(Va-Vb)*(1-g)-g");
m=mpboundary(m,"Va","high","fixed",options(value=3,unit="V"));
m=mpboundary(m,"Vb","low","fixed",options(value=0,unit="V"));
m=mptransfer(m,"joint","Va","Vb","Va-Vb","A/m^2");
record r=mpsolve(mpstudy(m,"Va,Vb,g",options(type="transient",
    end_time=1,step=0.025,method="bdf2")));
record gate=mpresult(r,"g");
display("Mean open fraction",mpaverage(gate));
assert(abs(mpaverage(gate)-(1-exp(-2))/2)<0.001);
```

## Add feedback

The two potentials are quasi-static. Their initial profiles already give the correct drop at the joint. The coefficient multiplying the voltage has numerical value one in 1/(V·s). The closing rate is 1/s. For feedback, change the transfer law to `"(1+g)*(Va-Vb)"`. The conductance now changes with time, so replace the constant-jump assertion. Compare with the [voltage-gated membrane project](examples/multiphysics/membrane-dynamics/voltage-gated-membrane/voltage-gated-membrane.p).

For a stored amount per area, keep the default membrane units of mol/m² and mol/(m²·s). For a boundary surface set `location="boundary"` and use an exterior selection. Give an explicit source or use [mpkinetics](penta-help://topic/PENTA-mp-kinetics) for a purely local state.
)HELP")},
 {"PENTA-mp-forms","Compare General and Coefficient Form PDEs","Toolboxes · Multiphysics Modelling · Compare General and Coefficient Form PDEs",QStringLiteral(R"HELP(
A **general form PDE** specifies the physical flux and source directly. A **coefficient form PDE** specifies the factors multiplying the unknown, its gradient and other terms. Both lead to the same balance when the signs agree.

## Write one stationary problem two ways

The general balance is capacity times the time derivative plus the divergence of the flux equals the source. For the coefficient form, the physical flux is `-c grad(u) - alpha u + gamma` and the source is `f - beta · grad(u) - a u`. For a stationary equation the time derivative vanishes.

In the following test, c = 1, a = 3, and the x components of alpha, beta and gamma are 1, 2 and 1. For u = 1 + x, the x flux is −1 − x. Its derivative is −1, equal to the source `4+3*x-2*u_x-3*u`. The remaining faces are insulated.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record m=mpcomponent(mpmodel("Matching forms"),"part",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"general_form_pde","u",options(unit="1",source_unit="1/s",
    diffusion=1,flux_x="1-u",source="4+3*x-2*u_x-3*u"));
m=mpphysics(m,"coefficient_form_pde","v",options(unit="1",source_unit="1/s",
    c=1,alpha_x=1,beta_x=2,gamma_x=1,a=3,f="4+3*x"));
m=mpboundary(m,"u","left","fixed",options(value=1,unit="1"));
m=mpboundary(m,"u","right","fixed",options(value=2,unit="1"));
m=mpboundary(m,"v","left","fixed",options(value=1,unit="1"));
m=mpboundary(m,"v","right","fixed",options(value=2,unit="1"));
record p=mpsolve(mpstudy(m,"u,v"));
record q=mpresult(p,"v");
matrix mismatch=max(abs(p.values-q.values));
matrix error_u=max(abs(p.values-(1+p.points(:,1))));
display("Form difference and nodal error",mismatch(1),error_u(1));
assert(mismatch(1)<1e-7 && error_u(1)<1e-7);
```

## Choose coefficients and units

For a dimensionless u and source in 1/s, c has unit m²/s, alpha, beta and gamma use m/s and a uses 1/s. The compiler evaluates numerical formulas in SI. It cannot infer the physical units of an arbitrary expression.

The alpha term belongs inside the divergence. The beta term multiplies a gradient outside the divergence. Moving one to the other can change the equation, including its boundary conditions. See the [matching PDE project](examples/multiphysics/equations-and-solvers/general-and-coefficient-pde/general-and-coefficient-pde.p).
)HELP")},
 {"PENTA-mp-algebra","Couple Algebra Coordinates on Separate Regions","Toolboxes · Multiphysics Modelling · Couple Algebra Coordinates on Separate Regions",QStringLiteral(R"HELP(
An algebra-valued field stores the real coordinates of each value in the declared basis. For a Hamilton quaternion use the order 1, i, j, k. A field q has four columns, and a source law can refer to `q_1` through `q_4`. You supply the coordinate expressions for an ordered product.

## Rotate a quaternion in one subdomain

On the left half of this mesh, solve the equation dq/dt = i q from q(0) = 1. Left multiplication by i maps (a,b,c,d) to (−b,a,−d,c). At one second the first two coordinates should be cos(1) and sin(1). The other two remain zero. The mesh extends to x = 2, but the field ends at x = 1.

```p
record part=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record m=mpcomponent(mpmodel("Left rotation"),"box",cadmesh(part,0.25));
m=mpselect(m,"body","region");
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpmaterial(m,"medium","body");
m=mpfield(m,"q","equation",options(selection="left",type="algebra",
    width=4,algebra="H",unit="1",source_unit="1/s",initial=[1,0,0,0],
    capacity=1,capacity_unit="1"));
m=mpequation(m,"q",options(coordinate=1,source="-q_2"));
m=mpequation(m,"q",options(coordinate=2,source="q_1"));
m=mpequation(m,"q",options(coordinate=3,source="-q_4"));
m=mpequation(m,"q",options(coordinate=4,source="q_3"));
record rot=mpsolve(mpstudy(m,"q",options(type="transient",
    domains=1,end_time=1,step=0.025,method="bdf2")));
matrix real_error=max(abs(rot.values(:,1)-cos(1)));
matrix imag_error=max(abs(rot.values(:,2)-sin(1)));
display("Coordinate errors",real_error(1),imag_error(1));
assert(rot.width==4 && real_error(1)<0.002 && imag_error(1)<0.002);
```

## Add a second field

Give the other region a field with the same basis and width. For each component to be exchanged, append `options(coordinate=1)`, then 2, 3 or 4, to [mptransfer](penta-help://topic/PENTA-command-mptransfer) and use the corresponding traces in the rate. Inspect [the full quaternion project](examples/multiphysics/algebra-valued-fields/quaternion-subdomains/quaternion-subdomains.p) to check the integrated rotation.

Count every real coordinate toward the 16-coordinate system limit. Two quaternion fields use eight. Choose one coordinate for `mpplot`. Use the individual result columns for numerical checks.
)HELP")},
 {"PENTA-mp-adaptive","Choose Adaptive Time Steps and Output Times","Toolboxes · Multiphysics Modelling · Choose Adaptive Time Steps and Output Times",QStringLiteral(R"HELP(
The solver can take short steps while a field changes quickly and longer steps as it settles. Choose the times at which you need the answer separately from the internal time steps. Use `method="bdf"` for adaptive backward differentiation on a domain study. Adaptive studies use the IDAS solver. Omit `step` and `save_every`. The fixed-step choices remain `"backward_euler"` and `"bdf2"`.

## Check the cooling curve

An insulated plate starts at 310 K. A distributed sink removes heat at twice the temperature difference from 300 K per second. At one second, the exact temperature is 300 + 10 exp(−2), about 301.353 K. The uniform initial condition lets us check the time integration independently of spatial gradients.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Cooling"),"plate",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,
    initial=310,capacity=1,source="-2*(T-300)"));
record study=mpstudy(m,"T",options(type="transient",method="bdf",
    end_time=1,output_times=[0.1,0.5],rtol=1e-8,atol=1e-7,
    initial_step=1e-4,max_step=0.1));
record r=mpsolve(study);
display("Output times (s)",r.times);
display("Mean temperature (K)",mpaverage(r));
assert(numel(r.times)==4);
assert(abs(mpaverage(r)-300-10*exp(-2))<0.001);
```

## Set tolerances and sampling

Supply increasing `output_times` in seconds. Studio adds the start and end once each. Here the four saved times are 0, 0.1, 0.5 and 1 s. Each requested time is a strict stop, so a denser grid can change the solver's steps. Omitting the list requests just the endpoints. For sharp switches use events.

Set `rtol` for relative accuracy and `atol` in the field's SI units for small values. Use a scalar or one absolute tolerance per real coordinate in study order. An excessively large `min_step` can prevent convergence. Use `max_step` to resolve a fast transient and `max_steps` to limit work.

Set `max_iterations` for the Newton iterations in an adaptive step (default 8) and `max_ic_iterations` for initialisation (default 15). Both limits accept integers from 1 to 1000. Use `rtol` and `atol` for adaptive accuracy. Omit `tolerance`, `absolute_tolerance`, `relaxation`, `scales` and `max_backtracks`.

Repeat with tighter tolerances and compare the observable of interest. Then refine the mesh separately.

See [mpstudy](penta-help://topic/PENTA-command-mpstudy) and [Inspect Accepted Steps and Error Estimates](penta-help://topic/PENTA-mp-diagnostics).
)HELP")},
 {"PENTA-mp-initialisation","Initialise Differential and Algebraic Fields","Toolboxes · Multiphysics Modelling · Initialise Differential and Algebraic Fields",QStringLiteral(R"HELP(
Some fields store energy or material. Others satisfy an instantaneous constraint. Together they form a differential-algebraic system. At the start of an adaptive study the solver keeps the prescribed differential state and adjusts the algebraic unknowns and differential rates to satisfy the equations.

## Start a conductor at 300 K

A 2 V drop across this 1 m long conductor produces a 2 V/m electric field. With conductivity 1 S/m the current dissipates 4 W/m³. A volumetric heat capacity of 2 J/(m³·K) therefore gives a rise of 2 K in one second. Supply only the temperature and the terminal voltages.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Initial potential"),"bar",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"wire","body");
m=mpphysics(m,"electric_currents","V",options(conductivity=1));
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,
    capacity=2,initial=300));
m=mpboundary(m,"V","left","fixed",options(value=2,unit="V"));
m=mpboundary(m,"V","right","fixed",options(value=0,unit="V"));
m=mpcouple(m,"joule_heating","V","T");
record v=mpsolve(mpstudy(m,"V,T",options(type="transient",
    method="bdf",end_time=1,rtol=1e-7,atol=[1e-9,1e-6])));
record temp=mpresult(v,"T");
matrix voltage=mpprobe(v,[0.5,0.5]);
display("Starting midpoint voltage (V)",voltage(1));
assert(abs(voltage(1)-1)<1e-6);
assert(abs(mpaverage(temp)-302)<0.001);
```

## Diagnose an inconsistent start

Here voltage has zero capacity and temperature has positive capacity. The first absolute tolerance applies to V and the second to T. At each trial state the electric potential must be uniquely determined. Give each disconnected conductor a voltage reference. Check the initial gate values and all fixed boundary data if the solver cannot find a consistent state. If the residual decreases but reaches the iteration limit, try a larger `max_ic_iterations`.

This procedure supports regular index-one systems. To start all fields at equilibrium, first run a stationary study.

See [mpsolve](penta-help://topic/PENTA-command-mpsolve) and [Start a Transient Study from Equilibrium](penta-help://topic/PENTA-mp-sequence).
)HELP")},
 {"PENTA-mp-events","Switch Loads at Times and Thresholds","Toolboxes · Multiphysics Modelling · Switch Loads at Times and Thresholds",QStringLiteral(R"HELP(
An event changes a named model parameter during an adaptive study. A scheduled event has a known time. A state event waits for a field average to cross a threshold. The solver applies the change and restarts the time integration with consistent algebraic data.

## Stop heating at a target temperature

The source turns on at 0.1 s. Its value of 4 W/m³ and unit heat capacity raise the temperature by 4 K/s. Starting from 300 K, the mean reaches 302 K at 0.6 s. This model then switches off the source.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Thermostat"),"plate",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"solid","body");
m=mpparameter(m,"power",0,"W/m^3");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,
    capacity=1,source="power",initial=300));
m=mpevent(m,"on",options(time=0.1,parameter="power",value=4));
m=mpevent(m,"off",options(field="T",threshold=302,
    direction=1,parameter="power",value=0));
record r=mpsolve(mpstudy(m,"T",options(type="transient",
    method="bdf",end_time=1,max_step=0.1,rtol=1e-8,atol=1e-6)));
display("Switch times (s)",r.event_times);
assert(r.events==2 && abs(r.event_times(2)-0.6)<0.001);
assert(abs(mpaverage(r)-302)<0.001);
```

## Define the switch

Use `time` in seconds. Add `period` to repeat a scheduled assignment. For a pulse train define separate on and off events with the same period. Each `value` uses the unit declared by `mpparameter`.

A threshold uses the spatial mean of a scalar field over its support. For example a local hot spot can exceed 302 K before the average reaches 302 K. Choose `direction=1` for rising, −1 for falling, or 0 for either. Set `max_step` small enough to resolve successive crossings and `max_events` to cap the number of changes.

Read `event_times` and `event_indices` together to identify the switches. A frame requested at a switch reports the state after the change.

See [mpevent](penta-help://topic/PENTA-command-mpevent) and [Choose Adaptive Time Steps and Output Times](penta-help://topic/PENTA-mp-adaptive).
)HELP")},
 {"PENTA-mp-diagnostics","Inspect Accepted Steps and Error Estimates","Toolboxes · Multiphysics Modelling · Inspect Accepted Steps and Error Estimates",QStringLiteral(R"HELP(
Two runs can have the same saved frames and very different amounts of solver work. The adaptive solver reports a separate history of its accepted intervals.

## Inspect a fast reaction

With a first-order loss of 25 per second the concentration falls by a factor of exp(−5) in 0.2 s. The model requests three output frames. Compare this number with the number of accepted intervals.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Decay"),"tank",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"liquid","body");
m=mpphysics(m,"chemical_reaction","A",options(initial=1,source="-25*A"));
record r=mpsolve(mpstudy(m,"A",options(type="transient",method="bdf",
    end_time=0.2,output_times=[0,0.1,0.2],rtol=1e-7,atol=1e-10)));
display("Frames, steps and rejections",numel(r.times),r.steps,r.rejected_steps);
assert(abs(mpaverage(r)-exp(-5))<1e-5);
assert(numel(r.timesteps)==r.steps);
mpplot(r,options(quantity="timestep"));
```

## Interpret the history

| Field | Meaning |
| --- | --- |
| `times` and `samples` | Times and field values retained for output. |
| `step_times` and `timesteps` | End time and length of each accepted interval in seconds. |
| `orders` | Order used by the integration method. |
| `iterations_per_step` | Nonlinear solver work for the step. |
| `errors` | Estimated local time error scaled by tolerances, reported as a weighted root mean square. |
| `error_failures` and `convergence_failures` | Failed error tests and nonlinear convergence failures. |

Change the plot quantity to `"iterations"`, `"order"` or `"error"` to examine the other histories. A spike near a load change can be physical. Persistent small steps warrant a check of the units, the scale of each field and the initial values. Compare final concentrations against an independent solution to assess accumulated error.

See [mpplot](penta-help://topic/PENTA-command-mpplot) and [Switch Loads at Times and Thresholds](penta-help://topic/PENTA-mp-events).
)HELP")},
 {"PENTA-mp-sequence","Start a Transient Study from Equilibrium","Toolboxes · Multiphysics Modelling · Start a Transient Study from Equilibrium",QStringLiteral(R"HELP(
A stationary study can supply the initial nodal values for a later transient. This is useful when a specimen equilibrates before an applied load begins to change.

## Apply a rising source to an equilibrated plate

One edge stays at 300 K. The other edges are insulated. The source `4*t` vanishes in the stationary calculation at time zero, giving 300 K throughout. A constant rise in heating power then warms the interior. The original guess of 290 K helps us check which initial data the transient uses.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Warm up"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,
    initial=290,capacity=1,source="4*t"));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
record steady=mpsolve(mpstudy(m,"T",options(type="domains")));
record warm=mpsolve(mpstudy(m,"T",options(type="transient",method="bdf",end_time=1,
    initial_solution=steady,output_times=[0,0.5,1],rtol=1e-7,atol=1e-7)));
real initial_mean=mpaverage(warm,options(frame=1));
display("Initial and final means (K)",initial_mean,mpaverage(warm));
assert(abs(initial_mean-300)<1e-6 && mpaverage(warm)>300);
```

## Keep the field layout consistent

Provide the complete result in `initial_solution`. Reuse the same domain component, mesh and field list in the same order. If you remesh the geometry, solve the stationary problem again on the new mesh. The new study sets its own clock and applies its own boundary values.

To continue a calculation from a saved simulation time, use a checkpoint.

See [mpstudy](penta-help://topic/PENTA-command-mpstudy) and [Save and Resume a Transient Study](penta-help://topic/PENTA-mp-restart).
)HELP")},
 {"PENTA-mp-sweep","Sweep Parameters and Continue Solutions","Toolboxes · Multiphysics Modelling · Sweep Parameters and Continue Solutions",QStringLiteral(R"HELP(
A parameter sweep solves the same study for a family of input values. Use named parameters in the model before you construct the study. Each parameter value uses its declared unit.

## Compare three boundary temperatures

The steady temperature varies linearly between the two ends of this plate. With the right end at 300 K, the expected means for left temperatures 310, 320 and 330 K are 305, 310 and 315 K.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Boundary sweep"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpparameter(m,"hot",310,"K");
m=mpparameter(m,"cold",300,"K");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"T","left","fixed",options(value="hot",unit="K"));
m=mpboundary(m,"T","right","fixed",options(value="cold",unit="K"));
record study=mpstudy(m,"T");
record r=mpsweep(m,"hot",[310,320,330],study,options(continuation=true));
display("Parameters and results",r.parameters,r.table);
assert(norm(r.table(:,1)-[305;310;315])<1e-6);
record pairs=mpsweep(m,"hot,cold",[310,300;330,310],study,
    options(mode="paired",field="T"));
assert(norm(pairs.table(:,1)-[305;320])<1e-6);
mpplot(r,options(field="T"));
```

## Read the table

Match each row of `parameters` to the same row of `table`. Its four columns are the spatial mean, minimum, maximum and integrated source for the selected scalar field. The first field is the default. The plot uses the last case.

Use one column per parameter. In `"paired"` mode each input row gives a case. In `"cartesian"` mode the two columns above give four combinations, with the last parameter changing fastest. Limit the number of requested cases with `max_points`.

For a stationary study `continuation=true` uses each successful state as the next guess. A recoverable failure can trigger intermediate solves up to `max_bisections` per interval. Only requested points enter the table. Check `attempts` and `bisections` to see the additional work.

See [mpsweep](penta-help://topic/PENTA-command-mpsweep) and [Start a Transient Study from Equilibrium](penta-help://topic/PENTA-mp-sequence).
)HELP")},
 {"PENTA-mp-restart","Save and Resume a Transient Study","Toolboxes · Multiphysics Modelling · Save and Resume a Transient Study",QStringLiteral(R"HELP(
A checkpoint saves a simulation state to disk. When you resume a transient, the solver starts a new integration history at the saved time. This is a numerical restart, so a resumed trajectory can differ slightly from an uninterrupted calculation.

## Save a cooling plate after one second

Use a writable project folder. This script creates `cooling-demo.mpstate` only if the file is absent. To run it again in the same directory choose a fresh filename. Loading a checkpoint reads its data. The solve starts when you call `mpresume`.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Cool down"),"plate",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,
    initial=310,capacity=1,source="300-T"));
record first=mpsolve(mpstudy(m,"T",options(type="transient",
    method="bdf",end_time=1,rtol=1e-8,atol=1e-8)));
string filename="cooling-demo.mpstate";
if (!fs.exists(fs.path(filename))) {
    mpsave(first,filename);
    record saved=mpload(filename);
    record later=mpresume(saved,options(end_time=2,output_times=[1.5,2]));
    display("Checkpoint and end time (s)",saved.time,later.time);
    assert(abs(mpaverage(later)-300-10*exp(-2))<0.001);
}
```

## Check the restart

The saved time is 1 s. Give `end_time` as an absolute time, here 2 s. Supply new output times in the continuation interval. The stored model and current parameters include the effects of earlier events. A switch already applied at the restart time is not run again.

Checkpoints are versioned and limited to 64 MiB. Keep the original script and input data. A checksum detects accidental file damage. Use a trusted checkpoint and reserve `options(overwrite=true)` for an intentional replacement.

See [mpsave](penta-help://topic/PENTA-command-mpsave), [mpload](penta-help://topic/PENTA-command-mpload), [mpresume](penta-help://topic/PENTA-command-mpresume) and [Choose Adaptive Time Steps and Output Times](penta-help://topic/PENTA-mp-adaptive).
)HELP")},
 {"PENTA-mp-spatial","Check Mesh Convergence","Toolboxes · Multiphysics Modelling · Check Mesh Convergence",QStringLiteral(R"HELP(
A solver can converge on a mesh that is too coarse for the measurement you need. Start with uniform refinement. Compare the same physical quantity on each mesh and check whether the whole field has settled.

## Compare with a known plate temperature

A unit square with conductivity 1 W/(m·K) produces 12 W/m³. Both vertical sides stay at 300 K. The other sides are insulated. The exact temperature is $300+6x(1-x)$ K, with mean 301 K and maximum 301.5 K.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.3);
record m=mpcomponent(mpmodel("Warm plate"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300,source=12));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T",options(type="domains"));
record r=mpconvergence(study,options(levels=3,min_levels=3,quantity="mean",
    spatial_rtol=1e-6,field_rtol=1e-6));
display("Mesh history and stopping reason",r.spatial_history,r.spatial_status);
display("Error in final mean (K)",abs(mpaverage(r)-301));
mpplot(r,options(quantity="convergence"));
```

## Interpret each row

| Columns of `spatial_history` | Meaning |
| --- | --- |
| 1 to 3 | Level, cells and real degrees of freedom. Level 1 is the input mesh. |
| 4 to 6 | Monitored value, absolute change and relative change from the preceding level. |
| 7 | Largest relative L2 change across all fields. |
| 8 | Observed rate. Use it only where `rate_valid` is 1. |
| 9 | Cells marked for the next refinement attempt. |

Ignore first-row changes. A uniform rate near 2 means that the last change was about one quarter of the previous one. Comparing two meshes alone cannot give a rate. The plot shows the chosen value against cell count. For a change in element order, also check the number of degrees of freedom. See [hp refinement](penta-help://topic/PENTA-mp-hp).

`levels` counts the starting mesh. `min_levels` delays early stopping. The result retains the last completed solution. Inspect `spatial_converged` and `spatial_status` before reporting it. Try `quantity="flux",boundary="right"` to check the outward power against 6 W at unit thickness.

See [mpconvergence](penta-help://topic/PENTA-command-mpconvergence) and [local refinement](penta-help://topic/PENTA-mp-refinement).
)HELP")},
 {"PENTA-mp-refinement","Refine a Mesh Near a Hot Spot","Toolboxes · Multiphysics Modelling · Refine a Mesh Near a Hot Spot",QStringLiteral(R"HELP(
Local refinement concentrates elements where the solution varies rapidly. Start with a mesh that already resolves the source. An unresolved load can disappear between sample points, leaving little evidence that more cells are needed.

## Locate a narrow source

The heat source peaks near (0.35, 0.7) m. The rim stays at 300 K. Monitor the maximum temperature and plot the relative importance of the cells near the hot spot.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.12);
record m=mpcomponent(mpmodel("Local heater"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"rim","boundary");
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300,
    source="600*exp(-80*((x-0.35)*(x-0.35)+(y-0.7)*(y-0.7)))"));
m=mpboundary(m,"T","rim","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T",options(type="domains"));
record r=mpsolve(study,options(spatial_adaptive=true,max_refinements=2,
    quantity="maximum",mark_fraction=0.5,spatial_rtol=1e-5,field_rtol=1e-5));
display("Levels and stopping reason",r.spatial_levels,r.spatial_status);
display("Maximum temperature (K)",r.spatial_history(:,4));
mpplot(r,options(quantity="spatial_error"));
```

## Control the refinement

`max_refinements=2` allows two refinements after the input mesh. Use either `max_refinements` or `levels`. A `mark_fraction` of 0.5 selects the highest scores until they account for half the total score. Maintaining a conforming mesh can split additional cells. If every score vanishes, Studio tries a uniform comparison.

`spatial_error` averages the monitored coordinate's dimensionless cell indicators at incident nodes. Hot colours locate refinement candidates. Use `mpplot(r)` to see temperatures. Refining straight edges and flat faces preserves the input geometry. Check the initial approximation of curved boundaries separately or use a [quadratic geometry map](penta-help://topic/PENTA-mp-curved).

Limit cost with `max_elements`, `max_dofs`, `max_bytes` or `max_work`. The work limit counts real degrees of freedom across completed solves. A limit can stop the run before the requested accuracy is reached.

Compare with [uniform refinement](penta-help://topic/PENTA-mp-spatial) and [choose an indicator](penta-help://topic/PENTA-mp-indicators).
)HELP")},
 {"PENTA-mp-indicators","Choose Fields and Error Indicators","Toolboxes · Multiphysics Modelling · Choose Fields and Error Indicators",QStringLiteral(R"HELP(
A global measurement can settle while a local field still changes. In this square the voltage is linear and the total Joule power is 8 W. The temperature is curved. Direct refinement to temperature while checking the coupled solution.

## Monitor power and refine for temperature

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Heated conductor"),"strip",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"metal","body");
m=mpphysics(m,"electric_currents","V",options(conductivity=2));
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"V","left","fixed",options(value=2,unit="V"));
m=mpboundary(m,"V","right","fixed",options(value=0,unit="V"));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
m=mpcouple(m,"joule_heating","V","T");
record study=mpstudy(m,"V,T",options(type="domains"));
record r=mpconvergence(study,options(refinement="adaptive",field="T",
    quantity="joule_power",indicator_fields="T",indicator="jump",field_rtol=1e-6));
display("Power (W) and field changes",r.spatial_history(:,4),r.field_changes);
mpplot(r,options(quantity="spatial_error"));
```

## Match the indicator to the problem

| `indicator` | What gives a large contribution |
| --- | --- |
| `"jump"` | Mismatch of normal fluxes across shared edges or faces. |
| `"residual"` | A strong cell source on a large element. This term omits transient storage and boundary loads. |
| `"recovery"` | The element gradient differs from nearby gradients recovered within the same material tag. |
| `"combined"` | The default averages normalised squared contributions of the active families. |

These scores guide refinement. They give no certified error bound. `indicators` describes one monitored coordinate on its own support. `marking_scores` combines the selected fields over the full mesh. Omit `indicator_fields` to include all fields. For algebra fields, `coordinate=1` monitors the first real coordinate. The field comparison still includes every coordinate.

See [coupled heating](penta-help://topic/PENTA-mp-contact-power) and [field tolerances](penta-help://topic/PENTA-mp-replay).
)HELP")},
 {"PENTA-mp-replay","Check a Transient on Successive Meshes","Toolboxes · Multiphysics Modelling · Check a Transient on Successive Meshes",QStringLiteral(R"HELP(
A transient calculation has two resolution scales. First check the time integrator on one mesh. Keep those settings fixed while repeating the same interval on finer meshes. Studio starts each run from the original initial data and compares the fields at the end.

## Track a diffusing concentration

A sealed square starts with a concentration that varies along x. Diffusion smooths the profile and conserves its mean of 1 mol/m³. The mean alone can hide errors in the peak, so compare the final maximum with the exact value.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Diffusion over time"),"sheet",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"fluid","body");
m=mpphysics(m,"transport_diluted_species","A",options(diffusivity=0.1,
    initial="1+0.5*cos(pi*x)"));
record study=mpstudy(m,"A",options(type="transient",method="bdf",
    end_time=1,rtol=1e-8,atol=1e-10,output_times=[0,0.5,1]));
record r=mpconvergence(study,options(quantity="maximum",levels=3,
    spatial_rtol=0.001,spatial_atol=1e-7,field_rtol=0.001,field_atol=1e-7));
real exact=1+0.5*exp(-0.1*acos(-1)*acos(-1));
display("Exact peak and computed peaks",exact,r.spatial_history(:,4));
display("Absolute and relative field changes",r.field_rms,r.field_changes);
mpplot(r,options(quantity="convergence"));
```

## Separate space and time tolerances

`rtol` and `atol` in `mpstudy` control time integration. Mesh comparison accepts a quantity change up to `spatial_atol` plus `spatial_rtol` times the larger magnitude on the two meshes. Check near-zero quantities with a meaningful absolute tolerance.

Every field must also pass. Studio interpolates the coarser solution onto the fine mesh and integrates the squared difference there. `field_rms` gives the root mean square change in study field order. Its limit is `field_atol` plus `field_rtol` times the larger field RMS. `field_changes` gives relative changes. Ignore row one.

For refinement during one trajectory, use [adaptation times](penta-help://topic/PENTA-mp-remesh). If a transient peak matters, compare additional reporting times. Final-time agreement alone cannot resolve an earlier peak. See [adaptive time integration](penta-help://topic/PENTA-mp-adaptive) and [mesh convergence](penta-help://topic/PENTA-mp-spatial).
)HELP")},
 {"PENTA-mp-orders","Solve with Quadratic Finite Elements","Toolboxes · Multiphysics Modelling · Solve with Quadratic Finite Elements",QStringLiteral(R"HELP(
A linear field (P1) varies along a straight line on each edge. A quadratic field (P2) also has a value at the midpoint. P2 can represent a parabola on one straight element. It adds unknowns and increases the work of each solve.

## Test a known profile

A plate releases 12 W/m³. The vertical walls stay at 300 K and the horizontal edges are insulated. With conductivity 1 W/(m·K) the exact solution is $T=300+6x(1-x)$ K for $x$ in metres. Its mean is 301 K.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.32);
record m=mpcomponent(mpmodel("Warm plate"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,source=12,initial=300));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record sol=mpsolve(mpstudy(m,"T",options(order=2)));
display("Field order, geometry order, unknowns",sol.order,sol.geometry_order,sol.dofs);
display("Temperature at the centre (K)",mpprobe(sol,[0.5,0.5]));
assert(abs(mpaverage(sol)-301)<1e-6);
mpplot(sol);
```

## Inspect the result

The [centre probe](penta-help://topic/PENTA-command-mpprobe) should read 301.5 K. Run again with `order=1` and remove the exactness assertion. Compare the two results on the same mesh. Use [quadratic heat transfer](examples/multiphysics/mesh-refinement/quadratic-heat-transfer/quadratic-heat-transfer.p) for a direct comparison at 65 points.

| Element | Linear nodes | Quadratic nodes |
| --- | --- | --- |
| Edge | 2 | 3 |
| Triangle | 3 | 6 |
| Tetrahedron | 4 | 10 |

A field shares edge values between adjoining elements within its support. Use `points` and `values` for the field's samples, including independent edge nodes. The mesh connectivity still describes the original corners. `dofs` counts real degrees of freedom for that field, including all coordinates of an algebra value.

Use `order=2` in [mpstudy](penta-help://topic/PENTA-command-mpstudy) to apply P2 throughout. Omitting the order retains the standard linear formulation on a linear mesh. The [charged capacitor](examples/multiphysics/mesh-refinement/quadratic-capacitor/quadratic-capacitor.p) tests a quadratic potential in three dimensions. The [quaternion example](examples/multiphysics/algebra-valued-fields/quadratic-quaternion-diffusion/quadratic-quaternion-diffusion.p) checks all four coordinates against a Hamilton product.

See [mixed orders](penta-help://topic/PENTA-mp-mixed), [geometry order](penta-help://topic/PENTA-mp-curved) and [numerical integration](penta-help://topic/PENTA-mp-quadrature).
)HELP")},
 {"PENTA-mp-curved","Resolve Curved Walls and Interfaces","Toolboxes · Multiphysics Modelling · Resolve Curved Walls and Interfaces",QStringLiteral(R"HELP(
A fine temperature interpolation can still give the wrong total heat flow if the wall has the wrong area. The geometry order controls how the mesh follows CAD curves and surfaces. The field order controls how the solution varies inside each element.

## Compare volumes before solving

The cylinder below has radius 1 m and length 2 m. Its volume is $2\pi$ m³. Use the same target size in both meshes and compare the errors.

```p
record rod=cadcylinder(0,0,0,1,2);
record flat=cadmesh(rod,0.46);
record curved=cadmesh(rod,0.46,options(geometry_order=2));
display("CAD, straight and curved volumes",rod.volume,flat.measure,curved.measure);
display("Relative volume errors",abs(flat.measure/rod.volume-1),
    abs(curved.measure/rod.volume-1));
assert(curved.geometry_order==2);
```

## Select both orders

Use `geometry_order=2` on [cadmesh](penta-help://topic/PENTA-command-cadmesh) and `order=2` on [mpstudy](penta-help://topic/PENTA-command-mpstudy) for a quadratic isoparametric study. Both geometry and solution then use quadratic basis functions. Use `geometry_order=1` for straight edges and planar faces. Raising only the field order leaves a faceted boundary unchanged.

The geometry map determines position, normals and integration weights. The CAD mesh keeps corner connectivity. Each row of `midpoints` gives two one-based endpoint indices followed by the mapped edge node's coordinates. The display samples the mapped field for drawing. Refinement restricts the existing map to child cells. To approximate the CAD wall more closely, generate a fresh mesh at a smaller target size and compare its measure.

## Diagnose a difficult shape

A quadratic face still approximates a sphere. Compare physical volume, probe values and integrated flux on more than one mesh. Curving an excessively coarse cell near a tight bend may invert the element. If Studio rejects a mapping, reduce the target mesh size at the feature before increasing solver limits.

Try the [curved cylinder](examples/multiphysics/mesh-refinement/curved-cylinder/curved-cylinder.p), [spherical shell](examples/multiphysics/mesh-refinement/curved-spherical-shell/curved-spherical-shell.p), [nuclear interface](examples/multiphysics/cell-modelling/curved-nuclear-transport/curved-nuclear-transport.p) and [branched domain](examples/multiphysics/cell-modelling/curved-branched-cell/curved-branched-cell.p). The last two use scaled parameters for numerical experiments.
)HELP")},
 {"PENTA-mp-mixed","Mix Linear and Quadratic Fields","Toolboxes · Multiphysics Modelling · Mix Linear and Quadratic Fields",QStringLiteral(R"HELP(
A coupled study can resolve a rapidly varying field with quadratic functions while a second field uses linear functions. Give [mpstudy](penta-help://topic/PENTA-command-mpstudy) one order per field in the same order as the comma-separated names.

## Couple two concentrations

Here one mole of A converts to B in a closed unit volume. The initial concentration is uniform. This isolates the reaction and the transfer of amount between the two approximation spaces.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.3);
record m=mpcomponent(mpmodel("Transfer"),"chamber",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"fluid","body");
m=mpphysics(m,"chemical_reaction","A",options(diffusivity=0.1,initial=1));
m=mpphysics(m,"chemical_reaction","B",options(diffusivity=0.1,initial=0));
m=mpreaction(m,"A,B",[-1,1],"A","mol/(m^3*s)");
record study=mpstudy(m,"A,B",options(type="transient",orders=[2,1],
    end_time=0.5,step=0.1));
record a=mpsolve(study);
record b=mpresult(a,"B");
display("Requested field orders",a.field_orders);
display("A and B degrees of freedom",a.dofs,b.dofs);
assert(a.order==2 && b.order==1 && a.dofs>b.dofs);
display("Total amount in moles",a.stored+b.stored);
assert(abs(a.stored(end)+b.stored(end)-1)<1e-7);
```

## Compare like quantities

The two fields have different numbers of samples. Use `stored` to check the total inventory, [mpaverage](penta-help://topic/PENTA-command-mpaverage) for means, or [mpprobe](penta-help://topic/PENTA-command-mpprobe) at the same physical points. Adding node arrays directly only makes sense when the layouts agree.

- Use either `order` or `orders` in the study. Each entry must be 1 or 2.
- Each vector or algebra field takes one entry shared by all of its real coordinates.
- `field_orders` lists the field settings. `order` gives the largest local degree of the selected result. `element_orders` lists degrees in that field's element order.
- The **result** member `orders` records adaptive BDF time orders. Read `field_orders` for space.

Try [mixed-order reaction and diffusion](examples/multiphysics/mesh-refinement/mixed-order-reaction-diffusion/mixed-order-reaction-diffusion.p) with a nonuniform initial concentration and [mesh changes during time integration](penta-help://topic/PENTA-mp-remesh).
)HELP")},
 {"PENTA-mp-quadrature","Choose Quadrature and Check Integration","Toolboxes · Multiphysics Modelling · Choose Quadrature and Check Integration",QStringLiteral(R"HELP(
Quadrature approximates an integral by evaluating a law at selected points inside each element. The quadrature degree specifies polynomial exactness on the reference element. It does not control the number of nodes of the physical field.

## Integrate a nonpolynomial source

A heat source $e^x$ in a unit square of unit thickness supplies $e-1$ watts. The source integral can be checked independently of the temperature error. Keep the mesh and the field order fixed while changing the quadrature degree.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.32);
record m=mpcomponent(mpmodel("Warm plate"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,source="exp(x)",initial=300));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record low=mpsolve(mpstudy(m,"T",options(order=2,quadrature=4)));
record high=mpsolve(mpstudy(m,"T",options(order=2,quadrature=8)));
real exact=exp(1)-1;
display("Source integral errors (W)",abs(low.integral-exact),abs(high.integral-exact));
display("Change of mean temperature (K)",abs(mpaverage(low)-mpaverage(high)));
assert(abs(high.integral-exact)<1e-7);
```

## Decide when to override the default

Leave `quadrature` out of [mpstudy](penta-help://topic/PENTA-command-mpstudy) for automatic selection. To test sensitivity, specify an integer from 4 through 12. Increasing it adds work to each assembly. Coefficient laws, gradients and curved mappings all affect the integrand. For nonpolynomial laws, compare two degrees and track a physically relevant output.

In a quadratic transient, the consistent mass matrix couples basis functions through integrated products. Equal shares at just the corner nodes would miss the quadratic edge functions. Use independent checks for conservation, integration accuracy and time stepping.

See [electrothermal feedback](examples/multiphysics/mesh-refinement/quadratic-joule-heating/quadratic-joule-heating.p), [curved geometry](penta-help://topic/PENTA-mp-curved) and [time tolerances](penta-help://topic/PENTA-mp-adaptive).
)HELP")},
 {"PENTA-mp-remesh","Refine During a Transient Study","Toolboxes · Multiphysics Modelling · Refine During a Transient Study",QStringLiteral(R"HELP(
A concentration front can move while the simulation runs. Schedule times at which Studio examines the current solution, refines selected cells and continues from the transferred state. This follows one trajectory through several meshes.

## Refine twice during a decay

Use an insulated square with a first-order sink. A nonuniform initial condition gives the refinement algorithm a spatial signal. The integrated amount must decay as $M(t)=M(0)e^{-t}$.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.32);
record m=mpcomponent(mpmodel("Decay"),"square",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"water","body");
m=mpphysics(m,"chemical_reaction","A",options(diffusivity=0.1,
    initial="1+0.5*cos(pi*x)",source="-A"));
record study=mpstudy(m,"A",options(type="transient",method="bdf",order=2,
    end_time=1,output_times=linspace(0,1,11),rtol=1e-7,atol=1e-9,
    adapt_times=[0.3,0.6],adapt_fraction=0.5));
record r=mpsolve(study);
display("Mesh changes",r.adapt_history);
matrix drift=max(abs(r.stored/r.stored(1)-exp(-r.times)));
display("Largest inventory discrepancy",drift(1));
assert(size(r.adapt_history,1)==2 && drift(1)<1e-5);
```

## Read the mesh history

Each row of `adapt_history` gives the time in seconds, old and new cell counts, old and new real degrees of freedom and number marked. A conforming refinement may also split neighbours. Earlier output fields are interpolated onto the final grid for comparison. This cannot recover missing spatial detail from early times.

- Set 1 to 12 strictly increasing `adapt_times` inside the time interval. The endpoints are excluded. `output_times` controls reporting.
- `adapt_fraction` defaults to 0.5. It controls the fraction of the marking score to cover. Specify a value greater than zero and at most one.
- Use `max_elements`, `max_dofs` and `max_bytes` in [mpstudy](penta-help://topic/PENTA-command-mpstudy) to limit the study. Their respective ceilings are 100,000 cells, 100,000 real degrees of freedom and 536,870,912 bytes.
- Each change restarts the time integrator with the transferred state. Check the inventory and compare against a second schedule. This mode refines only.

For a separate mesh convergence experiment, remove `adapt_times` and `adapt_fraction` and [replay the interval](penta-help://topic/PENTA-mp-replay). An outer mesh loop cannot be combined with scheduled changes. Try the [mixed-order conversion](examples/multiphysics/mesh-refinement/mixed-order-reaction-diffusion/mixed-order-reaction-diffusion.p) example.
)HELP")},
 {"PENTA-mp-hp","Combine Mesh Refinement and Order Enrichment","Toolboxes · Multiphysics Modelling · Combine Mesh Refinement and Order Enrichment",QStringLiteral(R"HELP(
The letter $h$ denotes cell size and $p$ the degree of the local field approximation. A smaller cell can resolve a localised feature. A higher degree can capture smooth curvature while keeping the cell. An hp study can do both.

## Let the solver choose

This smooth plate has exact mean $300+2/\pi$ K. Start with linear functions. Inspect how the solver distributes degrees of freedom on subsequent levels.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.34);
record m=mpcomponent(mpmodel("Warm plate"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,source="pi*pi*sin(pi*x)",initial=300));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T",options(order=1));
record r=mpconvergence(study,options(refinement="hp",field="T",
    quantity="mean",levels=3,min_levels=3));
display("Refinement decisions",r.hp_history);
display("Mean discrepancy (K)",abs(mpaverage(r)-(300+2/acos(-1))));
mpplot(r,options(quantity="convergence"));
```

## Interpret the decisions

| Columns of `hp_history` | Meaning |
| --- | --- |
| 1 to 3 | Level and counts of linear and quadratic cells |
| 4 and 5 | Cells selected for subdivision and promotion |
| 6 | Signed estimate when using a goal indicator |

Smooth marked regions can receive quadratic functions. The method refines marked nonsmooth cells and cells already at order 2 by subdivision. A continuous field must agree across the edge shared by two adjoining cells. A linear neighbour can therefore constrain a quadratic edge value. Local changes need not produce the same number of new unknowns.

Read `element_orders` for the final field and column 3 of `spatial_history` for the real DOFs at each level. Increasing the order can improve a solution without increasing the cell count. A rate based on uniform mesh halving does not apply here.

See [goal-oriented marking](penta-help://topic/PENTA-mp-goal) and [compare P1, P2 and hp](examples/multiphysics/mesh-refinement/quadratic-convergence/quadratic-convergence.p).
)HELP")},
 {"PENTA-mp-goal","Estimate Error in a Chosen Output","Toolboxes · Multiphysics Modelling · Estimate Error in a Chosen Output",QStringLiteral(R"HELP(
A small residual near one boundary may matter more to a chosen measurement than a larger residual elsewhere. A goal-oriented study weights contributions by how the selected output responds to them. The auxiliary sensitivity problem is called an adjoint or dual problem.

## Target a mean

On a uniformly heated square the exact mean temperature is 301 K. Use that value to check the observed error independently of the estimate. Keep the study stationary.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.32);
record m=mpcomponent(mpmodel("Warm plate"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,source=12,initial=300));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T",options(order=1));
record r=mpconvergence(study,options(refinement="adaptive",indicator="goal",
    field="T",quantity="mean",mark_fraction=0.5,min_levels=2,levels=2));
display("Number of goal contributions",numel(r.goal_indicators));
display("Observed mean discrepancy (K)",abs(mpaverage(r)-301));
display("Change history",r.spatial_history);
```

## Use the estimate carefully

Choose `quantity="mean"` for a support average or `quantity="integral"` for the integrated field. Set `field` to the monitored field. Goal-based marking is available for stationary studies. Use `refinement="adaptive"` for local subdivision or `refinement="hp"` to also allow degree increases.

The signed estimate in an hp study is reported in column 6 of `hp_history`. `goal_indicators` gives nonnegative volume-cell contributions for marking before cancellation. Their sum can exceed the magnitude of the signed estimate. The estimate does not certify an error bound. Always check `spatial_status` and compare with an independent value or an additional resolution.

See [hp refinement](penta-help://topic/PENTA-mp-hp), [ordinary indicators](penta-help://topic/PENTA-mp-indicators) and [the three-strategy study](examples/multiphysics/mesh-refinement/quadratic-convergence/quadratic-convergence.p).
)HELP")},

 {"PENTA-mp-solid","Solid Mechanics","Toolboxes · Multiphysics Modelling · Solid Mechanics",QStringLiteral(R"HELP(
A solid study finds a displacement vector at each mesh node. Strain measures changes of shape and size. A material law relates those changes to internal forces per unit area, or stress. At equilibrium those forces balance the applied loads and the support reactions.

## Stretch a rectangular bar

Here the bar is 2 m long, 1 m high and 1 m thick. The left end is clamped. The right end carries 1 MPa of tension. With zero Poisson ratio the bar has no lateral contraction, so the clamp allows a uniform axial strain.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.25);
record m=mpcomponent(mpmodel("Pull test"),"bar",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"sample","body",options(young_modulus=1e9,poisson_ratio=0));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","left","fixed");
m=mpboundary(m,"u","right","traction",options(value=[1e6,0],unit="Pa"));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
matrix tip=mpprobe(sol,[2,0.5]);
assert(abs(tip(1,1)-0.002)<1e-8);
display("Displacement (m) and support force (N)",tip,mpforce(sol,"left"));
figure(1);
clf();
mpplot(sol,options(quantity="displacement_x",deformation_scale=100,show_original=true));
axis("equal");
title("Axial displacement (m), 100x motion");
```

The strain is stress divided by Young's modulus, or 0.001. The loaded end moves 2 mm, and the left support balances 1 MN. Display magnification affects only the drawing.

## Choose a model

| Mode | Physical assumption |
| --- | --- |
| `plane_stress` | The faces of a thin sheet are free in the thickness direction. |
| `plane_strain` | The cross-section has no out-of-plane strain, as in a long axially confined cylinder. |
| `3d` | Three displacement components vary across a tetrahedral mesh. |

Choose the mode explicitly. The defaults are plane strain on triangles and 3D on tetrahedra. Give every region an elastic material. Regions sharing nodes are bonded. For small strains begin with `linear_elastic`. Use `order=1` for linear or `order=2` for quadratic displacement. Refine the mesh or compare orders before relying on a peak stress.

See [supports and loading](penta-help://topic/PENTA-mp-solid-loads), [directional materials](penta-help://topic/PENTA-mp-solid-materials), [stress plots](penta-help://topic/PENTA-mp-solid-results), the [cantilever](examples/multiphysics/solid-mechanics/cantilever-beam/cantilever-beam.p) and the [plate with a hole](examples/multiphysics/solid-mechanics/perforated-plate-stress/perforated-plate-stress.p).
)HELP")},

 {"PENTA-mp-solid-loads","Supports, Loads and Reactions","Toolboxes · Multiphysics Modelling · Supports, Loads and Reactions",QStringLiteral(R"HELP(
A support prevents selected motion. A load applies force. Leave an exterior face without a mechanical condition for zero traction. Choose enough independent supports to suppress translation and rotation while preserving the motion of interest.

## Apply pressure to a confined cross-section

The vertical sides prevent horizontal motion. The bottom prevents downward motion. Pressure acts into the top edge. A 2 m edge at unit thickness under 5 kPa gives a downward load of 10 kN.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.25);
record m=mpcomponent(mpmodel("Pull test"),"bar",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpselect(m,"base","boundary",options(box=[0,0,0,2,0,0]));
m=mpselect(m,"top","boundary",options(box=[0,1,0,2,1,0]));
m=mpmaterial(m,"solid","body",options(young_modulus=1e8,poisson_ratio=0.25));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_strain"));
m=mpboundary(m,"u","left","roller",options(axis="x"));
m=mpboundary(m,"u","right","roller",options(axis="x"));
m=mpboundary(m,"u","base","roller",options(axis="y"));
m=mpboundary(m,"u","top","pressure",options(value=5000,unit="Pa"));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
matrix support=mpforce(sol,"base");
assert(abs(support(2)-10000)<1e-3);
display("Applied and support forces (N)",sol.applied_force,sol.reaction_force);
```

## Set a mechanical boundary

| Condition | Final argument of `mpboundary` |
| --- | --- |
| `fixed` | Omit options to fix every displacement component at zero. |
| `roller` | `options(axis="y")` sets vertical displacement to zero. |
| `displacement` | `options(axis="x",value=1,unit="mm")` moves one component. Omit the axis and supply a vector for all components. |
| `traction` | `options(value=[1000,0],unit="Pa")` pulls horizontally. |
| `pressure` | Positive pressure points into the solid. On a cavity wall this points away from the cavity. |

In `mpphysics`, `body_force` gives force per volume in N/m³. Use `gravity` in m/s² with `density` in kg/m³ on each material. Supply two components in 2D or three in 3D.

`mpforce` sums reactions at nodes on a named boundary. Adjacent selections may share nodes. Use `reaction_force` for the total and `reaction_moment` for its moment about the origin. Check the sign against [cylinder pressure](examples/multiphysics/solid-mechanics/pressurised-cylinder/pressurised-cylinder.p) or [spherical pressure](examples/multiphysics/solid-mechanics/pressurised-spherical-shell/pressurised-spherical-shell.p).
)HELP")},

 {"PENTA-mp-solid-materials","Directional and Composite Materials","Toolboxes · Multiphysics Modelling · Directional and Composite Materials",QStringLiteral(R"HELP(
Assign a material on each selected region. A jump in stiffness can produce a jump in strain even when displacement is continuous. This is why the [bonded cubes](examples/multiphysics/solid-mechanics/composite-elastic-block/composite-elastic-block.p) extend by different amounts under a common load.

## Pull along the first material axis

An orthotropic solid has different stiffnesses along three perpendicular axes. In this test there is no lateral contraction. Loading along x tests the first modulus directly.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.25);
record m=mpcomponent(mpmodel("Pull test"),"bar",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"sample","body",options(material_model="orthotropic",
    constants=[2e9,1e9,1e9,0,0,0,4e8,4e8,4e8]));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","left","fixed");
m=mpboundary(m,"u","right","traction",options(value=[1e6,0],unit="Pa"));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
matrix u=mpprobe(sol,[2,0.5]);
assert(abs(u(1,1)-0.001)<1e-8);
display("End displacement (m)",u);
```

Doubling the first modulus from 1 to 2 GPa halves the extension in the [isotropic pull test](penta-help://topic/PENTA-mp-solid). The prescribed traction remains unchanged.

## Choose parameters

* For isotropic elasticity use `young_modulus` in Pa and dimensionless `poisson_ratio`, or give `shear_modulus` and `bulk_modulus` in Pa.
* For `orthotropic` use `constants=[E1,E2,E3,nu12,nu23,nu13,G12,G23,G13]`. The first three and last three constants are moduli in Pa. The middle three are Poisson ratios.
* For `anisotropic` give a symmetric positive-definite 6 by 6 stiffness matrix in Pa. The column order is xx, yy, zz, xy, yz, xz with engineering shear strains. A tensor shear strain must be doubled before it enters this matrix.

These parameters refer to the coordinate axes. A material-specific `material_model` overrides the field default. The [deformable cell](examples/multiphysics/cell-modelling/deformable-cell-with-nucleus/deformable-cell-with-nucleus.p) compares a homogeneous object with one containing a stiffer inclusion. See [mixed pressure](penta-help://topic/PENTA-mp-solid-mixed) if a material strongly resists volume change.
)HELP")},

 {"PENTA-mp-solid-mixed","Mixed Displacement and Pressure","Toolboxes · Multiphysics Modelling · Mixed Displacement and Pressure",QStringLiteral(R"HELP(
When Poisson's ratio approaches one half, a material can change shape much more easily than it changes volume. Low-order displacement elements may resist bending too strongly. This numerical effect is called volumetric locking.

## Solve for pressure as well as displacement

The mixed formulation uses quadratic displacement (P2) and continuous linear pressure (P1). Pressure is positive in compression. Its unknowns occupy the corner nodes. Edge displacement nodes have no extra pressure unknowns.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.25);
record m=mpcomponent(mpmodel("Pull test"),"bar",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"sample","body",options(young_modulus=1e6,poisson_ratio=0.4999));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_strain",formulation="mixed"));
m=mpboundary(m,"u","left","fixed");
m=mpboundary(m,"u","right","traction",options(value=[0,-100],unit="Pa"));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
matrix tip=mpprobe(sol,[2,0.5]);
assert(tip(1,2)<0 && sol.pressure_dofs>0);
display("Tip motion and pressure unknowns",tip,sol.pressure_dofs);
figure(1);
clf();
mpplot(sol,options(quantity="pressure"));
axis("equal");
title("Mixed pressure (Pa)");
```

## Check the formulation

Select `formulation="mixed"` with `order=2` in plane strain or 3D. Exact incompressibility at Poisson ratio 0.5 requires a mixed formulation. A pressure gauge fixes a reference when the absolute level is undetermined. Inspect `pressure_gauges` on the solution.

Use isotropic linear elasticity, Neo-Hookean, Mooney–Rivlin, Yeoh or Ogden materials for mixed pressure. Plane stress, directional materials, Saint Venant–Kirchhoff and custom energies require the displacement formulation. The default `solver="auto"` selects a linear solver. Explicit choices are `direct`, `minres` and `gmres`. Check the residual and iteration count after changing solvers.

The solved pressure is a variable enforcing the volume relation. The plotted `hydrostatic_pressure` is computed from cell stress. These quantities live on different parts of the mesh.

Run [nearly incompressible bending](examples/multiphysics/solid-mechanics/nearly-incompressible-solid/nearly-incompressible-solid.p). Compare displacement-only and mixed results on the same mesh. Repeat after refinement and check the [support reaction](penta-help://topic/PENTA-mp-solid-loads) in each case.
)HELP")},

 {"PENTA-mp-solid-thermal","Thermal Expansion and Actuation","Toolboxes · Multiphysics Modelling · Thermal Expansion and Actuation",QStringLiteral(R"HELP(
A heated material would expand by a strain equal to its linear expansion coefficient times its change from the stress-free temperature. A support can turn that free strain into a stress.

## Transfer a temperature field

Solve for temperature in kelvins on the whole component. This study holds the left edge at 350 K and insulates the other edges by default. The resulting uniform 50 K rise moves the right edge of a 1 m plate by 0.5 mm.

```p
% A square plate reaches a uniform 350 K. The stress-free state is at 300 K.
record grid=cadmesh(cadrectangle(0,0,1,1),0.20);
record m=mpcomponent(mpmodel("Thermal strain"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"bottom","boundary",options(box=[0,0,0,1,0,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"alloy","body",options(young_modulus=2e9,poisson_ratio=0.25));
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"T","left","fixed",options(value=350,unit="K"));
record heat=mpsolve(mpstudy(m,"T",options(order=2)));

% Left and bottom rollers suppress rigid motion but allow free expansion.
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","left","roller",options(axis="x"));
m=mpboundary(m,"u","bottom","roller",options(axis="y"));
m=mpcoupling(m,"thermal_expansion","T","u",options(alpha=1e-5,
    reference_temperature=300,solution=heat));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
matrix tip=mpprobe(sol,[1,0.5]);
assert(abs(tip(1,1)-0.0005)<1e-8);
display("Right edge motion (m)",tip(1,1));
```

`mpcoupling` reads `solution=heat` at mechanical integration points on the same reference mesh. Supply `alpha` in inverse kelvins and `reference_temperature` in kelvins. For different materials pass a vector of coefficients in assignment order, as in the [bimetallic strip](examples/multiphysics/solid-mechanics/bimetallic-strip/bimetallic-strip.p).

## Combine electricity, heat and deformation

For a single study, connect electrical loss using `mpcouple` with `"joule_heating"`. Declare the mechanical link with `mpcoupling`, omit `solution` and pass `"V,T,u"` to `mpstudy`. The voltage and heat solve precedes the stationary displacement solve. Read displacement directly from the result and select the temperature with `mpresult(sol,"T")`. Deformation does not feed back into the driver mesh.

Try [restraining the hot plate](examples/multiphysics/solid-mechanics/thermal-expansion/thermal-expansion.p), [checking an actuator's power](examples/multiphysics/solid-mechanics/electrothermal-actuator/electrothermal-actuator.p) or [animating the strip](penta-help://topic/PENTA-mp-solid-movie).
)HELP")},

 {"PENTA-mp-solid-swelling","Chemical Swelling","Toolboxes · Multiphysics Modelling · Chemical Swelling",QStringLiteral(R"HELP(
A material can expand when it absorbs a solute. A simple model treats the local stress-free linear strain as the concentration change multiplied by a coefficient. The coefficient is a material assumption and must be supplied.

## Check a uniform change

A unit square equilibrates at 3 mol/m³. A reference of 2 mol/m³ and a coefficient of 0.003 m³/mol give a free strain of 0.003. Two rollers allow that expansion while removing rigid motion.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.12);
record m=mpcomponent(mpmodel("Chemical swelling"),"sample",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"edges","boundary");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"bottom","boundary",options(box=[0,0,0,1,0,0]));
m=mpmaterial(m,"gel","body",options(young_modulus=1e6,poisson_ratio=0.3));
m=mpphysics(m,"transport_diluted_species","c",options(diffusivity=0.1,initial=2));
m=mpboundary(m,"c","edges","fixed",options(value=3,unit="mol/m^3"));
record species=mpsolve(mpstudy(m,"c",options(order=2)));

m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","left","roller",options(axis="x"));
m=mpboundary(m,"u","bottom","roller",options(axis="y"));
m=mpcoupling(m,"chemical_swelling","c","u",options(beta=0.003,
    reference_concentration=2,solution=species));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
matrix corner=mpprobe(sol,[1,1]);
assert(abs(corner(1,1)-0.003)<1e-7 && abs(corner(1,2)-0.003)<1e-7);
display("Corner displacement (m)",corner);
```

## Try a spatial profile

In [chemical swelling](examples/multiphysics/solid-mechanics/chemical-swelling/chemical-swelling.p) the edge concentration varies with position. The exact displacement is cubic, so quadratic elements have a small measurable error. Reduce the mesh size and compare the two midline errors separately.

Use `solution` to supply the scalar concentration on the matching reference volume. Alternatively, leave it out of `mpcoupling` and include both `"c,u"` in the study. Use one `beta` for the component or one per material in declaration order. The mechanics study does not change the species transport equation. See [thermal expansion](penta-help://topic/PENTA-mp-solid-thermal) for the corresponding temperature coupling.
)HELP")},

 {"PENTA-mp-hyperelastic","Finite Strain and Hyperelasticity","Toolboxes · Multiphysics Modelling · Finite Strain and Hyperelasticity",QStringLiteral(R"HELP(
A hyperelastic solid stores energy as a function of deformation. This permits finite stretches and rotations. The deformation gradient is the identity plus the displacement gradient. Its determinant J is the local ratio of current volume to reference volume. A nonpositive J is inadmissible.

## Compress a confined specimen

A vertical movement of −0.1 m compresses a unit square. Side rollers keep the width fixed. Plane strain keeps the thickness fixed. The resulting volume ratio should be 0.9 throughout the solid.

```p
% Plane strain. Side rollers prevent lateral expansion. The lower face
% stays at y=0 and the upper face moves down by a prescribed distance.
record grid=cadmesh(cadrectangle(0,0,1,1),0.35);
record m=mpcomponent(mpmodel("Confined compression"),"sample",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpselect(m,"base","boundary",options(box=[0,0,0,1,0,0]));
m=mpselect(m,"top","boundary",options(box=[0,1,0,1,1,0]));
m=mpmaterial(m,"rubber","body",options(shear_modulus=5e5,bulk_modulus=1e6));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_strain",material_model="neo_hookean"));
m=mpboundary(m,"u","left","roller",options(axis="x"));
m=mpboundary(m,"u","right","roller",options(axis="x"));
m=mpboundary(m,"u","base","roller",options(axis="y"));
m=mpboundary(m,"u","top","displacement",options(axis="y",value=-0.1,unit="m"));
record sol=mpsolve(mpstudy(m,"u",options(order=2,load_steps=5)));
matrix error_J=max(abs(sol.volume_ratio-0.9));
assert(error_J(1)<1e-6);
display("Reaction (N), energy (J)",mpforce(sol,"top"),sol.strain_energy);
```

## Choose a law and check convergence

Set `material_model` to `neo_hookean` or `saint_venant_kirchhoff` for models specified by elastic moduli. Other isotropic laws use `constants` with their material coefficients.

| Model | Coefficient order | Small-strain shear modulus |
| --- | --- | --- |
| `mooney_rivlin` | C10, C01 | Twice the sum of C10 and C01 |
| `yeoh` | C10, C20, C30 | Twice C10 |
| `ogden` | Pairs of shear coefficients and nonzero stretch exponents | Sum of the shear coefficients |

Use moduli and energy coefficients in Pa. Ogden exponents are dimensionless. Give a positive `bulk_modulus` with the coefficients. If you also give `shear_modulus`, it must agree with the table. For example, `constants=[2e5,5e4]` for Mooney–Rivlin implies a shear modulus of 500 kPa. See [mixed pressure](penta-help://topic/PENTA-mp-solid-mixed) for the incompressible limit.

Use `load_steps` to ramp prescribed actions to their final values. These increments describe a sequence of equilibria. They have no physical duration. Inspect `history` against `load_history` for the residuals at each load factor. If equilibrium fails, reduce the increment, inspect constraints and check element distortion.

See [custom energy](penta-help://topic/PENTA-mp-energy) and [compare both reactions](examples/multiphysics/solid-mechanics/hyperelastic-compression/hyperelastic-compression.p).
)HELP")},

 {"PENTA-mp-energy","Custom Strain Energy","Toolboxes · Multiphysics Modelling · Custom Strain Energy",QStringLiteral(R"HELP(
Use `mpenergy` when a stored-energy density is easier to specify than a stress tensor. Supply a scalar expression after declaring the solid field. Studio differentiates it for the stress and tangent in the nonlinear solve.

## Recover a Neo-Hookean energy

This example stretches a 2 m specimen with side motion suppressed. The modified invariant I1bar describes distortion. The penalty on the volume ratio J controls compressibility.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.25);
record m=mpcomponent(mpmodel("Pull test"),"bar",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpselect(m,"bottom","boundary",options(box=[0,0,0,2,0,0]));
m=mpselect(m,"top","boundary",options(box=[0,1,0,2,1,0]));
m=mpmaterial(m,"solid","body",options(shear_modulus=5e5,bulk_modulus=1e6));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_strain"));
m=mpenergy(m,"u","mu/2*(I1bar-3)+K/2*(J-1)^2");
m=mpboundary(m,"u","left","roller",options(axis="x"));
m=mpboundary(m,"u","bottom","roller",options(axis="y"));
m=mpboundary(m,"u","top","roller",options(axis="y"));
m=mpboundary(m,"u","right","displacement",options(axis="x",value=0.2,unit="m"));
record sol=mpsolve(mpstudy(m,"u",options(order=1,load_steps=4)));
matrix error_J=max(abs(sol.volume_ratio-1.1));
assert(error_J(1)<1e-6);
display("Stored energy (J)",sol.strain_energy);
```

## Define and check a material

`I1` and `I2` are invariants of the right Cauchy–Green tensor. Their isochoric forms are `I1bar` and `I2bar`. `J` is the determinant of the deformation gradient. The Lamé coefficients are `lambda` and `mu`. `K` is the bulk modulus. Use energy per unit reference volume in J/m³ and the displacement formulation for custom energy.

Check a stress-free reference state and an independently calculated reaction before using a new law in a complex model. An accepted expression alone does not establish material stability. The [compression example](examples/multiphysics/solid-mechanics/hyperelastic-compression/hyperelastic-compression.p) compares a formula with the [built-in model](penta-help://topic/PENTA-mp-hyperelastic).
)HELP")},

 {"PENTA-mp-solid-results","Stress, Strain and Section Plots","Toolboxes · Multiphysics Modelling · Stress, Strain and Section Plots",QStringLiteral(R"HELP(
Look at stress and displacement separately. Displacement is a continuous nodal field across a bonded joint. Stress and strain are cell averages and can jump between materials. Use a section to inspect an interior rather than relying on an exterior colour map.

## Cut through a bonded block

```p
% Two bonded cubes have a common axial stress and different strains.
% Zero Poisson ratios make a piecewise affine solution exact in 3D.
record block=cadfragment(cadbox(0,0,0,2,1,1),cadbox(0,0,0,1,1,1));
record grid=cadmesh(block,0.30);
record m=mpcomponent(mpmodel("Bonded blocks"),"bar",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,1]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,1]));
m=mpselect(m,"clamp","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"endface","boundary",options(box=[2,0,0,2,1,1]));
m=mpmaterial(m,"soft","left",options(young_modulus=1e9,poisson_ratio=0));
m=mpmaterial(m,"stiff","right",options(young_modulus=4e9,poisson_ratio=0));
m=mpphysics(m,"solid_mechanics","u",options(mode="3d"));
m=mpboundary(m,"u","clamp","fixed");
m=mpboundary(m,"u","endface","traction",options(value=[1e6,0,0],unit="Pa"));
record sol=mpsolve(mpstudy(m,"u",options(order=1)));
figure(1);
clf();
mpslice(sol,options(quantity="strain_xx",plane="xy",position=0.5));
axis("equal");
title("Axial strain at mid-depth");
display("Stored energy (J)",sol.strain_energy);
```

The stress is 1 MPa in each cube. The axial strain falls by a factor of four at the joint. Use `mpplot` with `clip="below"` or `clip="above"` and the same plane and position to keep part of a 3D volume. For `xy`, `xz` or `yz`, position gives z, y or x in metres, respectively.

## Choose a quantity

* `values` contains nodal displacement components in metres. `displacement` is their magnitude. Use `mpprobe` with one reference point per row or plot `displacement_x`, `displacement_y` or `displacement_z`.
* `stress` stores Cauchy stress in Pa. `strain` stores infinitesimal or Green–Lagrange strain. Both use xx, yy, zz, xy, yz, xz. Plot individual entries such as `stress_xy` or `strain_xx`.
* `von_mises`, `max_shear`, `hydrostatic_pressure` and `principal_stress_1` describe the local stress state. Principal values run from largest to smallest. Hydrostatic pressure is positive in compression.
* `strain_energy_density` has units J/m³. `strain_energy` is the total in joules. `volume_ratio` measures the change in volume.

For `mpplot` set `vectors="displacement"` or `vectors="principal_stress_1"` and bound clutter with `max_arrows`. Repeated principal stresses have no unique principal direction. Set `show_mesh=true` for element edges or `show_original=true` with `deformation_scale` for a reference outline.

Try the [bonded cubes](examples/multiphysics/solid-mechanics/composite-elastic-block/composite-elastic-block.p) or [clip a solid with a stiff nucleus](examples/multiphysics/cell-modelling/deformable-cell-with-nucleus/deformable-cell-with-nucleus.p).
)HELP")},

 {"PENTA-mp-solid-movie","Animate a Deformation","Toolboxes · Multiphysics Modelling · Animate a Deformation",QStringLiteral(R"HELP(
Use a fixed set of axes and vary the deformation scale to illustrate a proportional load. For a linear material this gives the shape at each fraction of the final load. The plotted scalar values below remain those at the final load.

## Capture a sequence in memory

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.25);
record m=mpcomponent(mpmodel("Pull test"),"bar",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"sample","body",options(young_modulus=1e9,poisson_ratio=0));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","left","fixed");
m=mpboundary(m,"u","right","traction",options(value=[1e6,0],unit="Pa"));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
figure(8);
clf();
record clip=moviecreate(8,options(fps=10,max_frames=10));
for (frame=1:10) {
    mpplot(sol,options(quantity="displacement_x",deformation_scale=20*frame,show_original=true));
    axis([-0.2,2.6,-0.2,1.2]);
    title("Axial displacement at full load (m)");
    moviecapture(clip);
}
record info=movieinfo(clip);
assert(info.frames==10);
display("Playback duration (s)",info.duration_seconds);
movieclose(clip);
```

Capture each frame after the plot and labels are complete. Ten frames at ten frames per second give one second of playback. A sequence of scaled stationary results does not predict the time taken to deform. To show nonlinear response, solve at several load levels and capture each computed state.

## Save a clip

The [bimetallic strip](examples/multiphysics/solid-mechanics/bimetallic-strip/bimetallic-strip.p) includes an optional MP4 export. Set `export_mp4=true` in a writable project folder. When `uicapabilities().mp4` is true, the script exports before closing the recording. A repeated export replaces the file. See [movieexport](penta-help://topic/PENTA-command-movieexport) for output options and [thermal expansion](penta-help://topic/PENTA-mp-solid-thermal) for the driving field.
)HELP")},

 {"PENTA-mp-flow","Creeping Flow","Toolboxes · Multiphysics Modelling · Creeping Flow",QStringLiteral(R"HELP(
A fluid study finds the velocity in m/s and pressure in Pa together. In creeping flow the balance of pressure, viscosity and body forces determines motion. Use this approximation when inertia is negligible. [Laminar flow](penta-help://topic/PENTA-mp-flow-laminar) also includes convective inertia.

## Check a pressure gradient

Give both ends of a channel a parabolic velocity. The unassigned top and bottom edges are stationary walls. With dynamic viscosity 1 Pa s the pressure should fall by 8 Pa per metre.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.28);
record m=mpcomponent(mpmodel("Channel"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpboundary(m,"flow","inlet","velocity",options(x="4*y*(1-y)",y="0"));
m=mpboundary(m,"flow","outlet","velocity",options(x="4*y*(1-y)",y="0"));
record sol=mpsolve(mpstudy(m,"flow"));
matrix pp=mpprobe(sol,[0.5,0.5;1.5,0.5],options(quantity="pressure"));
assert(abs(pp(1)-pp(2)-8)<1e-5);
display("Pressure drop (Pa)",pp(1)-pp(2));
```

A velocity condition at every boundary leaves the pressure offset arbitrary. Studio chooses a zero mean in this case. A pressure difference is independent of that choice.

Velocity has quadratic (P2) shape functions. Pressure has linear (P1) shape functions at the corners. Read `sol.points` and `sol.values` for velocity. Use `mpprobe` to compare the two fields at common physical positions. For a planar mesh the default thickness is 1 m.

Try [a planar velocity profile](examples/multiphysics/fluid-flow/plane-poiseuille-flow/plane-poiseuille-flow.p), then [a 3D pipe](examples/multiphysics/fluid-flow/circular-pipe-flow/circular-pipe-flow.p).
)HELP")},

 {"PENTA-mp-flow-bc","Fluid Inlets, Outlets and Walls","Toolboxes · Multiphysics Modelling · Fluid Inlets, Outlets and Walls",QStringLiteral(R"HELP(
The velocity on a wall can move the whole fluid. At an open end prescribe the velocity or the traction from the surroundings. Supply coordinates and values in SI, even when the original CAD dimensions were entered in micrometres.

## Move an upper plate

Impose the exact simple-shear profile at both ends. It matches the fixed bottom and moving top at the corners.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.28);
record m=mpcomponent(mpmodel("Channel"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpselect(m,"lid","boundary",options(box=[0,1,0,2,1,0]));
m=mpboundary(m,"flow","inlet","velocity",options(x="0.5*y",y="0"));
m=mpboundary(m,"flow","outlet","velocity",options(x="0.5*y",y="0"));
m=mpboundary(m,"flow","lid","velocity",options(value=[0.5,0]));
record sol=mpsolve(mpstudy(m,"flow"));
matrix u=mpprobe(sol,[1,0.5]);
assert(abs(u(1)-0.25)<1e-6);
display("Velocity at mid-height (m/s)",u);
```

## Choose the boundary type

| Condition | Meaning |
| --- | --- |
| `no_slip` | Fixed wall. This also applies to uncovered faces. |
| `velocity` | Prescribe a vector with `value` or component formulas `x`, `y` and in 3D `z`. |
| `flow_rate` | Set inward volume flow with `options(value=0.1)` in m³/s on a flat inlet. Expect a negative `mpflowrate` there. |
| `slip` | Suppress normal velocity and allow tangential motion. Use flat symmetry planes. |
| `traction` | Give the force per area on the fluid in Pa as a vector or component formulas. |
| `pressure` | Open end with normal compressive traction and zero tangential traction. |
| `normal_pressure` | Prescribe pressure traction with tangential velocity constrained to zero. |
| `periodic` | Use `paired` to name a matching translated face with the same mesh connectivity. |

Check shared corners. A stationary wall fixes its nodes, including those shared with another condition. For a closed set of prescribed velocities the integrated outward rate must vanish.

Open [Couette flow](examples/multiphysics/fluid-flow/couette-flow/couette-flow.p) and [measure wall force](penta-help://topic/PENTA-mp-flow-force).
)HELP")},

 {"PENTA-mp-flow-materials","Viscosity and Non-Newtonian Fluids","Toolboxes · Multiphysics Modelling · Viscosity and Non-Newtonian Fluids",QStringLiteral(R"HELP(
Viscosity determines the shear stress associated with a rate of deformation. A Newtonian fluid uses a prescribed dynamic viscosity. Non-Newtonian laws can also depend on the local shear rate, making even the creeping-flow equations nonlinear.

## Verify a Carreau fluid at one shear rate

A unit shear rate between two plates gives a constant apparent viscosity through the gap. The wall force measures that viscosity independently.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.28);
record m=mpcomponent(mpmodel("Channel"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=2,
    rheology="carreau",index=0.5,time_constant=1,infinite_viscosity=0.2));
m=mpphysics(m,"creeping_flow","flow");
m=mpselect(m,"lid","boundary",options(box=[0,1,0,2,1,0]));
m=mpboundary(m,"flow","inlet","velocity",options(x="y",y="0"));
m=mpboundary(m,"flow","outlet","velocity",options(x="y",y="0"));
m=mpboundary(m,"flow","lid","velocity",options(value=[1,0]));
record sol=mpsolve(mpstudy(m,"flow"));
matrix force=mpforce(sol,"lid");
real mu=0.2+1.8*2^(-0.25);
assert(abs(force(1)+2*mu)<1e-5);
display("Apparent viscosity (Pa s)",-force(1)/2);
```

## Select a law in mpmaterial

* `newtonian` uses `dynamic_viscosity` in Pa s. Supply a positive number or a spatial formula.
* `carreau` uses the base viscosity at zero shear, `infinite_viscosity`, a positive `time_constant` in seconds and a positive `index`. An index below one gives shear thinning for a decreasing viscosity.
* `power_law` uses the consistency and `index`. Set a positive `regularization` in inverse seconds to bound the low-shear response.
* `bingham` adds a smoothed yield contribution. Specify `yield_stress` in Pa, plastic viscosity and `regularization`.

Vary the smoothing rate and grid size separately to see which controls the observed change. Compare the [Newtonian plate test](examples/multiphysics/fluid-flow/couette-flow/couette-flow.p).
)HELP")},

 {"PENTA-mp-flow-laminar","Laminar Navier–Stokes Flow","Toolboxes · Multiphysics Modelling · Laminar Navier–Stokes Flow",QStringLiteral(R"HELP(
Steady Navier–Stokes flow includes the transport of momentum by the fluid. This can move vortices and create recirculation behind obstacles. Use `laminar_flow` for a single incompressible phase. There is no turbulence model.

## Drive a closed cavity

Move the upper edge to the right. A smooth taper avoids a jump at its corners. The return current flows left near the bottom. The characteristic speed and length are both one in SI, so the Reynolds number is 20 with the coefficients below.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.18);
record m=mpcomponent(mpmodel("Cavity"),"tank",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"lid","boundary",options(box=[0,1,0,1,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=0.05));
m=mpphysics(m,"laminar_flow","flow");
m=mpboundary(m,"flow","lid","velocity",options(x="16*x*x*(1-x)*(1-x)",y="0"));
record sol=mpsolve(mpstudy(m,"flow",options(method="newton",continuation=2)));
matrix u=mpprobe(sol,[0.5,0.2]);
assert(u(1)<0);
display("Peak speed (m/s)",sol.max_speed);
```

## Improve convergence

Use `method="newton"` for a consistent linearisation or `method="picard"` to lag the convecting velocity. For a difficult steady solve try continuation. Check the inlet geometry and refine near walls before increasing iteration limits. A small nonlinear residual measures how well the discrete equations were solved. Compare a physical quantity across meshes to assess spatial error.

The [moving lid project](examples/multiphysics/fluid-flow/lid-driven-cavity/lid-driven-cavity.p) compares the cavity with its creeping-flow limit. Inspect the velocity with [streamlines](penta-help://topic/PENTA-mp-flow-paths).
)HELP")},

 {"PENTA-mp-flow-force","Flow Rates, Drag and Lift","Toolboxes · Multiphysics Modelling · Flow Rates, Drag and Lift",QStringLiteral(R"HELP(
A flow rate measures how much fluid crosses a selected surface per second. A force is the integral of pressure and viscous traction on that surface. Normal signs and the out-of-plane thickness both matter.

## Compare an open end and a wall

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.28);
record m=mpcomponent(mpmodel("Channel"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpselect(m,"lower","boundary",options(box=[0,0,0,2,0,0]));
m=mpboundary(m,"flow","inlet","velocity",options(x="4*y*(1-y)",y="0"));
m=mpboundary(m,"flow","outlet","velocity",options(x="4*y*(1-y)",y="0"));
record sol=mpsolve(mpstudy(m,"flow"));
real qin=mpflowrate(sol,"inlet");
real qout=mpflowrate(sol,"outlet");
matrix f=mpforce(sol,"lower");
assert(qin<0 && qout>0 && abs(qin+qout)<1e-7);
assert(abs(f(1)-8)<1e-5);
display("Signed rates (m^3/s) and wall force (N)",qin,qout,f);
```

The outlet rate is 2/3 m³/s. At the lower wall the fluid pushes downstream with 4 Pa of shear over 2 m². The vertical force depends on the pressure datum. Use a physical pressure reference before transferring an absolute pressure load to a structure.

For a stress map use `mpplot(sol,options(quantity="wall_shear"))`. This display places the magnitude at boundary nodes and zeros in the interior. The vector data in `wall_shear` refer to boundary facets.

## Compare drag and lift

For flow along x, divide the horizontal and transverse force components by half the density times the square of the reference speed times the projected area. Specify the reference speed carefully. In the [Reynolds 20 cylinder](examples/multiphysics/fluid-flow/flow-around-cylinder/flow-around-cylinder.p) it is the mean inlet speed. Lift is small there and sensitive to mesh error. Check a pressure difference as well as the force.

For a [spherical obstacle](examples/multiphysics/fluid-flow/flow-around-sphere/flow-around-sphere.p) compare with the solution for the chosen outer boundary. A finite chamber can change drag appreciably.
)HELP")},

 {"PENTA-mp-flow-time","Transient Flow and Vortex Shedding","Toolboxes · Multiphysics Modelling · Transient Flow and Vortex Shedding",QStringLiteral(R"HELP(
An unsteady flow study advances velocity through physical time. Choose the output times for probes and plots, then choose a separate time step small enough to resolve the forces and the moving fluid.

## Start a channel from rest

The prescribed speed rises smoothly. At the final time the fluid crossing the outlet should carry the integrated parabolic rate.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.28);
record m=mpcomponent(mpmodel("Startup"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=0.2));
m=mpphysics(m,"laminar_flow","flow");
m=mpboundary(m,"flow","inlet","velocity",options(x="4*y*(1-y)*(1-exp(-5*t))",y="0"));
m=mpboundary(m,"flow","outlet","velocity",options(x="4*y*(1-y)*(1-exp(-5*t))",y="0"));
record sol=mpsolve(mpstudy(m,"flow",options(type="transient",times=[0,0.2,0.4],
    step=0.05,scheme="bdf2")));
record mid=mpframe(sol,2);
real rate=mpflowrate(mid,"outlet");
assert(abs(rate-2*(1-exp(-1))/3)<1e-6);
display("Time (s) and outlet rate (m^3/s)",sol.times(2),rate);
```

`mpframe(sol,2)` selects the second requested time, here 0.2 s. The solver may take many internal steps between outputs. BDF2 starts with backward Euler. Use `events` for known interior times when the step history must restart. Set `adaptive=true` and supply `relative_tolerance` and `absolute_tolerance` to control time-step error.

To double a boundary drive after 0.1 s add `switch_times=[0.1],factors=[1,2]` to the velocity, traction or pressure options. A frame at the switch uses the earlier factor. The integrator automatically lands at the switch and starts a new step history.

Save the transient result with `mpsave(sol,"flow.chk")`. Read it with `record saved=mpload("flow.chk");` and continue with `record next=mpresume(saved,options(end_time=0.6));`. If you supply new output `times`, include the saved time first. State the new interval's events separately.

## Resolve a shedding wake

Check the amplitude and frequency of a transverse probe over several cycles. Shorten the time step and decrease the saved-frame spacing separately. Too few saved frames can hide oscillations even when the internal steps resolve them.

The [cylinder wake](examples/multiphysics/fluid-flow/transient-vortex-shedding/transient-vortex-shedding.p) includes optional MP4 export. Compare [streamlines and particle paths](penta-help://topic/PENTA-mp-flow-paths).
)HELP")},

 {"PENTA-mp-flow-paths","Streamlines and Particle Paths","Toolboxes · Multiphysics Modelling · Streamlines and Particle Paths",QStringLiteral(R"HELP(
A streamline follows the velocity direction in one snapshot. A particle path follows the changing velocity over a time interval. In a steady flow the curves can coincide. In a changing flow they can differ substantially.

## Release seeds just inside a channel

Each row of the seed matrix gives one point in metres. Use a positive spatial step, avoid stationary walls and bound the integration length. Here all paths should remain horizontal.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.28);
record m=mpcomponent(mpmodel("Channel"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpboundary(m,"flow","inlet","velocity",options(x="4*y*(1-y)",y="0"));
m=mpboundary(m,"flow","outlet","velocity",options(x="4*y*(1-y)",y="0"));
record sol=mpsolve(mpstudy(m,"flow"));
matrix seeds=[0.05,0.2;0.05,0.5;0.05,0.8];
record traces=mpstreamline(sol,seeds,options(step=0.025,max_steps=100));
display("Sample count",size(traces.points,1));
figure(1);
clf();
mpplot(sol,options(quantity="speed",seeds=seeds,streamline_step=0.025,max_steps=100));
axis("equal");
title("Channel speed (m/s)");
```

Use `direction="backward"` to trace upstream. In three dimensions set a positive `tube_radius` to draw tubes, or view a flat section with `mpslice(sol,options(plane="xy",position=0.5,planar=true))` on the [pipe](examples/multiphysics/fluid-flow/circular-pipe-flow/circular-pipe-flow.p). A streamline can terminate because of a boundary, a stagnant point or the step limit. Halve the step to check curved paths.

For a transient history, use `mppathline(sol,seeds,options(step=0.01))` with a time step in seconds. Each trace occupies rows from `offsets(n)` through `offsets(n+1)-1` in the returned `points`, `times` and `speed` arrays. Check convergence against the saved-frame spacing as well as the particle step.

Use `mpplot` for `speed`, `pressure`, `vorticity` or velocity components such as `velocity_x`. Set `vectors="velocity"` to overlay arrows. Explore the [cylinder wake](examples/multiphysics/fluid-flow/transient-vortex-shedding/transient-vortex-shedding.p) and [cavity recirculation](examples/multiphysics/fluid-flow/lid-driven-cavity/lid-driven-cavity.p).
)HELP")},

 {"PENTA-mp-flow-transport","Species Transport in a Fluid","Toolboxes · Multiphysics Modelling · Species Transport in a Fluid",QStringLiteral(R"HELP(
A dissolved tracer moves with the fluid and spreads by diffusion. Set `fluid_transport` to use the solved velocity in its transport equation. On a reactive wall fluid can remain stationary while tracer leaves by diffusion.

## Account for surface uptake

An inlet carries 1 mol/m³. At the lower wall the outward molar flux is 0.1 m/s times the local concentration. Check that the tracer entering equals the sum discharged and absorbed.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.28);
record m=mpcomponent(mpmodel("Channel"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpselect(m,"sink","boundary",options(box=[0,0,0,2,0,0]));
m=mpboundary(m,"flow","inlet","velocity",options(x="4*y*(1-y)",y="0"));
m=mpboundary(m,"flow","outlet","velocity",options(x="4*y*(1-y)",y="0"));
m=mpphysics(m,"transport_diluted_species","c",options(diffusivity=0.1,initial=1));
m=mpboundary(m,"c","inlet","inlet",options(value=1));
m=mpboundary(m,"c","outlet","outlet");
m=mpboundary(m,"c","sink","robin",options(coefficient=0.1,value=0));
m=mpcoupling(m,"fluid_transport","flow","c");
record sol=mpsolve(mpstudy(m,"flow,c"));
record tracer=mpresult(sol,"c");
assert(tracer.uptake>0 && abs(tracer.balance)<1e-7);
display("In, out, absorbed (mol/s)",tracer.inflow,tracer.outflow,tracer.uptake);
```

Use `inlet` for a prescribed incoming advective concentration and `outlet` for convected discharge with zero diffusive outflow. A `fixed` condition holds the nodal concentration and can also supply a diffusive flux. Keep the flow boundaries and the tracer boundaries separate.

Use `algebra_transport` to move several real coordinates together. Specify `options(algebra="H",width=4,diffusivity=0.1,initial=[1,0,0,0])` and supply inlet coordinates in the same order. These coordinates travel independently in the common velocity field.

For electric forcing, supply a potential solution on the same mesh with `mpcoupling(m,"electric_force","V","flow",options(solution=voltage,charge_density=1))`. A positive charge density drives flow in the direction of decreasing potential.

Compare the [microfluidic mixer](examples/multiphysics/fluid-flow/microfluidic-mixer/microfluidic-mixer.p) and [perfusion around a branched cell](examples/multiphysics/cell-modelling/perfusion-around-branched-cell/perfusion-around-branched-cell.p). Check a local concentration as well as the global balance. A correct total can coexist with a blurred mixing layer.
)HELP")},

 {"PENTA-mp-flow-heat","Heat Transport and Buoyancy","Toolboxes · Multiphysics Modelling · Heat Transport and Buoyancy",QStringLiteral(R"HELP(
A fluid can carry heat away from a wall. When a small change in temperature also changes buoyancy, the velocity and temperature must be solved together. The Boussinesq approximation uses a constant reference density apart from its effect in the gravity force.

## Heat the left wall

Use a closed square with a left wall at 305 K and a right wall at 295 K. The other edges are insulated. The first coupling moves heat with the fluid. The second makes warmer fluid rise.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.18);
record m=mpcomponent(mpmodel("Buoyancy"),"tank",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=0.01));
m=mpphysics(m,"laminar_flow","flow");
m=mpphysics(m,"heat_transfer","T",options(conductivity=0.01,capacity=1,initial=300));
m=mpboundary(m,"T","hot","fixed",options(value=305));
m=mpboundary(m,"T","cold","fixed",options(value=295));
m=mpcoupling(m,"fluid_transport","flow","T");
m=mpcoupling(m,"buoyancy","T","flow",options(beta=0.001,reference_temperature=300,
    gravity=[0,-10]));
record sol=mpsolve(mpstudy(m,"flow,T",options(coupling="monolithic")));
matrix u=mpprobe(sol,[0.15,0.5;0.85,0.5]);
assert(u(1,2)>0 && u(2,2)<0);
display("Upward velocities near opposite walls (m/s)",u(:,2));
```

Use volumetric `capacity` in J/(m³ K), `conductivity` in W/(m K) and thermal expansion coefficient `beta` in inverse kelvin. Compare `coupling="segregated"` with the simultaneous Newton solution. Probe both fields at the same points. Use `mpresult(sol,"T")` for the temperature.

Compare the [buoyant cavity](examples/multiphysics/fluid-flow/natural-convection-cavity/natural-convection-cavity.p) with a [heated microchannel](examples/multiphysics/fluid-flow/heated-microchannel/heated-microchannel.p) where the flow drives heat transport in one direction.
)HELP")},

 {"PENTA-mp-flow-solid","Fluid Loads on a Solid","Toolboxes · Multiphysics Modelling · Fluid Loads on a Solid",QStringLiteral(R"HELP(
A pressure and a shear traction can both act on the same wall. Solve the flow first. Then apply its load to the coincident face of a separate solid model. The fluid mesh stays fixed as the solid deforms.

## Check the force on a supported layer

The two meshes use different spacings. Their contact spans the same interval in metres. Pressure is measured relative to the specified outlet.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.28);
record m=mpcomponent(mpmodel("Channel"),"channel",grid);
m=mpselect(m,"fluid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"outlet","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"liquid","fluid",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpselect(m,"wall","boundary",options(box=[0,0,0,2,0,0]));
m=mpboundary(m,"flow","inlet","pressure",options(value=10));
m=mpboundary(m,"flow","outlet","pressure",options(value=0));
record flow=mpsolve(mpstudy(m,"flow"));
record slab=cadmesh(cadrectangle(0,-0.4,2,0.4),0.16);
record s=mpcomponent(mpmodel("Layer"),"layer",slab);
s=mpselect(s,"body","region");
s=mpselect(s,"top","boundary",options(box=[0,0,0,2,0,0]));
s=mpselect(s,"base","boundary",options(box=[0,-0.4,0,2,-0.4,0]));
s=mpmaterial(s,"soft","body",options(young_modulus=1000,poisson_ratio=0.35));
s=mpphysics(s,"solid_mechanics","u",options(mode="plane_strain"));
s=mpboundary(s,"u","base","fixed");
s=mpcoupling(s,"fluid_load","flow","u",options(solution=flow,
    from_boundary="wall",to_boundary="top"));
record sol=mpsolve(mpstudy(s,"u",options(order=2)));
matrix mismatch=mpforce(flow,"wall")+mpforce(sol,"base");
assert(norm(mismatch)<1e-5);
display("Unbalanced force (N)",mismatch);
```

In this example the support carries the entire fluid load. Add any other external forces before checking equilibrium in a different model. Keep the same out-of-plane thickness. If displacement appreciably changes the flow passage, the one-way assumption needs reassessment.

Open the [elastic layer project](examples/multiphysics/fluid-structure-interaction/flow-induced-cell-deformation/flow-induced-cell-deformation.p) and inspect [stress and displacement](penta-help://topic/PENTA-mp-solid-results).
)HELP")},
 {"PENTA-mp-moving-mesh","Moving Meshes and Geometric Conservation","Toolboxes · Multiphysics Modelling · Moving Meshes and Geometric Conservation",QStringLiteral(R"HELP(
A moving mesh follows a changing domain. Supply the displacement of a wall or the entire exterior as a function of its reference position and time. Studio solves for the interior mesh displacement, updates the coordinates and checks for inverted elements.

## Compress a piston chamber

The chamber is 2 m wide and initially 1 m high. The piston descends 0.25 m in one second. Side nodes slide vertically. The lower edge stays at zero. With unit depth, the final volume must be 1.5 m³.

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.2);
record m=mpcomponent(mpmodel("Piston motion"),"chamber",grid);
record sol=mpmotion(m,options(times=[0,0.25,0.5,0.75,1],
    x="0",y="-0.25*t*y",smoothing="laplace"));
assert(abs(sol.measure-1.5)<1e-8 && sol.gcl_error<1e-9);
display("Final volume and minimum relative Jacobian",sol.measure,sol.min_jacobian);
figure(1);
clf();
mpplot(sol,options(show_mesh=true));
axis("equal");
title("Piston at 1 s");
```

The vertical displacement uses the original value of `y` at every time. At 0.5 s the top has moved by −0.125 m. At 1 s it has moved by −0.25 m in total. The deformation has relative Jacobian 0.75. No fluid properties are required to check this prescribed motion.

## Choose the boundary and smoothing law

| Setting | Effect |
| --- | --- |
| `times` | Saved times in seconds. Start at zero with zero initial displacement. |
| `x`, `y`, `z` | Components of total displacement in metres, using reference coordinates in metres and time `t` in seconds. Omit `z` in 2D. |
| `boundary` | Name a selected moving boundary and hold the remaining exterior fixed. Omit for the entire exterior. |
| `smoothing="laplace"` | Extend each displacement component harmonically. Try this for translations and gentle stretching. |
| `smoothing="elastic"` | Couple components through a linear elasticity solve. Adjust `poisson` to influence the auxiliary mesh deformation. |
| `min_jacobian` | Reject excessive local compression. Inversion always stops the move. |
| `remesh_quality` | Request conforming refinement of valid cells below a shape threshold. Zero disables the trigger. |

## Check the result

Read `sol.quality_history` by time. Its columns give the minimum relative Jacobian, the minimum mean-ratio quality, the geometric conservation error and the domain measure. In 2D the measure includes the specified thickness. Compare the first and last states with `mpframe(sol,1)` and `sol`. Plot `mpplot(sol,options(quantity="quality"))` to locate distorted cells.

A mean ratio near one indicates a well-shaped simplex. A uniform shrinkage can preserve shape while strongly reducing the Jacobian. The geometric conservation error measures how closely each volume change matches its signed sweep. A small error checks the geometry calculation independently of the physical solution.

Refinement adds resolution while preserving material selections. It cannot repair a fold, and similar children may retain their parent's shape. Reduce a large step if the trajectory crosses a degenerate configuration. Change the motion or mesh if the requested final shape is invalid.

Open the [piston chamber](examples/multiphysics/moving-meshes/moving-piston/moving-piston.p) and [flexible wall](examples/multiphysics/moving-meshes/deforming-mesh/deforming-mesh.p) projects. Continue to [transport on moving domains](penta-help://topic/PENTA-mp-moving-transport).
)HELP")},

 {"PENTA-mp-moving-transport","Transport on Moving Domains and Surfaces","Toolboxes · Multiphysics Modelling · Transport on Moving Domains and Surfaces",QStringLiteral(R"HELP(
An expanding region can dilute a conserved substance. A membrane adds another effect because its area changes at a different rate from the enclosed volume. Track the integrated amount on each support to distinguish dilution from transfer or reaction.

## Exchange a tracer with a stretching membrane

A unit square stretches horizontally. The bulk starts at 1 mol/m³. The exterior starts empty. The adsorption coefficient is 0.1 m/s and the desorption coefficient is 0.04 per second. There is no external source or decay.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record m=mpcomponent(mpmodel("Membrane exchange"),"domain",grid);
record sol=mpmovingtransport(m,options(times=linspace(0,1,6),
    x="0.2*t*x",y="0",initial=1,surface_initial=0,
    diffusion=0.08,surface_diffusion=0.02,adsorption=0.1,desorption=0.04));
matrix total=sol.bulk_inventory+sol.surface_inventory;
assert(norm(total-total(1))<1e-7 && sol.surface_inventory(end)>0);
display("Bulk and surface amounts (mol)",sol.bulk_inventory,sol.surface_inventory);
figure(1);
clf();
plot(sol.times,sol.bulk_inventory);
hold("on");
plot(sol.times,sol.surface_inventory);
hold("off");
legend("Bulk","Surface");
xlabel("Time (s)");
ylabel("Amount (mol)");
```

The membrane gains the amount lost by the bulk. The total remains 1 mol because the initial square has unit depth. Set both exchange coefficients to zero. At 1 s, the volume is 1.2 m³ and the mean bulk concentration is 1/1.2 mol/m³.

## Set up a transport problem

Use the [motion options](penta-help://topic/PENTA-mp-moving-mesh) to prescribe the geometry. Give the initial bulk concentration with `initial` and the initial surface density with `surface_initial`. Use `surface` to name a subset of the exterior or `location="interface"` with an interior selection. Omitting the surface name selects the entire indicated support.

| Setting | Meaning |
| --- | --- |
| `diffusion`, `surface_diffusion` | Bulk and tangential diffusion coefficients in m²/s. |
| `relative_velocity` | Advection relative to the moving mesh in m/s. Use zero for a field moving with the mesh. |
| `adsorption`, `desorption` | Exchange into the surface equals adsorption times bulk concentration minus desorption times surface density. |
| `source`, `decay` | Bulk production per unit volume and time, and first-order loss per second. |

The backward Euler step compares the previous amount on the old mesh with the new amount on the new mesh. Exchange enters the two equations with opposite signs. Read each column of `bulk_inventory`, `surface_inventory` and `balance_history` for one real coordinate. A nonzero source changes the expected total. The balance includes that production and any first-order loss.

Use `mpplot(sol,options(quantity="surface",coordinate=1))` to see a membrane field. For quaternion data, specify `algebra="H"` and `initial=[1,-2,0.5,0.25]`. The four real coordinates move in their original basis order. The common linear operator keeps them independent.

Explore [a deforming three-dimensional cell](examples/multiphysics/cell-modelling/deforming-cell-transport/deforming-cell-transport.p) and [a stretching quaternion field](examples/multiphysics/algebra-valued-fields/algebra-valued-moving-domain/algebra-valued-moving-domain.p). Repeat with a finer mesh and shorter steps to assess local concentrations as well as the total balance.
)HELP")},
 {"PENTA-mp-dynamics","Structural Dynamics and Stress Relaxation","Toolboxes · Multiphysics Modelling · Structural Dynamics and Stress Relaxation",QStringLiteral(R"HELP(
An elastic beam can keep moving after a load is removed. A viscoelastic specimen can lose stress while held still. Use `mpdynamics` to follow displacement, velocity, acceleration and stored energy at specified times in seconds.

## Hold a strip at constant extension

The unit square starts with its right edge displaced 0.01 m. The initial displacement inside the square must agree with the prescribed end motion. Giving the entire strip its linear extension avoids an unintended stress wave. A zero Poisson ratio allows this exact solution with both ends held.

```p
% Stretch the square by 1% and hold both ends. Zero Poisson ratio makes
% u_x=0.01*x and u_y=0 an exact solution at every time.
record grid=cadmesh(cadrectangle(0,0,1,1),0.22);
record m=mpcomponent(mpmodel("Held extension"),"strip",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"polymer","body",options(young_modulus=1000,poisson_ratio=0,density=1));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","left","fixed");
m=mpboundary(m,"u","right","displacement",options(value=[0.01,0],unit="m"));

% A Maxwell branch carries 60% of the initial stiffness. Its stress
% decays as exp(-t/tau), so its stored energy decays twice as fast.
real fraction=0.6;
real tau=0.25;
record s=mpdynamics(m,options(order=1,times=linspace(0,1,21),initial_x="0.01*x",
    relaxation_fraction=fraction,relaxation_time=tau));
matrix stored=s.energy_history(:,2);
matrix exact=0.05*((1-fraction)+fraction*exp(-2*s.times/tau));
assert(norm(stored-exact)<1e-8);
assert(norm(s.energy_history(:,1))<1e-9);
display("Initial and final stored energy (J)",stored(1),stored(end));
mpplot(s,options(quantity="energy"));
```

The instantaneous Young modulus is 1,000 Pa. A spring of modulus 400 Pa carries load indefinitely. A second spring of modulus 600 Pa in series with a dashpot loses stress with a time constant of 0.25 s. The axial stress falls from 10 Pa towards 4 Pa. Energy in the second spring depends on stress squared, which explains the factor of two in the exponent. The stored energy falls from 0.05 J towards 0.02 J. Kinetic energy stays near zero.

## Follow a vibration

For free vibration, omit the relaxation settings and use a compatible initial displacement or velocity. In the [vibrating cantilever](examples/multiphysics/solid-mechanics/vibrating-cantilever/vibrating-cantilever.p) the vertical velocity is `velocity_y="0.1*x*x/16"`. This gives 0.1 m/s at the free end and zero at the clamp. Inspect the fifth output with `mpframe(s,5)`. The columns of `energy_history` are kinetic and stored strain energy in joules.

* Enter positive volume density in kg/m³. Use `order=1` or `order=2` for displacement. Keep the supports and prescribed displacements constant. Give the initial profiles in metres and metres per second.
* At `spectral_radius=1` the solver uses average-acceleration Newmark integration. A smaller value down to zero adds high-frequency numerical damping through the generalized-alpha method. Repeat with shorter time intervals to check the period and peak displacement.
* `mass_damping` in inverse seconds and `stiffness_damping` in seconds set physical Rayleigh damping. The stiffness term uses the undeformed tangent.
* Compressible finite-strain materials use a Newton solve. Use small-strain solids without free expansion for relaxation. The relaxing stiffness fraction must be at least zero and below one. A nonzero fraction needs a positive relaxation time.

See [stress relaxation at fixed extension](examples/multiphysics/solid-mechanics/viscoelastic-relaxation/viscoelastic-relaxation.p) and [natural frequencies and harmonic response](penta-help://topic/PENTA-mp-vibration).
)HELP")},

 {"PENTA-mp-vibration","Natural Frequencies and Harmonic Response","Toolboxes · Multiphysics Modelling · Natural Frequencies and Harmonic Response",QStringLiteral(R"HELP(
A natural frequency describes free vibration. Harmonic response tells you how far the same structure moves under a periodic force. A mode can be easy to excite with one load pattern and barely excited by another.

## Find the fundamental of a square membrane

A thin sheet under uniform tension has a transverse displacement at each node. Fix all four edges. For the first mode of a unit square the displacement has the shape $\sin(\pi x)\sin(\pi y)$. The tension of 8 N/m and mass per unit area of 4 kg/m² give a natural frequency of 1 Hz.

```p
% For a fixed 1 m square, tension T=8 N/m and areal density rho=4 kg/m^2,
% the first shape is sin(pi*x)*sin(pi*y) and its frequency is exactly 1 Hz.
record grid=cadmesh(cadrectangle(0,0,1,1),0.18);
record m=mpcomponent(mpmodel("Square membrane"),"sheet",grid);
m=mpselect(m,"surface","region");
m=mpselect(m,"rim","boundary");
m=mpmaterial(m,"film","surface",options(density=4));
% Tension selects scalar transverse motion. The first component carries
% a uniform pressure amplitude in Pa for the harmonic study.
m=mpphysics(m,"solid_mechanics","u",options(body_force=[0.04,0]));
m=mpboundary(m,"u","rim","fixed");
record modes=mpdynamics(m,options(type="modal",order=2,tension=8,count=3));
real exact=sqrt(2*8/4)/2;
assert(abs(modes.frequency(1)-exact)<0.01);
display("First three natural frequencies (Hz)",modes.frequency);

% Sweep through the fundamental. Positive damping limits the peak response.
record drive=mpdynamics(m,options(type="harmonic",order=2,tension=8,
    mass_damping=0.3,frequencies=linspace(0.5,1.5,21)));
matrix a=drive.amplitude;
assert(a(11)>a(1) && a(11)>a(end));
display("Peak nodal amplitude at 1 Hz (m)",a(11));
plot(drive.frequency,1000*a);
xlabel("Frequency (Hz)");
ylabel("Nodal amplitude (mm)");
```

The modal study ignores the forcing amplitude. Read the frequencies in increasing order from `modes.frequency` and select the first mass-normalised shape with `mpframe(modes,1)`. A mode's sign is arbitrary. The second and third modes of the square form a pair. Their computed frequencies may differ slightly on a coarse mesh.

## Interpret the forced response

The sweep applies a spatially uniform pressure of amplitude 0.04 Pa. The first component of `body_force` represents transverse loading when `tension` is positive. `drive.amplitude` reports the largest nodal displacement amplitude in metres at each frequency. Damping limits the peak near 1 Hz. Use narrower frequency intervals around that peak before estimating its height.

* Specify `frequencies` in Hz. Harmonic results use real load amplitudes and a complex displacement. A phase lag can make the real part small even at a large amplitude.
* Use one homogeneous material on a 2D region for a membrane. Its density is mass per area. This scalar model describes transverse motion under tension and omits plate bending.
* Omit `tension` for ordinary small-strain solids. Set positive volume density and supply the elastic constants. Use zero prescribed displacements for both frequency studies. A free body's rigid translations or rotations can have zero frequency.
* The dense modal solver accepts up to 1,536 free degrees of freedom subject to the memory limit. It solves the undamped elastic problem. For a frequency-dependent relaxing material use a harmonic sweep.

Open the [elastic membrane project](examples/multiphysics/solid-mechanics/elastic-membrane/elastic-membrane.p) or see [structural dynamics and stress relaxation](penta-help://topic/PENTA-mp-dynamics).
)HELP")},
{"PENTA-mp-ale","Flow on a Moving Mesh","Toolboxes · Multiphysics Modelling · Flow on a Moving Mesh",QStringLiteral(R"HELP(
When a boundary moves, a mesh node follows the geometry. A fluid particle need not follow that node. The arbitrary Lagrangian–Eulerian (ALE) formulation uses the fluid velocity relative to the mesh to advect momentum. Specify the motion yourself with `mpale`. When forces determine the wall motion, use [fluid–structure interaction](penta-help://topic/PENTA-mp-fsi).

## Accelerate a filled tank

Every boundary of this square translates horizontally. The displacement in metres is $0.05t^2$, so at 0.2 s the speed should be 0.02 m/s. The closed liquid moves with the tank. The pressure gradient supplies the acceleration. Rigid translation leaves the local volume ratio at one.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.3);
record m=mpcomponent(mpmodel("Accelerating tank"),"tank",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"skin","boundary");
m=mpmaterial(m,"liquid","bulk",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"laminar_flow","flow");
m=mpboundary(m,"flow","skin","moving_wall");
record sol=mpale(m,options(times=[0,0.1,0.2],boundary="skin",
    x="0.05*t*t",scheme="bdf2"));
assert(abs(sol.max_speed-0.02)<1e-8 && abs(sol.min_jacobian-1)<1e-8);
display("Final speed (m/s), volume defect",sol.max_speed,sol.gcl_error);
```

## Prescribe the motion

1. Define a `creeping_flow` or `laminar_flow` component and select a boundary in the reference geometry.
2. Apply `moving_wall` to impose the wall velocity on the liquid. Supply total displacement in metres through the `x`, `y` and, in three dimensions, `z` expressions in `mpale`. The expressions use reference coordinates in metres and time in seconds. Omitted components remain zero.
3. Choose increasing `times`. The first frame starts the wall at rest. The `be` scheme uses a backward difference. With `bdf2`, a single backward Euler step starts the calculation and subsequent steps use the current and previous step lengths. The mesh map and the fluid field use the same differentiation formula.

Use `mpframe(sol,2)` to inspect the first advance. Compare `velocity` with `mesh_velocity` at the same quadratic nodes. In the tank they coincide. They generally differ inside the fluid around a moving object.

## Check the geometry

The mesh retains its connectivity. `smoothing="laplace"` extends displacement into the interior. Choose `smoothing="elastic"` to redistribute deformation through an auxiliary elastic solve. Monitor `min_jacobian` for collapsing elements. The geometric conservation diagnostic `gcl_error` compares swept volume with the change in domain measure. A small value alone cannot establish accuracy of the flow.

In a sealed incompressible domain the prescribed velocities must have zero net flux. An expanding sealed container violates this constraint. Provide an open boundary for displaced liquid if needed.

Open the [oscillating cylinder](examples/multiphysics/moving-meshes/oscillating-cylinder/oscillating-cylinder.p) to follow a particle around a moving obstacle and export a movie.
)HELP")},

 {"PENTA-mp-fsi","Two-Way Fluid–Structure Interaction","Toolboxes · Multiphysics Modelling · Two-Way Fluid–Structure Interaction",QStringLiteral(R"HELP(
A fluid pushes on a wall through pressure and viscous shear. Wall motion changes the flow passage and can change the load. `mpfsi` solves both directions of this interaction. If the deformation is too small to affect the fluid, a simpler [one-way load transfer](penta-help://topic/PENTA-mp-flow-solid) may suffice.

## Compress an elastic support

A liquid at 1 Pa presses against a 1 m thick solid fixed at its far face. With zero Poisson ratio and Young's modulus 1000 Pa the near face moves 0.001 m to the right. The fluid and solid meshes touch at $x=1$. The probe uses the solid's original coordinates in metres.

```p
record wet=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Fluid"),"liquid",wet);
m=mpselect(m,"bulk","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"contact","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"water","bulk",options(density=1,dynamic_viscosity=1));
m=mpphysics(m,"creeping_flow","flow");
m=mpboundary(m,"flow","inlet","pressure",options(value=1));
record slab=cadmesh(cadrectangle(1,0,1,1),0.25);
record s=mpcomponent(mpmodel("Piston"),"wall",slab);
s=mpselect(s,"body","region");
s=mpselect(s,"left","boundary",options(box=[1,0,0,1,1,0]));
s=mpselect(s,"right","boundary",options(box=[2,0,0,2,1,0]));
s=mpmaterial(s,"soft","body",options(young_modulus=1000,poisson_ratio=0));
s=mpphysics(s,"solid_mechanics","u",options(mode="plane_strain"));
s=mpboundary(s,"u","right","fixed");
record sol=mpfsi(m,s,options(fluid_boundary="contact",solid_boundary="left",
    method="aitken",order=2,probe=[1,0.5]));
assert(abs(sol.tip(1)-0.001)<1e-8 && sol.force_error<1e-10);
display("Displacement (m), iterations",sol.tip(1),sol.iterations);
```

## Join the components

Select coincident exterior patches with opposite outward normals. Use the same physical thickness in planar studies. Different mesh spacings are allowed. Two separately faceted approximations of a curved wall may leave gaps. In that case use matching surface geometry. Leave the fluid patch free of other flow conditions. `mpfsi` supplies the wall condition.

For transient studies supply a solid density and strictly increasing `times`. Each step advances fluid momentum with backward Euler on the moving mesh and the solid with average-acceleration Newmark. The wall condition uses the solid endpoint velocity. A stationary wall meeting the moving patch requires compatible edge motion. Clamp their shared edge if needed.

| Option | Meaning |
|---|---|
| `method="aitken"` | Alternate the fluid and solid solves and adapt the relaxation factor using successive interface mismatches. |
| `relaxation` | Initial Aitken factor, between zero and one, excluding zero. Reduce it for strong feedback. |
| `method="newton"` | Solve the coupled equations after eliminating the interior variables. Each finite-difference column repeats the mesh, fluid and solid solves. The dense interface tangent is limited to 128 free structural coordinates. |
| `method="newton_krylov"` | Compute interface corrections by restarted GMRES with directional differences. This avoids the dense 128-coordinate limit. Check the displacement mismatch and repeat with a finer mesh. |
| `absolute_tolerance` | Absolute displacement tolerance in metres. Choose it smaller than the motion of interest. |
| `tolerance` | Relative tolerance applied to the size of the trial displacement on the interface. |

## Interpret the checks

`history` stores the interface mismatch in metres over successive iterations. `velocity_mismatch` measures slip in m/s at the accepted endpoint. Motion is interpolated from the structure to the fluid. The transpose of that same interpolation transfers integrated nodal forces back. Check `force_error` in newtons and `work_error` in joules. The latter compares work on the same displacement increment. It checks the transfer between meshes, independently of integration errors in the two models.

Compare the [compliant microchannel](examples/multiphysics/fluid-structure-interaction/compliant-microchannel/compliant-microchannel.p) with the [pulsatile elastic tube](examples/multiphysics/fluid-structure-interaction/pulsatile-elastic-tube/pulsatile-elastic-tube.p). Repeat with finer meshes and shorter time steps before interpreting peak loads.
)HELP")},

{"PENTA-mp-benchmark","Turek–Hron Beam Benchmarks","Toolboxes · Multiphysics Modelling · Turek–Hron Beam Benchmarks",QStringLiteral(R"HELP(
The channel contains a circular obstacle with an elastic beam attached downstream. The pressure and viscous stress bend the beam. The new beam shape changes the flow. This makes the displacement of the free tip a useful check of both solvers and their coupling.

## Measure stationary displacement and force

```p
record beam=mpfsibenchmark("FSI1",options(level=0));
display("Horizontal and vertical displacement (mm)",1000*beam.tip);
display("Drag and lift (N)",beam.drag,beam.lift);
display("Interface force difference (N)",beam.force_error);
figure(1);
clf();
mpplot(beam,options(quantity="pressure"));
axis("equal");
xlim([0.05,0.75]);
ylim([0,0.41]);
```

The monitored point is at (0.6, 0.2) m before deformation. The `tip` field gives displacement in metres. `force` covers the elastic interface. Drag and lift include both the beam and the cylinder. The reference values in [Hron and Turek, Table 2](https://www.mathematik.tu-dortmund.de/papers/HronTurek2006a.pdf#page=17) are 0.0227 and 0.8209 mm at the tip, 14.295 N in drag and 0.7638 N in lift.

Run [FSI1](examples/multiphysics/fluid-structure-interaction/turek-hron-fsi1/turek-hron-fsi1.p) at levels 0, 1 and 2. Compare each observable separately. Refining the mesh changes the spatial approximation. Tightening `absolute_tolerance` changes how closely the fluid and structural interface positions agree on that mesh.

## Start a transient calculation

[FSI2](examples/multiphysics/fluid-structure-interaction/turek-hron-fsi2/turek-hron-fsi2.p) increases the density of the beam and ramps the inlet over two seconds. The short default interval resolves the first 6 ms. Compare `tip_history`, `force_history` and `work_history` while the flow starts. Use shorter time steps and wider output intervals in successive [restart segments](penta-help://topic/PENTA-mp-motion-results) for longer runs. Establish a settled periodic response and refine both mesh and time step before comparing amplitudes or frequencies with published histories.
)HELP")},
 {"PENTA-mp-motion-results","Inspect, Animate and Resume Motion","Toolboxes · Multiphysics Modelling · Inspect, Animate and Resume Motion",QStringLiteral(R"HELP(
Each output frame carries its own geometry. Use `mpframe` to select the mesh and the field together. A time-dependent result includes the initial state at index one. Modal and harmonic results are indexed by mode and requested frequency.

## Cut through a moving volume

```p
record grid=cadmesh(cadbox(0,0,0,1,1,1),0.42);
record m=mpcomponent(mpmodel("Stretch"),"block",grid);
record s=mpmotion(m,options(times=[0,0.25,0.5],x="0.2*t*x"));
record next_run=mpresume(s,options(times=[0.5,0.75,1]));
assert(abs(next_run.measure-1.2)<1e-7);
figure(1);
clf();
subplot(1,2,1);
mpslice(next_run,options(plane="xy",position=0.5,quantity="displacement"));
title("Displacement at z = 0.5 m");
subplot(1,2,2);
mpplot(next_run,options(quantity="quality_history"));
title("Mesh checks");
```

Select `xy`, `xz` or `yz`. Position is in metres on the current fluid or moving domain and on the reference mesh for structures. Use `clip="below"` or `clip="above"` with `mpplot` for cutaways. For vector quantities a one-based `coordinate` selects a signed component. Without a coordinate the display shows magnitude. Use `scale` for structural displacement magnification. Fluid plots include the deformed structure as lines unless `overlay=false`.

## Read a time history

| Quantity in mpplot | What to inspect |
| --- | --- |
| `quality_history` | Minimum relative Jacobian and element quality. The data table also contains the conservation defect and volume. |
| `energy` | Kinetic and stored structural energy in joules. Loads can supply energy. Damping and relaxation can remove it. |
| `work` | Fluid and transferred interface work over each increment. Compare their difference with the work scale. |
| `convergence` | Displacement mismatch at the end of each coupled time step. |

## Save, continue and animate

Save the full result with `mpsave(s,"run.mpstate")` in a writable folder. Read it with `mpload("run.mpstate")`. Pass the saved time as the first entry of the next time vector. The resumed segment includes that frame. Drop one copy of the shared time when combining traces. Keep each segment within 120 frames and each file within 64 MiB. Use the same numerical settings and mesh. A refined material mesh is reconstructed from its motion schedule, with concentrations restored from the checkpoint.

For particle paths, call `mppathline` on the full fluid segment. It samples physical velocity on moving elements. In the [oscillating cylinder](examples/multiphysics/moving-meshes/oscillating-cylinder/oscillating-cylinder.p) change `export_mp4` to true. The script captures 17 frames at fixed limits and writes an MP4 on supported builds. The default run leaves the movie untouched.
)HELP")},
{"PENTA-mp-weak","Formulate a Weak PDE","Toolboxes · Multiphysics Modelling · Formulate a Weak PDE",QStringLiteral(R"HELP(
A weak form specifies how an equation acts on a test function. The test function measures the local imbalance using the same kind of piecewise linear functions that represent the unknown. Studio constructs these functions and integrates each contribution over its selected cells or faces.

## Build a Poisson equation

Take a square with zero values along its rim. Choose a source $f=2\pi^2\sin(\pi x)\sin(\pi y)$ so the exact solution of $-\Delta u=f$ is $u=\sin(\pi x)\sin(\pi y)$. After integration by parts the equation for every test function $v$ reads

$$
\int_\Omega \left(\nabla v\cdot\nabla u-vf\right)\,d\Omega=0.
$$

Studio supplies $v$ and its derivatives. Give `mpweak` only the coefficients multiplying them.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.12);
record m=mpcomponent(mpmodel("Poisson equation"),"plate",grid);
m=mpselect(m,"rim","boundary");
m=mpunknown(m,"u",options(initial="0"));
m=mpweak(m,"u",options(value="-2*pi^2*sin(pi*x)*sin(pi*y)",
    dx="u_x",dy="u_y"));
m=mpessential(m,"u","rim",0);
record sol=mpweaksolve(m,options(method="newton"));
record err=mpverify(sol,"sin(pi*x)*sin(pi*y)");
display("Integrated L2 error and maximum error",err.l2_error,err.max_error);
assert(err.l2_error<0.05);
figure(1);
clf();
mpplot(sol);
axis("equal");
title("Poisson solution");
```

## Choose coefficients and supports

| Argument | Meaning |
| --- | --- |
| `value` | Coefficient of the test function, including the signed source. |
| `dx`, `dy`, `dz` | Coefficients of the test derivatives. Use `dz` only in three dimensions. |
| `location` | Integrate over a region, boundary or interface. The default is the region. |
| `selection` | Restrict integration to a named set of the chosen kind. |

Each `mpweak` adds terms to the row named by its second argument. Use `u` for the field value, `u_x` for its x derivative and `u_t` for its rate in a transient study. Expressions can involve other declared unknowns. Studio differentiates the local terms when assembling their Jacobian. Give `mpessential` the named boundary and prescribed value for a Dirichlet condition. A boundary with no imposed value or added boundary term has the natural zero flux in this example.

## Interpret the error

The exact solution reaches one at the centre. A small nonlinear solver residual checks the discrete equations. The separate `mpverify` calculation compares the computed field with a continuous reference. The [Poisson project](examples/multiphysics/equations-and-solvers/weak-poisson/weak-poisson.p) checks the error on three meshes. For a problem with no prescribed boundary values see [a global mean constraint](penta-help://topic/PENTA-mp-global).
)HELP")},

{"PENTA-mp-global","Set a Global Integral Constraint","Toolboxes · Multiphysics Modelling · Set a Global Integral Constraint",QStringLiteral(R"HELP(
A pure Neumann problem prescribes fluxes at the boundary. Adding any constant to a solution leaves its gradient unchanged. To select a unique solution you can set the spatial mean. This requires one more equation and one scalar unknown shared by the entire model.

## Specify a mean without fixing a point

Consider a bar two metres long, one metre high and one metre deep. The normal derivative is $-1$ on the left and $+1$ on the right. The two remaining sides have zero normal derivative. Introduce a multiplier $\lambda$ in $-\Delta u+\lambda=3$. The scalar row imposes

$$
\int_\Omega (u-2)\,d\Omega=0.
$$

Declare the unknown with `location="global"`. Its test function is one. The row itself integrates over the spatial region.

```p
% With flux conditions alone the solution is undetermined up to a
% constant. Add one global unknown and one integral constraint.
record grid=cadmesh(cadrectangle(0,0,2,1),0.18);
record m=mpcomponent(mpmodel("Mean constraint"),"bar",grid);
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpunknown(m,"u",options(initial="0"));
m=mpunknown(m,"lambda",options(location="global",initial="0"));

% The end terms encode outward normal derivatives -1 and +1.
% The global multiplier balances the uniform source of three.
m=mpweak(m,"u",options(value="lambda-3",dx="u_x",dy="u_y"));
m=mpweak(m,"u",options(location="boundary",selection="left",value="1"));
m=mpweak(m,"u",options(location="boundary",selection="right",value="-1"));
m=mpweak(m,"lambda",options(value="u-2"));
record sol=mpweaksolve(m,options(method="newton"));
record multiplier=mpresult(sol,"lambda");
display("Field integral and multiplier",sol.integral,multiplier.values(1));
assert(abs(sol.integral-4)<1e-8 && abs(multiplier.values(1)-3)<1e-8);
```

## Explain the signs

In the weak equation the outward normal derivative enters with a minus sign. The two end terms therefore appear as `1` on the left and `-1` on the right. Their integrals cancel. Choosing a constant test in the bulk equation gives $\lambda=3$. The remaining equation has a constant x slope of one. The solution satisfying the prescribed mean is $u=1+x$, so its integral over the bar equals four.

## Change the constraint

Replace `u-2` with `u-1`. The predicted field becomes $u=x$ and the integral becomes two. Update the integral check accordingly. The [global mean project](examples/multiphysics/equations-and-solvers/global-mean-constraint/global-mean-constraint.p) solves both systems and plots the change in offset. Use coupled Newton for this saddle-point system because the multiplier row has zero derivative with respect to the multiplier itself.
)HELP")},

{"PENTA-mp-weak-surface","Couple Bulk and Surface Weak Forms","Toolboxes · Multiphysics Modelling · Couple Bulk and Surface Weak Forms",QStringLiteral(R"HELP(
A dissolved tracer can bind to a wall and diffuse along it. A whole-domain field represents the dissolved concentration. A second field lives only on the selected wall and represents the bound amount per area.

## Use the same flux on both sides

The bulk field $c$ has units of mol/m³ and the wall field $s$ has units of mol/m². A positive flux $J=0.2c-0.05s$ carries material onto the wall. The coefficient 0.2 has units of m/s and the coefficient 0.05 has units of 1/s. The bulk residual contains $+J$ on that wall. The surface residual contains $-J$.

Each `mpweak` call sets its own integration support. The wall terms use `location="boundary"` and `selection="wall"`. On this boundary `c` is the trace of the dissolved concentration. The derivatives of `s` and its test function are tangential.

```p
% A closed chamber has bulk concentration c and bound density s.
% The top wall can store material and diffuse it along the wall.
record grid=cadmesh(cadrectangle(0,0,2,1),0.16);
record m=mpcomponent(mpmodel("Reversible binding"),"chamber",grid);
m=mpselect(m,"wall","boundary",options(box=[0,1,0,2,1,0]));
m=mpunknown(m,"c",options(unit="mol/m^3",initial="1+0.4*cos(pi*x/2)"));
m=mpunknown(m,"s",options(location="boundary",selection="wall",
    unit="mol/m^2",initial="0"));

% The same exchange flux appears with opposite signs. Surface
% gradients are tangential and use both Cartesian components.
m=mpweak(m,"c",options(value="c_t",dx="0.08*c_x",dy="0.08*c_y"));
m=mpweak(m,"c",options(location="boundary",selection="wall",
    value="0.2*c-0.05*s"));
m=mpweak(m,"s",options(location="boundary",selection="wall",
    value="s_t-(0.2*c-0.05*s)",dx="0.03*s_x",dy="0.03*s_y"));
record sol=mpweaksolve(m,options(method="newton",times=linspace(0,2,21)));
record surface_field=mpresult(sol,"s");

% Integrals already include the out-of-plane depth. Initial data
% are sampled on the mesh, so compare with the discrete initial amount.
matrix bulk=sol.integrals;
matrix bound=surface_field.integrals;
matrix total=bulk+bound;
assert(bound(end)>0 && bulk(end)<bulk(1));
assert(norm(total-total(1))<1e-8);
display("Initial total and final amounts in bulk and on wall (mol)",
    total(1),bulk(end),bound(end));
```

## Verify the exchange

The solver starts with no bound tracer. The amount in solution decreases and the wall inventory increases. Unit depth is included in the measures of both supports. Add the two inventories in moles to compare with the initial amount.

The balance is a sensitive check of the two exchange signs. If a model has external sources, sinks or flow across the boundary, include those contributions before interpreting a change in total amount. A correct balance alone gives no estimate of pointwise accuracy.

## Explore the project

The [bulk and surface example](examples/multiphysics/transport/bulk-surface-diffusion/bulk-surface-diffusion.p) plots the dissolved concentration and both inventories. Increase the desorption rate from 0.05 to 0.1 in **both** wall expressions. Keep the same mesh and output times, then compare the final amount bound to the wall.
)HELP")},

{"PENTA-mp-weak-dae","Solve a Membrane Differential–Algebraic System","Toolboxes · Multiphysics Modelling · Solve a Membrane Differential–Algebraic System",QStringLiteral(R"HELP(
Some fields equilibrate at each time while others store a history. A differential–algebraic equation (DAE) combines the equilibrium constraints and evolution laws. Here the conducting regions impose current balance. The membrane stores charge.

## Charge two conducting slabs through an internal membrane

A one-volt source drives two conducting slabs in series with a parallel capacitor and leak. The slabs have a combined resistance of one ohm. Unit membrane area gives a capacitance of one farad and a leak conductance of one siemens. The voltage jump $V_m=V_a-V_b$ is initially zero.

Define separate fields on the two regions to allow distinct voltages on the two sides of the interface. The gate-free charging model supplies $I=dV_m/dt+V_m$ as the current leaving the first region and entering the second. The initial linear potentials produce one ampere, consistent with the uncharged capacitor.

```p
% Two conductive slabs share a capacitive membrane at x=1.
% Each slab has conductivity 2 S/m and resistance 0.5 ohm.
record shape=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record grid=cadmesh(shape,0.24);
record m=mpcomponent(mpmodel("Membrane charging"),"device",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"film","interface");
m=mpselect(m,"source","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"ground","boundary",options(box=[2,0,0,2,1,0]));

% An uncharged membrane starts with zero jump. The initial potential
% drops linearly from 1 V to 0 V through the two conducting regions.
m=mpunknown(m,"Va",options(selection="left",unit="V",initial="1-0.5*x"));
m=mpunknown(m,"Vb",options(selection="right",unit="V",initial="1-0.5*x"));
m=mpunknown(m,"Vm",options(location="interface",selection="film",unit="V",initial="0"));
m=mpessential(m,"Va","source",1);
m=mpessential(m,"Vb","ground",0);
m=mpweak(m,"Va",options(selection="left",dx="2*Va_x",dy="2*Va_y"));
m=mpweak(m,"Vb",options(selection="right",dx="2*Vb_x",dy="2*Vb_y"));

% The membrane carries capacitance 1 F/m^2 and conductance 1 S/m^2.
% Current enters one slab and leaves the other. The interface row
% enforces Vm = Va - Vb. Only Vm has a time derivative.
m=mpweak(m,"Va",options(location="interface",selection="film",value="Vm_t+Vm"));
m=mpweak(m,"Vb",options(location="interface",selection="film",value="-Vm_t-Vm"));
m=mpweak(m,"Vm",options(location="interface",selection="film",value="Vm-Va+Vb"));
record sol=mpweaksolve(m,options(method="newton",times=linspace(0,2,41)));
record film=mpresult(sol,"Vm");

% Unit membrane area makes the integral numerically equal to its mean.
% Compare both the backward Euler recurrence and the continuous RC law.
matrix voltage=film.integrals;
matrix exact=0.5*(1-exp(-2*sol.times));
matrix discrete=0.5*(1-exp(-log(1.1)*sol.times/0.05));
assert(norm(voltage-discrete)<1e-8);
assert(norm(voltage-exact)<0.06 && voltage(end)<0.5);
display("Final voltage and continuous reference (V)",voltage(end),exact(end));
```

## Identify the differential terms

The `Vm_t` terms occur in the two bulk rows. The `Vm` test row enforces the voltage jump algebraically. A derivative can therefore couple two different rows and unknowns. The solver differentiates both the state and the time-dependent contributions when it forms the implicit system.

The source and the two conducting slabs give the independent relation $I=1-V_m$. Combining the two expressions for current yields

$$
\frac{dV_m}{dt}+2V_m=1,\qquad V_m(t)=\frac{1-e^{-2t}}{2}.
$$

## Interpret the two comparisons

The exact solution approaches 0.5 V. At a 0.05 s time step, backward Euler gives $V_m^n=(1-1.1^{-n})/2$. The code checks this discrete recurrence and allows a small first-order time error against the continuous curve. Changing the step size also changes the recurrence. The [membrane DAE project](examples/multiphysics/membrane-dynamics/membrane-dae/membrane-dae.p) shows the charging curve and supply-side potential.
)HELP")},
{"PENTA-mp-weak-links","Transfer Fields Between Meshes","Toolboxes · Multiphysics Modelling · Transfer Fields Between Meshes",QStringLiteral(R"HELP(
Two components may need different resolutions even when they occupy the same area. Use `mplink` to couple their fields without requiring their mesh nodes to coincide. Give each field a unique name and use compatible units.

## Exchange heat between two layers

Each square layer has unit thickness and a heat capacity of 1 J/K. The upper layer starts at 340 K and the lower at 290 K. A positive rate of 2 W/(m³ K) transfers heat downwards while the upper layer is hotter. Both layers are insulated from their surroundings.

```p
record slab=cadrectangle(0,0,1,1);
record m=mpcomponent(mpmodel("Heat exchange"),"upper",cadmesh(slab,0.15));
m=mpunknown(m,"hot",options(unit="K",initial="340"));
m=mpweak(m,"hot",options(value="hot_t",dx="0.03*hot_x",dy="0.03*hot_y"));
m=mpcomponent(m,"lower",cadmesh(slab,0.24));
m=mpunknown(m,"cold",options(unit="K",initial="290"));
m=mpweak(m,"cold",options(value="cold_t",dx="0.03*cold_x",dy="0.03*cold_y"));
m=mplink(m,"hot","cold",options(mode="exchange",rate=2));
record sol=mpweaksolve(m,options(times=linspace(0,1,21),method="newton"));
record bottom=mpresult(sol,"cold");
matrix total=sol.integrals+bottom.integrals;
assert(norm(total-630)<1e-6 && norm(sol.link_defects)<1e-7);
display("Initial and final heat transfer (W)",sol.link_rates(1),sol.link_rates(end));
```

Initially the difference of 50 K drives 100 W into the lower layer. The heat transfer decays as the temperatures approach 315 K. Here the spatial integrals of temperature are numerically equal to the stored energies in joules because each layer has a volumetric heat capacity of 1 J/(m³ K).

## Choose a coupling mode

| Mode | Action |
| --- | --- |
| `exchange` | Transfers a load to the target and returns an equal and opposite load to the source. This is the default. |
| `one_way` | Drives the target towards the projected source. The source receives no return load. |
| `mean` | Drives the target towards the spatial mean of the source. The components may be far apart. |

The first two modes require the same physical support and thickness. Use straight segments, triangles or tetrahedra. To couple two boundary traces, set `source_boundary` and `target_boundary` to named boundary selections on the two region fields. Each selection must cover the same patch. Different polygonal approximations of a curved wall can leave gaps. In that case use a common piecewise planar wall.

## Check the balance

For a source field $u$ and target field $v$, the load entering the target is $rW(Pu-v)$, where $r$ is the rate and $W$ contains target nodal measures. On independent meshes $P$ averages the source using target basis functions over element intersections. This preserves constants and total integrals but may smooth steep gradients. Matching meshes transfer nodal values directly. Exchange returns the negative transpose action to the source, so one link suffices for both directions.

Each column of `link_rates` gives the integrated rate entering a target. The corresponding `link_defects` column gives the net input after including the return load. Expect a near-zero defect for exchange. For the other modes the defect is the one-way input. Prescribed boundary values and external sources can change the total inventory even when an exchange link balances.

Compare the [nonmatching layers](examples/multiphysics/equations-and-solvers/nonmatching-heat-exchange/nonmatching-heat-exchange.p) with the [mean feedback model](examples/multiphysics/equations-and-solvers/nonlocal-feedback/nonlocal-feedback.p), which uses two directed links over separated squares.
)HELP")},

{"PENTA-mp-weak-materials","Use Material Laws in Weak Forms","Toolboxes · Multiphysics Modelling · Use Material Laws in Weak Forms",QStringLiteral(R"HELP(
A material law gives the local property that multiplies a field or its gradient. For heat conduction this property is the conductivity $k$. Use `mplaw` to name it once, then refer to that name in each flux component. Studio evaluates the law at integration points and includes its temperature derivative in the Newton Jacobian.

## Use a table of conductivity values

The ends of a strip are held at 300 K and 340 K. Conductivity reaches 3000 mW/(m K) at 320 K. The solver expects W/(m K), so the peak conductivity entering the weak form is 3. The other two edges are insulated.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.16);
record m=mpcomponent(mpmodel("Conductivity"),"strip",grid);
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpunknown(m,"T",options(unit="K",initial="320"));
m=mplaw(m,"k",options(input="T",unit="mW/(m*K)",expected_unit="W/(m*K)",
    temperatures=[300,320,340],samples=[1000,3000,1000],
    interpolation="pchip",extrapolation="constant"));
m=mpweak(m,"T",options(value="320-640*x",dx="k*T_x",dy="k*T_y"));
m=mpessential(m,"T","left",300);
m=mpessential(m,"T","right",340);
record sol=mpweaksolve(m,options(method="newton"));
record err=mpverify(sol,"300+40*x");
display("Maximum temperature error (K)",err.max_error);
assert(err.max_error<1e-5);
```

The three samples and shape-preserving cubic interpolation give $k(T)=3-(T-320)^2/200$ in SI units within the table. For $T=300+40x$ the source $-\nabla\cdot(k\nabla T)$ is $640x-320$. The weak form subtracts this source in `value`. A small error therefore checks the conversion, the interpolated conductivity and the equation together.

## Specify one property source

| Option | Interpretation |
| --- | --- |
| `values` | One constant or the entries of a symmetric positive definite tensor in row order. |
| `formula` | A scalar expression in coordinates `x`, `y`, `z` in metres and temperature `T` in kelvin. |
| `temperatures` and `samples` | At least two strictly increasing absolute temperatures and one property row per temperature. |

Set `input` to the name of a temperature field. In a formula the symbol `T` denotes that field even if the field has another name. Omitting the input fixes the formula temperature at 300 K. A table always needs an input. The default `temperature_unit` is K. Set `unit` to the declared property unit and `expected_unit` to its compatible coherent SI unit. These checks do not determine whether the weak equation itself is dimensionally correct.

Linear interpolation is the default. At an interior knot its derivative uses the interval to the right. The last knot uses the interval to the left. Choose `interpolation="pchip"` for continuous slopes and shape preservation in each column. Outside the table, the default `extrapolation="error"` stops evaluation. Choose `"constant"` only when holding the nearest endpoint value with zero slope is appropriate.

## Represent a directional property

For `values=[4,1,1,2]` the first flux coefficient is `k_11*T_x+k_12*T_y` and the second is `k_21*T_x+k_22*T_y`. A three-dimensional tensor uses nine entries. For tabulated tensors keep the same order at each temperature. Each interpolated tensor must remain positive definite.

The [anisotropic plate](examples/multiphysics/heat-transfer/anisotropic-conduction/anisotropic-conduction.p) shows why a vertical gradient can coexist with zero vertical heat flux. The [tabulated strip](examples/multiphysics/heat-transfer/tabulated-conductivity/tabulated-conductivity.p) plots the temperature field and a conductivity profile.
)HELP")},
{"PENTA-mp-weak-solvers","Choose a Nonlinear Solver","Toolboxes · Multiphysics Modelling · Choose a Nonlinear Solver",QStringLiteral(R"HELP(
A weak equation becomes a set of residuals $F(u)$, one for each degree of freedom. Newton's method starts from the declared initial values and solves $J(u)\delta=-F(u)$ for a correction. The Jacobian $J$ describes how each residual changes when a field changes. Studio shortens a correction when the full step fails to reduce the residual sufficiently.

## Choose a method for mpweaksolve

| `method` | How Studio computes a correction | When to try it |
| --- | --- | --- |
| `"newton"` | Factor the assembled sparse Jacobian by LU. | Start here for small or strongly coupled systems. |
| `"segregated"` | Update each field in turn, recomputing the remaining residuals after each update. | Use for weakly coupled fields with invertible diagonal blocks. |
| `"newton_krylov"` | Apply the weak Jacobian directly to vectors inside restarted GMRES. | Try when factoring the whole system costs too much memory. |
| `"petsc"` | Send the assembled linear correction to the optional PETSc module for GMRES. | Use when the module is available and you want ILU or Jacobi preconditioning. |

## Check a matrix-free solve

On a unit square take $w=\cos(\pi x)\cos(\pi y)$. This field has zero normal derivative at the boundary and satisfies

$$
-\Delta w+w+w^3=(2\pi^2+1)w+w^3.
$$

Solve for the unknown `u` and compare the result with $w$. With `preconditioner="none"` the Krylov iteration needs only Jacobian actions. The optional tangent check compares a directional derivative with an independent residual difference.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.12);
record m=mpcomponent(mpmodel("Cubic diffusion"),"square",grid);
m=mpunknown(m,"u",options(initial="0"));
m=mpweak(m,"u",options(dx="u_x",dy="u_y",
    value="u+u^3-(2*pi^2+1)*cos(pi*x)*cos(pi*y)-(cos(pi*x)*cos(pi*y))^3"));
record sol=mpweaksolve(m,options(method="newton_krylov",
    preconditioner="none",check_tangent=true));
record err=mpverify(sol,"cos(pi*x)*cos(pi*y)");
display("Newton and GMRES iterations",sol.iterations,sol.linear_iterations);
display("Tangent discrepancy and L2 error",sol.tangent_error,err.l2_error);
assert(sol.tangent_error<1e-5 && err.l2_error<0.05);
```

## Reduce linear iterations

A preconditioner approximately solves the correction equation to help GMRES converge. For Newton–Krylov, `"auto"` and `"none"` use no preconditioner. Choosing `"block"` or `"amg"` assembles a matrix for preconditioning while the operator still uses direct Jacobian actions. Block preconditioning factors each field's diagonal block. Use algebraic multigrid (`"amg"`) for symmetric positive definite diffusion operators on the free degrees of freedom. The [matrix-free diffusion project](examples/multiphysics/equations-and-solvers/matrix-free-diffusion/matrix-free-diffusion.p) compares the field and iteration counts with and without multigrid.

For PETSc, `"auto"` selects incomplete LU (`"ilu"`). You can also select `"jacobi"` or `"none"`. A multiplier constraint can have a zero diagonal block. Start with coupled sparse Newton in that case.

## Interpret the diagnostics

`history` includes the initial maximum absolute residual and the value after each accepted iteration in the final solve. The stopping threshold is `absolute_tolerance` plus `tolerance` times the initial residual. The defaults are $10^{-11}$ and $10^{-9}$ respectively. Use `max_iterations` to limit nonlinear steps, and `linear_tolerance` and `max_linear_iterations` to control iterative linear solves. If the residual stalls, check the signs and constraints, inspect `tangent_error` and try [smaller load increments](penta-help://topic/PENTA-mp-weak-continuation). A small residual alone does not establish mesh accuracy.
)HELP")},

{"PENTA-mp-weak-continuation","Follow a Load with Continuation","Toolboxes · Multiphysics Modelling · Follow a Load with Continuation",QStringLiteral(R"HELP(
Continuation solves a sequence of stationary problems. Studio starts the first solve from the declared initial field and uses each converged solution as the initial guess at the next parameter value. This can help when a direct jump to the final load gives a poor starting point for Newton's method.

## Measure a nonlinear response

Consider $-\Delta u+u+u^3=L$ on a unit square with zero normal flux. The equilibrium is spatially constant, so its integral $c$ over the square satisfies $c+c^3=L$. At $L=2$ the integral should be one. Each row in the displayed table pairs a load with the computed response and the number of iterations needed at that load.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record m=mpcomponent(mpmodel("Load response"),"square",grid);
m=mpparameter(m,"load",0,"1");
m=mpunknown(m,"u",options(initial="0"));
m=mpweak(m,"u",options(value="u+u^3-load",dx="u_x",dy="u_y"));
record sol=mpweaksolve(m,options(continuation="load",
    parameters=linspace(0,2,9)));
display("Load, integral, iterations",[sol.parameters,sol.integrals,sol.iterations_per_step]);
assert(abs(sol.integral-1)<1e-7);
figure(1);
clf();
plot(sol.parameters,sol.integrals);
xlabel("Load");
ylabel("Integral");
title("Equilibrium response");
```

The curve flattens as the cubic term grows. The first solve may take zero iterations because the initial zero field already satisfies the equations at zero load.

## Inspect the path

| Result | Interpretation |
| --- | --- |
| `parameters` and `integrals` | One parameter value and one field integral per requested equilibrium. |
| `samples` | Each column contains the nodal field at one parameter value. |
| `values` and `integral` | The field and integral at the final parameter value. |
| `iterations_per_step` | Nonlinear iterations at each requested parameter value. |
| `history` and `residual` | Residual history and final residual for the last solve. |

Choose a uniquely named parameter declared with `mpparameter`. Provide finite values in the desired order. If a solve fails, insert extra values near that load. A prescribed parameter sequence can miss branches near a turning point. Use a separate study with `times` for physical time evolution.

The [nonlinear continuation project](examples/multiphysics/study-controls/nonlinear-continuation/nonlinear-continuation.p) checks a nonuniform solution against a known integral at each load. See [nonlinear solvers](penta-help://topic/PENTA-mp-weak-solvers) to choose a different correction method.
)HELP")},
 {"PENTA-mp-weak-product","Order Algebra Products in a Weak Equation","Toolboxes · Multiphysics Modelling · Order Algebra Products in a Weak Equation",QStringLiteral(R"HELP(
An algebra-valued field has one real coefficient per basis element. Each coefficient has a test equation. `mpweakproduct` adds a bilinear term to those equations using the multiplication table of the supplied algebra. The order of the two input lists determines which field multiplies on the left.

## Follow a quaternion rotation

For the ordinary time derivative $q_t=iq$, take $q(0)=(1+x)j$. The identity $ij=k$ gives a positive initial rate in the $k$ direction. The product $ji$ has the opposite sign. The auxiliary field $a$ below is constrained to the unit $i$ with four algebraic equations.

```p
algebra H=builtin_algebra("quaternion");
record grid=cadmesh(cadrectangle(0,0,1,1),0.3);
record m=mpcomponent(mpmodel("Ordered quaternion reaction"),"sheet",grid);
m=mpunknown(m,"q0",options(initial=0,algebra="H"));
m=mpunknown(m,"qi",options(initial=0,algebra="H"));
m=mpunknown(m,"qj",options(initial="1+x",algebra="H"));
m=mpunknown(m,"qk",options(initial=0,algebra="H"));
m=mpunknown(m,"a0",options(initial=0));
m=mpunknown(m,"ai",options(initial=1));
m=mpunknown(m,"aj",options(initial=0));
m=mpunknown(m,"ak",options(initial=0));
m=mpweak(m,"a0",options(value="a0"));
m=mpweak(m,"ai",options(value="ai-1"));
m=mpweak(m,"aj",options(value="aj"));
m=mpweak(m,"ak",options(value="ak"));
m=mpweak(m,"q0",options(value="q0_t"));
m=mpweak(m,"qi",options(value="qi_t"));
m=mpweak(m,"qj",options(value="qj_t"));
m=mpweak(m,"qk",options(value="qk_t"));
string coords="q0,qi,qj,qk";
m=mpweakproduct(m,coords,"a0,ai,aj,ak",coords,H,options(scale=-1));
record s=mpweaksolve(m,options(times=linspace(0,1,11),check_tangent=true));
record spin=mpresult(s,"qk");
display("Final k integral",spin.integral);
assert(spin.integral>0);
```

## Interpret the signs

The ordered residual is $q_t-aq$, so the scale is $-1$. The result and each operand list use the basis order $1,i,j,k$. The [quaternion reaction](examples/multiphysics/algebra-valued-fields/quaternion-weak-reaction/quaternion-weak-reaction.p) compares the integral with the backward Euler rotation. It also checks the differentiated product.

For a user-defined algebra supply its definition in place of `H`. Use a separate group of unknowns with algebraic equations for an inner product. For example, to form $(ab)c$ solve $w-ab=0$ and then use $w$ as the left operand. This keeps the parentheses explicit in a nonassociative algebra. The `algebra` field option is a label. The definition passed to `mpweakproduct` supplies the actual table.
)HELP")},
 {"PENTA-mp-weak-verify","Verify Fields and Parameter Sensitivities","Toolboxes · Multiphysics Modelling · Verify Fields and Parameter Sensitivities",QStringLiteral(R"HELP(
A small residual shows how closely the numerical field satisfies its discrete equations. To measure spatial error, choose a known field and derive a compatible source and boundary data. Compare the solution with that field inside the elements as well as at the nodes.

## Estimate the order of convergence

On the unit square take $u=g[x(1-x)+y(1-y)]$. Its negative Laplacian is $4g$. Set $g=1$ and solve at three mesh sizes.

```p
function record solve_plate(real h) {
    record grid=cadmesh(cadrectangle(0,0,1,1),h);
    record m=mpcomponent(mpmodel("Manufactured field"),"plate",grid);
    m=mpselect(m,"rim","boundary");
    m=mpparameter(m,"gain",1,"1");
    m=mpunknown(m,"u",options(initial=0));
    m=mpessential(m,"u","rim","gain*(x*(1-x)+y*(1-y))");
    m=mpweak(m,"u",options(value="-4*gain",dx="u_x",dy="u_y"));
    return mpweaksolve(m,options(sensitivity="gain",increment=0.0001,check_tangent=true));
}
record fine=solve_plate(0.075);
record medium=solve_plate(0.15);
record coarse=solve_plate(0.30);
string exact="x*(1-x)+y*(1-y)";
record a=mpverify(fine,exact);
record b=mpverify(medium,exact);
record c=mpverify(coarse,exact);
matrix h=[1/sqrt(fine.dofs),1/sqrt(medium.dofs),1/sqrt(coarse.dofs)];
matrix err=[a.l2_error,b.l2_error,c.l2_error];
real rate=mporder(h,err);
display("Estimated order",rate);
display("Fine mesh report",a.report);
display("Sensitivity error",norm(fine.sensitivity-fine.values));
```

`mpverify` uses degree-six quadrature for the integrated L2 error. `max_error` is a nodal maximum. The JSON string `report` records the mesh counts, time, measure and norms. For several fields select one with `mpresult`. The reference accepts `x`, `y`, `z` and `t`. `mporder` fits the log of the errors against the log of the spacings. Here the spacing comes from the number of nodes on a unit square. Expect a slope near two as the mesh is refined.

## Separate two derivative checks

`check_tangent=true` compares the assembled state Jacobian and the direct Jacobian action with independent directional differences. `sensitivity="gain"` requests two extra solves, one at each perturbed gain. The returned vector is the centred difference of the two final states divided by twice the increment. At unit gain this particular derivative should equal the field itself. Repeat with a different increment if round-off or solver tolerance affects the comparison.

The [manufactured solution](examples/multiphysics/equations-and-solvers/manufactured-convergence/manufactured-convergence.p) checks the exact integral as well. For linked fields inspect `link_rates` and `link_defects`. A small exchange defect measures cancellation of the two loads. Prescribed values or external sources can still change the total amount.
)HELP")},

 {"PENTA-mp-builder","Model Builder","Toolboxes · Multiphysics Modelling · Model Builder",QStringLiteral(R"HELP(
Model Builder organises the model into a tree. Under **Geometry**, expand a body to edit **Dimensions**, **Position**, **Rotation** or **Scale**. The compact tree groups the steps created by the transformation handles. Named and shared inputs remain available separately.

For a [torus example](penta-help://topic/PENTA-mp-builder-gizmo), try changing a radius and turning the ring upright. Enable **Show Transformation History** above the tree to inspect the individual steps in execution order.

## Solve a heated plate

1. Open **Modelling > Model Builder**. Choose the heated plate template or open [the heated plate script](examples/multiphysics/model-builder/builder-heated-plate/builder-heated-plate.p) and use **Open from Editor**.
2. Inspect the rectangle in [Geometry](penta-help://topic/PENTA-mp-builder-geometry). Choose **Build Mesh** to see the triangles in **Mesh**. The left edge is at 350 K and the right at 300 K. The other edges are insulated.
3. Choose **Solve** to open **Results**. The midline should drop from 350 K to 300 K. The mean should be 325 K. Choose **Run Checks** to see the midpoint in **Study log**.
4. Select the parameter `hot` in the tree, enter `380` and choose **Apply**. Solve again. The predicted midpoint is now 340 K. **Undo** and **Redo** let you revisit the edit.

**Solve** executes through the last solver step. **Run Checks** executes the whole model, including the example’s probes, assertions and display calls. Revise the reference checks if you change the physical problem. **Run File** in the source editor opens the script’s figures in Studio.

## Check the calculation in a script

Run the following in a new editor tab. The two end temperatures determine the straight line. A centre probe should recover their average.

```p
real hot=350;
record shape=cadrectangle(0,0,2,1);
record grid=cadmesh(shape,0.15);
record m=mpmodel("Steady plate");
m=mpcomponent(m,"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"solid","body",options(conductivity=5,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","left","fixed",options(value=hot,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T");
record sol=mpsolve(study);
matrix centre=mpprobe(sol,[1,0.5]);
assert(abs(centre(1)-(hot+300)/2)<1e-6);
display("Centre (K)",centre(1));
```

Start a new model with **New model** and use **Add** for each new step. Keep inputs above the steps that depend on them. Next try [selecting a mesh entity](penta-help://topic/PENTA-mp-builder-mesh), [assigning physics](penta-help://topic/PENTA-mp-builder-physics), [editing source](penta-help://topic/PENTA-mp-builder-source) or [comparing results](penta-help://topic/PENTA-mp-builder-results).
)HELP")},

 {"PENTA-mp-builder-geometry","Live Geometry Preview","Toolboxes · Multiphysics Modelling · Live Geometry Preview",QStringLiteral(R"HELP(
Open **Modelling > Model Builder > New model > Window cutout**. The **Geometry** tab shows the conducting frame before you generate a mesh. Drag to rotate, use the wheel to zoom, drag with the right mouse button to pan and choose **Fit** to restore the view. **Edges** outlines the CAD faces.

## Widen the opening

1. Select `width` under **Parameters** in the [window example](examples/multiphysics/model-builder/builder-window/builder-window.p). Enter `1.5` and pause. The cutter widens symmetrically inside the plate. **Revert** restores the original opening. **Apply** keeps the new width and clears calculations based on the old dimensions.
2. Select `cutter` in the geometry tree and enable **Through selected step**. Inspect both shapes before subtraction. Turn the option off to see the opening. Click a visible object to select its row. Expand the row to edit its properties.
3. Choose **Build Mesh**. The **Mesh** tab displays the solver elements. Pick a region or boundary here for an assignment. The drawing triangles in **Geometry** carry no solver tags.
4. Choose **Solve**. Switch between **Geometry**, **Mesh** and **Results** to compare the input, discretisation and computed potential. **Run Checks** reports a current of 18 A through the wider opening model, compared with 20 A originally.

Try this geometry-only script with **Modelling > Open from Editor**. It intentionally stops before meshing.

```p
real width=1;
record plate=cadbox(0,0,0,3,2,0.5);
record cutter=cadbox(1.5-width/2,0.5,-0.1,width,1,0.7);
record frame=caddifference(plate,cutter);
assert(abs(frame.volume-(6-width)*0.5)<1e-8);
```

## Identify materials and inspect curved shapes

Open the [two-part assembly](examples/multiphysics/model-builder/builder-assembly/builder-assembly.p). Select a part from the object list and choose **Isolate**. Material colours apply to whole objects or parts enclosed by a region box. Confirm tag-based, overlapping or partial assignments on the mesh. The colour scale in **Results** refers to a physical field.

In the [heated sphere](examples/multiphysics/model-builder/builder-sphere/builder-sphere.p), set `radius` to `0.75`. The surface changes as you edit. Use **Export > Figure (PNG)** after applying to save the active view.

Use [the object settings or transformation handles](penta-help://topic/PENTA-mp-builder-gizmo) to position a shape. Choose [File > Save](penta-help://topic/PENTA-mp-builder-file) to keep your draft.

## Diagnose a missing preview

Use positive dimensions and define operands above their Boolean operation. If an edit is incomplete, the last valid shape remains visible with a warning. Correct the value or choose **Revert**. **Refresh** reads imported CAD files again. Relative imports use the project root or the source folder.

The preview reads design parameters, supported real expressions and point arrays. It does not run the study or the rest of your script. Use **Run File** for expressions that need computed mesh or solution data. See [mesh selection](penta-help://topic/PENTA-mp-builder-mesh) and [result inspection](penta-help://topic/PENTA-mp-builder-results).
)HELP")},

 {"PENTA-mp-builder-gizmo","Move, Rotate and Scale Geometry","Toolboxes · Multiphysics Modelling · Move, Rotate and Scale Geometry",QStringLiteral(R"HELP(
Click a shape in **Geometry** or select its body in the model tree. The compact tree shows one expandable row for the object, including the transformations made with the handles. Select the body or **Dimensions** to edit the original parameters and expressions.

## Turn a torus upright

1. Choose **New model > Blank model** and **Add > Geometry > Torus**. Expand the torus. Under **Dimensions**, keep the major radius at `1` and the minor radius at `0.25`. The outer diameter is 2.5 model units.
2. In **Rotation**, set the axis to `(1, 0, 0)` and the angle to `90` degrees. Choose **Apply**. The ring now stands in the XZ plane. A planar sketch rotates about Z only.
3. In **Scale**, enter `1.5` and choose **Apply**. The uniform factor must be positive. The outer diameter is now 3.75, while **Dimensions** still shows the original radii.
4. In **Position**, set X to `2` and choose **Apply**. The torus centre moves to X = 2 in model units. **Revert** discards a pending settings change. **Undo** and **Redo** step through applied edits.

**Position** gives the current location of the reference point in model units. For a primitive with numeric coordinates, this can be the centre, base centre or lower corner. Other objects use the transformed origin so that parameter expressions remain intact. **Rotation** and **Scale** set the overall orientation and factor about this reference point.

Enable **Show Transformation History** above the tree to inspect each operation in order. The `cadrotate` angle is in radians, so a quarter turn is approximately 1.5708. Clearing the option restores the compact tree. Switching views leaves the generated script, saved model and undo history unchanged.

When a step is shared, named separately or driven by a formula, Studio can keep it as a separate construction step. The placement then applies to that step's output. For instance, a translation you wrote in a script keeps its original offset under **Dimensions**. **Position** shows any additional displacement. Renaming a generated output in the history can split the group. Check later references after renaming.

## Use the mouse

Choose **Move**, **Rotate** or **Scale** above the drawing. The coloured handles use the model axes. Red indicates X, green Y and blue Z. Dragging the background still controls the camera. Choose **Select** to hide the handles.

## Align two objects

1. Choose **Modelling > Model Builder > New model > Move and snap**. Select `sample` in the [example](examples/multiphysics/model-builder/builder-move/builder-move.p). Scroll back to leave room around the objects.
2. Choose **Move**. Drag a single arrow to stay on one axis, a coloured pad to move in its plane or the centre to move in the plane of the screen. The readout gives the change in model units.
3. Choose **Snap > Grid** and enter `0.25`. Drag the red arrow until the X displacement reads `2`. The centre moves from X = −1 to X = 1. Release, then choose **Run Checks**. The mean temperature should rise from 290 K to 310 K.
4. Choose **Undo**, then try **Snap > Vertex**. Drag the red arrow to a corner of the other object at X = 1. The arrow constrains the other two coordinates. For full alignment, drag the centre.

**Vertex**, **Edge** and **Surface** target a point, CAD edge segment or surface triangle on another visible object. The marker shows the target. Curved features use the display tessellation. Use numeric settings for exact coordinates. **Off** disables snapping.

## Change orientation and size

- [Rotate a solid](examples/multiphysics/model-builder/builder-rotate/builder-rotate.p). Select `strip` and choose **Rotate**. Set **Snap** to **15°** and drag the blue ring by 90°. The voltage span falls from 15 V to 5 V. When a ring is edge-on, orbit the camera until it is visible.
- [Scale a solid](examples/multiphysics/model-builder/builder-scale/builder-scale.p). Select `pad` and choose **Scale**. Set **Snap** to **0.1×** and pull a square out to **1.5×**. All dimensions grow by the same factor about the centre. The current rises from 4 A to 6 A.

The mouse handles pivot about the centre of the object's bounding box. This can differ from the reference point in **Position**. A partition moves as a whole. To move an operand, choose it in the tree and enable **Through selected step**. After the edit, clear that option to inspect the finished shape. Planar sketches use X and Y with rotation about Z.

## Keep or undo an edit

Press **Esc** during a drag to cancel. Release to commit one edit. **Undo** and **Redo** restore complete edits, including any extra transformation steps. A move can update simple numeric coordinates directly. Studio preserves a formula by inserting a translation when needed. The generated script records rotations in radians.

Right-click a body or tree entry and choose **Delete**. Like **Remove**, this deletes the whole grouped object in the compact tree. To remove just one operation, enable **Show Transformation History** and select that step before deleting. Later steps can still refer to a deleted shape. Update their inputs or undo the deletion. After changing geometry, check physical tags, selections and boundary locations before solving again. See [saving a model](penta-help://topic/PENTA-mp-builder-file).
)HELP")},

 {"PENTA-mp-builder-file","Save and Open Models","Toolboxes · Multiphysics Modelling · Save and Open Models",QStringLiteral(R"HELP(
A **.pmp** file stores the editable multiphysics model, its language and algebra settings and, optionally, numerical data. Open it with **Modelling > Open Model** or use the **File** menu inside Model Builder.

## Save a study and reopen it

1. Choose **New model > Window cutout**, then **Solve**. The mean potential in the frame should be 0.5 V.
2. In **File**, leave **Include mesh and results** checked. Choose **Save** (Ctrl+S) and enter a name. Studio adds the `.pmp` extension.
3. Close the model. Choose **Open** (Ctrl+O in Model Builder) and select your file. The model tree and settings are editable. Inspect **Mesh** and **Results** to see the saved numerical data without solving again.
4. Change a dimension and choose **Apply**. The previous mesh and fields no longer apply. Choose **File > Revert to Saved** to reload the file, or solve again and choose **Save As** to keep a separate copy.

## Choose what travels with the model

Clear **Include mesh and results** for a smaller definition-only file. The mesh and field data can be rebuilt after reopening it. With the option selected, Studio includes available meshes and the fields and time frames available in the Results viewer. The session, console variables, undo history and external CAD files are separate.

Opening refreshes the geometry preview and can read CAD references. Keep relative CAD files in the same layout beside the model. Refresh and rebuild after changing external inputs. Opening the model does not execute the study. Use **Send to Editor** to make a separate [Studio script](penta-help://topic/PENTA-mp-builder-source).

If a saved file has changed on disk, use **Save As** to preserve your edits before reopening the external version. If a snapshot exceeds the 256 MiB file limit, save the definition alone.
)HELP")},

 {"PENTA-mp-builder-mesh","Build a Mesh and Pick Selections","Toolboxes · Multiphysics Modelling · Build a Mesh and Pick Selections",QStringLiteral(R"HELP(
In [Model Builder](penta-help://topic/PENTA-mp-builder), a shape defines the geometry. Its mesh divides that geometry into triangles or tetrahedra. Materials use **regions**. Loads or prescribed temperatures use **boundaries**. Select a geometric entity of the correct kind before choosing **Use Selection**.

## Resolve a small hole

Open [the perforated plate](examples/multiphysics/model-builder/builder-perforated-plate/builder-perforated-plate.p). Inspect the rectangle and disk, then the difference operation. Choose **Build Mesh** and look for smaller elements around the bore. Pick an entity, check its location and use the selection to define a named region or boundary. For local refinement choose **Use Selection > Refine near pick**, enter a smaller target size, then rebuild. Return to **Mesh** after solving to assign geometry tags.

```p
record plate=cadrectangle(0,0,1,1);
record bore=caddisk(0.5,0.5,0.15);
record shape=caddifference(plate,bore);
record grid=cadmesh(shape,0.09,
    options(refine_box=[0.25,0.25,-0.1,0.75,0.75,0.1,0.025]));
record m=mpmodel("Bored plate");
m=mpcomponent(m,"plate",grid);
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
matrix ids=mpindices(m,"left");
assert(size(ids,1)>0 && grid.min_quality>0);
display("CAD and mesh areas",shape.area,grid.measure);
```

A selection box gives two corners in geometry coordinates. The left edge has x equal to zero at both corners. The last entry of `refine_box` gives the local target size, here 0.025. The CAD area is about 0.9293 square metres. The mesh approximates the bore by straight segments.

## Check a changed geometry

After a Boolean operation or remeshing, inspect the selected faces again. If the selected set is empty, check its dimension, units and bounds before changing the mesh size. Use [the sliced block](examples/multiphysics/model-builder/builder-slice/builder-slice.p) to inspect a three-dimensional interior. For perfect contact between separate materials see [interfaces](penta-help://topic/PENTA-mp-slab).
)HELP")},

 {"PENTA-mp-builder-physics","Assign Materials, Loads and Studies","Toolboxes · Multiphysics Modelling · Assign Materials, Loads and Studies",QStringLiteral(R"HELP(
Selections give a physical meaning to the mesh. A material describes what occupies a region. A field specifies the unknown. A boundary condition prescribes a value, a force or a flux. A study decides what to solve and when.

## Connect a conductor

Open [the conducting block](examples/multiphysics/model-builder/builder-conducting-block/builder-conducting-block.p) in Model Builder. Check the component length unit before assigning the conducting material to the body. Select the two opposing end faces separately. Set one to 1 V and ground the other at 0 V. Inspect the field name in the study and solve.

```p
record shape=cadbox(0,0,0,2,1,1);
record grid=cadmesh(shape,0.25);
record m=mpmodel("Voltage drop");
m=mpcomponent(m,"wire",grid,options(length_unit="mm"));
m=mpselect(m,"body","region");
m=mpselect(m,"terminal","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"ground","boundary",options(box=[2,0,0,2,1,1]));
m=mpmaterial(m,"metal","body",options(conductivity=10,conductivity_unit="S/m"));
m=mpfield(m,"V","electric");
m=mpboundary(m,"V","terminal","fixed",options(value=1,unit="V"));
m=mpboundary(m,"V","ground","fixed",options(value=0,unit="V"));
record study=mpstudy(m,"V");
record sol=mpsolve(study);
matrix v=mpprobe(sol,[0.001,0.0005,0.0005]);
assert(abs(v(1)-0.5)<1e-6);
display("Voltage at the centre",v(1));
```

The selection boxes use millimetres. A solution probe uses metres. The centre lies halfway between the end faces, so its potential is 0.5 V. If the solve fails, verify that both faces have distinct, nonempty selections, the material covers the domain and every field name matches its study.

## Choose a different study

Use [two materials](examples/multiphysics/model-builder/builder-layered-wall/builder-layered-wall.p) for a change of slope across a wall. Use [electrothermal coupling](examples/multiphysics/model-builder/builder-joule-heating/builder-joule-heating.p) to pass electric losses into heat. For forces and reactions try [a loaded beam](examples/multiphysics/model-builder/builder-solid-beam/builder-solid-beam.p). An [unsteady flow](examples/multiphysics/model-builder/builder-pulse/builder-pulse.p) needs a time grid and initial state.
)HELP")},

 {"PENTA-mp-builder-source","Edit Model Builder Source","Toolboxes · Multiphysics Modelling · Edit Model Builder Source",QStringLiteral(R"HELP(
**Generated script** shows the individual statements, including the transformations grouped under each body. Enable [Show Transformation History](penta-help://topic/PENTA-mp-builder-gizmo) to locate those steps in the tree. Choose **Send to Editor** to work on an editable copy of the model. Save it as a `.p` file. To load an edited script back into the tree, make its tab active and choose **Open from Editor**. The geometry preview reads CAD inputs, including referenced CAD files. Meshing, solving and checks start only on request.

## Round trip a weak equation

Copy this script into a tab and open it in Model Builder. Compare the expression strings in the weak equation step with the original text. Keep quotes around expressions evaluated by the equation solver.

```p
% Pentarnion Model Builder 1
record shape=cadrectangle(0,0,1,1);
record grid=cadmesh(shape,0.065);
record m=mpmodel("Poisson residual");
m=mpcomponent(m,"plate",grid);
m=mpselect(m,"rim","boundary");
m=mpunknown(m,"u",options(initial="0"));
m=mpweak(m,"u",options(value="-2*pi^2*sin(pi*x)*sin(pi*y)",
    dx="u_x",dy="u_y"));
m=mpessential(m,"u","rim",0);
record sol=mpweaksolve(m,options(method="newton"));
assert(abs(sol.integral-4/acos(-1)^2)<0.01);
display("Integral",sol.integral);
```

The exact field is $\sin(\pi x)\sin(\pi y)$ and its integral is about 0.4053. Change the mesh size to 0.04 and run the check again. See [the full weak equation project](examples/multiphysics/model-builder/builder-weak-equation/builder-weak-equation.p).

## What can I import?

Use a sequence of declarations, assignments and supported commands ending in semicolons. Keep one value per property and one final `options(...)` list with distinct keys. Simple arithmetic, matrices, indexing, comparisons, assertions, display and basic plot commands are supported. The version comment is optional on input. Generated source normalises spacing and may move a comment to the next step.

Keep loops, function definitions, file writes and other procedural code in a separate script. Unsupported constructs produce a diagnostic with the source line. Correct that line in the editor and import again. Import checks structure. Use Studio's checker for names and types and [solve the model](penta-help://topic/PENTA-mp-builder) to validate the physics.
)HELP")},

 {"PENTA-mp-builder-results","Compare Results and Export Reports","Toolboxes · Multiphysics Modelling · Compare Results and Export Reports",QStringLiteral(R"HELP(
After **Solve**, choose **Compare** to open a second view of the current calculation. Select a different field or saved frame in the second view. To track one quantity over time, use the same units and compare values at the same location. Editing the model clears the views. Export a figure before changing a parameter if you want to compare different runs.

## Follow a cooling peak

Open [the transient plate](examples/multiphysics/model-builder/builder-transient-heat/builder-transient-heat.p). Solve and inspect the saved frames. The hottest point cools as heat spreads through the insulated plate. A peak value changes even though the total stored heat stays constant.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.075);
record m=mpmodel("Thermal mode");
m=mpcomponent(m,"plate",grid,options(thickness=1,thickness_unit="m"));
m=mpselect(m,"body","region");
m=mpmaterial(m,"solid","body",options(conductivity=10,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat",options(initial="300+20*cos(pi*x)",
    capacity=100,capacity_unit="J/(m^3*K)"));
record study=mpstudy(m,"T",options(type="transient",method="bdf2",
    end_time=1,step=0.025,save_every=10,tolerance=1e-9,absolute_tolerance=1e-10));
record sol=mpsolve(study);
matrix peak=max(sol.samples);
matrix drift=max(abs(sol.stored-sol.stored(1)));
assert(numel(sol.times)==5 && drift(1)<1e-6);
display("Times (s)",sol.times,"Peak temperatures (K)",peak);
```

The five saved times include the initial state and the final second. Expect a fall from 320 K to about 307.5 K. Halving `save_every` doubles the number of saved intervals. To study temporal accuracy, reduce the integration step as well and compare at matching times.

## Share the evidence

Export a PNG for a single view, an HTML report to record the result, or a self-contained HTML animation for several saved frames. Keep the model source alongside the export so another person can reproduce the calculation. In [the load sweep](examples/multiphysics/model-builder/builder-load-sweep/builder-load-sweep.p) the horizontal axis is source density rather than time. Compare [steady channel flow](examples/multiphysics/model-builder/builder-channel-flow/builder-channel-flow.p) with [the channel during startup](examples/multiphysics/model-builder/builder-pulse/builder-pulse.p) to see the effect of an inlet ramp.
)HELP")},

{"PENTA-mp-ions","Ionic Flux and Electrode Reactions","Toolboxes · Multiphysics Modelling · Ionic Flux and Electrode Reactions",QStringLiteral(R"HELP(
When the concentration differs across a channel, diffusion drives ions towards the dilute side. An electric potential can cancel that flux. The Nernst voltage is the potential difference that gives zero flux for one mobile species.

## Find an equilibrium and disturb it

`mpions` samples a one-dimensional profile on a planar display mesh. By default, positive flux points towards increasing x. Concentrations are in mol/m³, diffusivities in m²/s and potential in volts.

```p
record screen=cadmesh(cadrectangle(0,0,1,1),0.15);
record eq=mpions(screen,"nernst",options(valence=1,left=100,right=10));
record driven=mpions(screen,"nernst",options(left=100,right=10,voltage=0));
assert(abs(eq.metrics.equilibrium-0.05915935)<1e-8);
assert(abs(eq.metrics.current)<1e-8 && driven.metrics.flux>0);
display("Mobility and flux",eq.metrics.mobility,driven.metrics.flux);
```

The equilibrium voltage is $RT\log(c_L/c_R)/(zF)$. Reverse the valence to reverse the voltage. Choose `negative` as the concentration field for a negative valence. The [equilibrium project](examples/multiphysics/electrochemistry/ion-equilibrium/ion-equilibrium.p) compares the concentration and potential profiles.

## Compare a membrane and an electrode

For a 1:1 electroneutral salt use `"diffusion"`. The two species have equal molar flux at open circuit. Specify both permeabilities in m/s to insert a membrane at mid-channel. The two entries at that position in `traces.distance` resolve the jump. See [selective ion diffusion](examples/multiphysics/electrochemistry/ion-membrane-diffusion/ion-membrane-diffusion.p).

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record salt=mpions(grid,"diffusion",options(permeability_plus=2e-4,permeability_minus=2e-5));
record redox=mpions(grid,"electrode",options(overpotential=0.05,exchange=1));
assert(abs(salt.metrics.current)<1e-8);
assert(redox.metrics.current>0 && redox.metrics.current<redox.metrics.limiting_current);
display("Membrane jump (mV)",1000*salt.metrics.jump);
display("Reaction current (A/m^2)",redox.metrics.current);
```

The one-electron Butler–Volmer law includes diffusion of both forms. Positive current oxidizes the reduced form at x = 0. Change `overpotential` in volts and compare with the signed mass-transfer limit. This is a steady electrode model. For charging between blocking electrodes use [Poisson–Nernst–Planck transport](penta-help://topic/PENTA-mp-pnp).
)HELP")},

 {"PENTA-mp-pnp","Double Layers and Electroosmotic Flow","Toolboxes · Multiphysics Modelling · Double Layers and Electroosmotic Flow",QStringLiteral(R"HELP(
A charged wall attracts counterions. Their distribution changes the potential, which in turn changes the ion flux. Poisson–Nernst–Planck (PNP) transport resolves this feedback.

## Choose a spatial model

- `mpions` solves a one-dimensional profile. Set `length` in metres and refine `intervals`. A finer display mesh changes only the sampling.
- `mpcell` with `"resolved"` solves potential and two mobile species throughout a tetrahedral electrolyte. Here the element size is a physical resolution choice. The default mesh unit is one nanometre.
- Choose [electroneutral compartments](penta-help://topic/PENTA-mp-cell-electric) for larger volumes where charge layers are represented by membrane capacitance.

```p
record screen=cadmesh(cadrectangle(0,0,1,1),0.12);
record charged=mpions(screen,"pnp",options(steps=40,duration=2e-6,voltage=0.05));
assert(charged.metrics.balance<1e-8);
display("Debye length (nm)",charged.metrics.debye*1e9);
mpplot(charged,options(field="potential",frame=41));
```

In [the double-layer study](examples/multiphysics/electrochemistry/ion-double-layer/ion-double-layer.p), `"double_layer"` connects the wall to a reservoir. `"pnp"` applies a voltage step to a closed channel. Check both ion inventories and the signed wall charges. For [electroosmotic flow](examples/multiphysics/electrochemistry/ion-electroosmosis/ion-electroosmosis.p), `"electroosmosis"` uses the transverse charge profile to drive a fully developed slit flow along x. The current includes advection. Set `field=0` to isolate pressure-driven flow.

## Resolve the charge in a volume

```p
record electrolyte=cadbox(0,0,0,60,15,15);
record grid=cadmesh(electrolyte,5);
record sol=mpcell(grid,"resolved",options(bulk=1,voltage=0.025,duration=1e-7,steps=40,frames=11));
assert(sol.metrics.mass_error<1e-9 && sol.metrics.minimum_concentration>0);
display("Poisson residual and limited edges",sol.metrics.poisson_error,sol.metrics.corrected_edges);
mpplot(sol,options(field="charge"));
```

Use a connected volume with flat electrodes at the minimum and maximum x coordinates. Both species are blocked on every face. The side walls are insulating. `fixed_charge` is in C/m³. Inspect `positive_mass` and `negative_mass` in `sol.traces`. The solver limits negative transport weights on obtuse meshes and takes smaller steps as needed. Compare finer and better-shaped meshes before interpreting thin layers.
)HELP")},

 {"PENTA-mp-patches","Membrane Charging and Voltage Clamp","Toolboxes · Multiphysics Modelling · Membrane Charging and Voltage Clamp",QStringLiteral(R"HELP(
A membrane stores charge. Applied current first charges the capacitance, then progressively leaves through conducting channels. For an isolated patch the balance is $C_m\,dV/dt=I_{\mathrm{app}}-I_{\mathrm{ion}}$.

## Charge a leaky capacitor

`mpmembrane` uses mV, ms, µF/cm², mS/cm² and µA/cm². Each planar mesh node is an independent patch. Positive applied current enters the patch. Positive ionic current leaves it.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record sol=mpmembrane(grid,"passive",options(current=1,cm=1,g_leak=0.1,cm_gradient=1));
real exact=-65+10*(1-exp(-1));
assert(abs(sol.metrics.final_voltage-exact)<1e-8);
display("Time constant at left edge (ms)",1/0.1);
mpplot(sol,options(field="voltage"));
```

In [passive charging](examples/multiphysics/membrane-dynamics/membrane-passive/membrane-passive.p), `cm_gradient` adds to the capacitance across the normalised x coordinate. The left patch has a time constant of 10 ms. The right one takes twice as long. `sol.traces.time_ms` indexes the detailed probe at minimum x. `sol.times` indexes saved spatial frames in **seconds**.

## Impose a voltage

Open [voltage clamp](examples/multiphysics/membrane-dynamics/membrane-voltage-clamp/membrane-voltage-clamp.p). The `"voltage_clamp"` mode holds `v0` outside the pulse and `command` from `onset` to `offset`. Each ideal jump contributes charge $C_m\Delta V$ over one time step. Compare integrated capacitive charge when changing `dt`. The peak depends on the step size. `ionic_current` excludes the capacitive contribution.

Use [active channels](penta-help://topic/PENTA-mp-channels) to apply current and let voltage evolve. For spatial conduction between sites, choose [a conducting cell](penta-help://topic/PENTA-mp-cell-electric).
)HELP")},

 {"PENTA-mp-channels","Hodgkin–Huxley and Markov Channels","Toolboxes · Multiphysics Modelling · Hodgkin–Huxley and Markov Channels",QStringLiteral(R"HELP(
Opening a channel changes conductance. In a Hodgkin–Huxley patch the sodium and potassium currents depend on three voltage-dependent gates. A Markov channel instead tracks the fractions in explicitly connected states.

## Trigger a spike

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record sol=mpmembrane(grid,"hodgkin_huxley",options(current=20,onset=1,offset=2,dt=0.01));
assert(sol.metrics.spikes==1 && sol.metrics.peak_voltage>35);
display("Peak voltage (mV)",sol.metrics.peak_voltage);
plot(sol.traces.time_ms,sol.traces.voltage);
```

In [the action-potential project](examples/multiphysics/membrane-dynamics/membrane-action-potential/membrane-action-potential.p) the pulse lasts 1 ms. Compare sodium and potassium currents and inspect `m`, `h` and `n`. `spikes` counts upward zero crossings at the probe. Refine `dt` before judging the spike time. `density_gradient` varies the active conductance factor along x.

## Check probability conservation

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record sol=mpmembrane(grid,"markov",options(alpha=0.4,beta=0,inactivate=0.4,recover=0));
assert(sol.metrics.probability_error<1e-10);
assert(abs(sol.metrics.final_open-4*exp(-4))<1e-9);
display("Open fraction at 10 ms",sol.metrics.final_open);
```

The [three-state project](examples/multiphysics/membrane-dynamics/membrane-markov/membrane-markov.p) starts closed and follows two irreversible transitions with rate 0.4 per ms. The open fraction is $0.4t\exp(-0.4t)$ for time in ms. Leave out inactivation and recovery for a closed–open pair. More general transition graphs and [custom channel laws](penta-help://topic/PENTA-mp-cell-host) are available in C++.
)HELP")},

 {"PENTA-mp-compartments","Calcium Diffusion and Nuclear Exchange","Toolboxes · Multiphysics Modelling · Calcium Diffusion and Nuclear Exchange",QStringLiteral(R"HELP(
A compartment can mix internally while exchanging material through its boundary. Here calcium is a passive tracer. Concentration is in mol/m³. The membrane is impermeable to the tracer at the outside of the cell.

## Start with one compartment

```p
record grid=cadmesh(cadsphere(0,0,0,5),1.2);
record sol=mpcell(grid,"calcium",options(initial=1,gradient=0.4,duration=0.05,steps=60,frames=11));
assert(sol.metrics.mass_error<1e-9);
assert(sol.metrics.final_range<sol.metrics.initial_range);
mpplot(sol,options(frame=1));
```

Switch to frame 11 to see diffusion reduce the initial gradient. The default length unit is one micrometre. Set `length_scale` in metres per mesh unit. The diffusivity `diffusion` is in m²/s. `duration` and `sol.times` are in seconds. Make `steps` divisible by `frames-1`.

## Add the nucleus

In [nuclear calcium exchange](examples/multiphysics/cell-modelling/cell-nuclear-calcium/cell-nuclear-calcium.p), `cadfragment` keeps two conforming regions. The outer region is the cytoplasm. `permeability` controls transport across the shared nuclear envelope in m/s.

```p
record pair=cadfragment(cadsphere(0,0,0,5),cadsphere(0,0,0,2));
record grid=cadmesh(pair,1);
record sol=mpcell(grid,"nucleus",options(nuclear_initial=0.1,permeability=1e-5));
assert(sol.metrics.nucleus_mean>0.1 && sol.metrics.mass_error<1e-9);
display("Nuclear mean (mol/m^3)",sol.metrics.nucleus_mean);
```

Try `permeability=0` and replace the uptake check with a check for a constant mean. Use `traces.cytoplasm` and `traces.nucleus` for quantitative comparisons. Display vertices average adjacent tetrahedra. The transport approximation weights connections by face area divided by centre distance. Check mesh shape and step refinement, particularly on skew tetrahedra.
)HELP")},

 {"PENTA-mp-cell-electric","Cellular Electrodiffusion","Toolboxes · Multiphysics Modelling · Cellular Electrodiffusion",QStringLiteral(R"HELP(
Use a conducting volume when neighbouring membrane sites interact through the cell. A monovalent binary electrolyte occupies the cytoplasm and its surroundings. The bulk is electroneutral. The membrane stores charge, passes a selective ionic current and carries a gate on each face.

## Choose the bath

- [Branched cell](examples/multiphysics/cell-modelling/cell-branched-kinetics/cell-branched-kinetics.p) uses `"branched"` with a finite mixed bath. `bath_ratio` gives its volume relative to the cell. `heterogeneity` changes local conductance and activation along x.
- [Cell and extracellular space](examples/multiphysics/cell-modelling/cell-electrodiffusion/cell-electrodiffusion.p) uses `"coupled"` with a meshed exterior. The inner volume is the cell. Its shared boundary is the membrane.

```p
record pair=cadfragment(cadsphere(0,0,0,7),cadsphere(0,0,0,5));
record grid=cadmesh(pair,1.4);
record sol=mpcell(grid,"coupled",options(voltage_initial=-0.065,capacitance=0.01,conductance=1));
assert(sol.metrics.mass_error<1e-9 && sol.metrics.charge_error<1e-17);
display("Final membrane voltage (mV)",1000*sol.metrics.voltage_mean);
mpslice(sol,options(field="voltage",plane="xy",position=0,planar=true));
```

The two bulk potentials are solved together with capacitive charging. `capacitance` is in F/m², `conductance` in S/m² and `applied` in A/m². Positive applied current enters the cell. Set `diffusion` and `counter_diffusion` in m²/s. Exchange across a face removes from one side the same amount it supplies to the other.

## Read the correct voltage

Select `voltage` in Results for potential relative to the bath mean. In a script use `mpslice` to see through the bath. Specify `position` in mesh units and use `frame=1` for the initial state. The default is the last frame. For the voltage jump, use `traces.membrane_voltage` in volts. It is the area-weighted difference before nodal averaging. The `gate` field is zero away from membrane vertices. `metrics.charge_error` accumulates absolute balance defects in coulombs. Refine the time step and mesh to assess accuracy separately. To resolve space charge use [a PNP volume](penta-help://topic/PENTA-mp-pnp).
)HELP")},

 {"PENTA-mp-cell-swelling","Osmotic Swelling and Stretch Gating","Toolboxes · Multiphysics Modelling · Osmotic Swelling and Stretch Gating",QStringLiteral(R"HELP(
Water moves in response to an osmotic pressure difference. As the cell grows, the bath loses water, concentrations change and the membrane area increases. A stretch-sensitive gate then alters the current.

## Compare swelling and shrinkage

```p
record grid=cadmesh(cadsphere(0,0,0,5),1.3);
record wet=mpcell(grid,"swelling",options(osmolyte_in=300,osmolyte_out=260,stretch_gain=20));
record dry=mpcell(grid,"swelling",options(osmolyte_in=300,osmolyte_out=320,stretch_gain=20));
assert(wet.metrics.volume_ratio>1 && dry.metrics.volume_ratio<1);
assert(wet.metrics.mass_error<1e-9 && dry.metrics.mass_error<1e-9);
display("Relative volumes",wet.metrics.volume_ratio,dry.metrics.volume_ratio);
mpplot(wet,options(field="displacement",coordinate=1,deformation_scale=1));
```

Open [osmotic swelling](examples/multiphysics/cell-modelling/cell-osmotic-swelling/cell-osmotic-swelling.p) and choose **Run Checks**. Inspect `displacement` in Results. The example colours the surface by x displacement in mesh units and applies the full displacement vector at its physical scale. Compare `traces.relative_volume`, `traces.mean_gate` and `traces.membrane_voltage`. Set `stretch_gain=0` to remove the direct stretch response while retaining dilution and area changes.

## Interpret the mechanics

`osmolyte_in` and `osmolyte_out` are initial impermeant concentrations in mol/m³. Both mobile ions contribute to pressure. `hydraulic` is water permeability in m/(Pa s), `viscosity` is in Pa s and `modulus` is in Pa. `stiffness_gain` changes the elastic response with concentration.

The model has one deformation mode, uniform scaling about the volume centroid. It includes radial viscous drag and tracks charge on the moving membrane. Local shape changes, bending and general three-dimensional fluid flow are outside this model. Use the [fluid and solid coupling tools](penta-help://topic/PENTA-mp-fsi) for resolved fluid motion.
)HELP")},

 {"PENTA-mp-cell-host","Native Channel Kinetics","Toolboxes · Multiphysics Modelling · Native Channel Kinetics",QStringLiteral(R"HELP(
A C++ host can use its own kinetic equations while Studio and other applications retain separate user interfaces. Link `penta::mp_cellular` and include `penta/cell_host.hpp`. The complete example is `src/multiphysics/examples/cellular_host.cpp`. No desktop application is required.

## Check a baseline first

```p
record grid=cadmesh(cadsphere(0,0,0,5),1.4);
record sol=mpcell(grid,"branched",options(conductance=0,applied=0,gradient=0,voltage_initial=-0.065));
assert(abs(sol.metrics.voltage_mean+0.065)<1e-8);
display("Relative mass drift",sol.metrics.mass_error);
```

With no selective conductance and no stimulus, the membrane retains its starting charge. Check this limit before substituting a kinetic law.

## Attach a channel in C++

1. Supply a zero-based mesh, mode and numeric settings through `penta::mp::cell::Input`. Set `check` to throw on cancellation.
2. Call `simulate(input,factory)` for `branched`, `coupled` or `swelling`. The factory receives each reference face centre in metres. Return a `ChannelKinetics` object with separate initial state for that site.
3. Advance that state at the supplied voltage and strain. Callbacks use milliseconds and millivolts. Return a finite `open_probability` between zero and one. The cell solver computes the reversal potential and current. A host must avoid counting the same current twice.
4. Compare field frames in seconds and inspect the stored balance errors. For isolated patches use `initialMembrane` and `stepMembrane` in `penta/membrane.hpp`. A Markov graph can have more states in C++ than in the script preset.

This interface accepts host-supplied functions. It does not load an external project's files. See [the membrane patch example](penta-help://topic/PENTA-mp-patches).
)HELP")},

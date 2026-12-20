# Multiphysics Modelling

A **model** describes a physical system. Each **component** owns a mesh, named sets of cells and faces, material properties, fields and conditions. A **study** takes a snapshot of one model and chooses one or more fields. For example, current can heat a conductor and the temperature can change the conductivity at the same location.

This toolbox solves stationary and time-dependent problems in heat transfer, electrical conduction, electrostatics, reactive transport, membrane exchange and custom conservation laws on conforming triangles in the XY plane and tetrahedra in space. It also solves incompressible flow, static and dynamic solid mechanics, moving-domain transport and two-way fluid–structure interaction. Linear and quadratic elements are available. At a contact, the two sides can have different temperatures or potentials.

If you already have a model, choose a study by the question you want to answer.

| Question | Procedure |
| --- | --- |
| How can I simulate ionic transport, membrane charging or swelling? | [Choose a cellular study](#electrochemistry-and-cellular-models). |
| Can I edit a model without writing the whole script? | [Start with Model Builder](#start-with-model-builder). |
| Can I check the geometry before meshing? | [Inspect an opening before solving](#inspect-an-opening-before-solving). |
| How do I change a radius or enter an exact angle? | [Edit a body in the compact tree](#edit-a-body-in-the-compact-tree). |
| How do I drag a body into position? | [Move, rotate and scale a solid](#move-rotate-and-scale-a-solid). |
| Can I reopen a model with its results? | [Save and reopen a model](#save-and-reopen-a-model). |
| How do I transport a field on a growing domain? | [Move the mesh and conserve bulk and surface amounts](#move-a-boundary). |
| Where will a structure resonate? | [Compute modes and sweep the forcing frequency](#predict-a-vibration). |
| Does a flexible wall change the flow? | [Compare prescribed motion with two-way coupling](#couple-a-fluid-to-a-moving-wall). |
| How do I continue from a saved state? | [Inspect and resume a moving study](#inspect-and-resume-a-moving-study). |
| How do I find velocity and pressure together? | [Solve incompressible flow](#solve-incompressible-flow) and check drag and flow rates. |
| How can flow affect another physical process? | [Couple a fluid to heat, species and solids](#couple-a-fluid-to-heat-species-and-solids). |
| How far will a solid move under load? | [Check extension, reaction and energy](#test-a-solid-in-tension), then [verify a strain energy](#verify-a-strain-energy). |
| How will heating or swelling deform a body? | [Drive a solid with a scalar field](#drive-a-solid-with-a-scalar-field). |
| Is the mesh fine enough? | [Compare a quantity and every field on successive grids](#check-spatial-convergence). |
| How quickly does the model change? | [Control the accuracy and output times](#choose-adaptive-time-steps-and-output-times), then [inspect the solver history](#inspect-accepted-steps-and-error-estimates). |
| When does a controller switch? | [Define a time or threshold event](#switch-loads-at-times-and-thresholds). |
| What happens after a steady load changes? | [Use an equilibrium as the initial state](#start-a-transient-study-from-equilibrium). |
| Which input gives the lowest peak temperature? | [Compare parameter values](#sweep-parameters-and-continue-solutions). |
| Can I continue an earlier run? | [Read a checkpoint and resume](#save-and-resume-a-transient-study). |

## Start with a heated plate

In Studio, create a language 0.2 script and run the whole block. The mesh step uses the Geometry and Meshing toolbox with OpenCASCADE and Gmsh. A native C++ application can [supply its own mesh](../src/multiphysics/README.md).

```p
record grid=cadmesh(cadrectangle(0,0,2,1),0.2);
record m=mpmodel("Heated plate");
m=mpcomponent(m,"plate",grid,
    options(length_unit="mm",thickness=1,thickness_unit="mm"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
matrix left_edges=mpindices(m,"left");
display("Number of heated edges",size(left_edges,1));
m=mpmaterial(m,"solid","bulk",
    options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat",options(initial=300));
m=mpboundary(m,"T","left","flux",options(value=60000,unit="W/m^2"));
m=mpboundary(m,"T","right","fixed",options(value=290,unit="K"));
record study=mpstudy(m,"T");
record sol=mpsolve(study);
assert(abs(sol.flux(1,1)-60000)<0.1);
display("Temperature range (K)",min(sol.values),max(sol.values));
display("Net heat supply (W)",sol.balance);
figure(1);
clf();
mpplot(sol);
xlabel("x (m)");
ylabel("y (m)");
title("Plate temperature (K)");
```

The imposed inward flux heats the left edge. The temperature drop equals flux times length divided by conductivity, or 60 K. Expect 350 K at the left and 290 K at the right. The 1 mm² cross-section carries 0.06 W. The prescribed right edge removes this heat, so its summed reaction is negative. The net supply should be close to zero.

## Choose a physics interface

Suppose you know the permittivity of a dielectric and want the charge on an electrode. Use `mpphysics` to name the physics, the unknown and the material coefficients. Studio then constructs the field and its equation. You can combine this field with other physics interfaces and with fields declared using `mpfield`. Declare each unknown only once. Add materials even if you give the coefficients directly in the physics options.

| Interface | Field and governing inputs |
| --- | --- |
| `heat_transfer` | Temperature in K. Supply `conductivity` in W/(m·K) or use the material value. Give `source` in W/m³. |
| `electric_currents` | Potential in V. Supply `conductivity` in S/m or use the material value. Give `source` in A/m³. The flux is current density. |
| `electrostatics` | Potential in V. Give absolute `permittivity` in F/m and optional `charge_density` in C/m³. The flux is electric displacement. |
| `transport_diluted_species` | Concentration in mol/m³. Supply `diffusivity` in m²/s. Add a source, prescribed velocity or drift as needed. |
| `chemical_reaction` | Same concentration and source units as a transported species. Diffusivity defaults to zero. Use `mpreaction` for a shared reaction. |
| `membrane_transport` | A state on a named interface or boundary. The default field and source units are mol/m² and mol/(m²·s). |
| `general_form_pde` | Choose the field and source units. Specify `diffusion`, `source` and additive flux components. |
| `coefficient_form_pde` | Choose the field and source units. Supply the factors for the flux, reaction and forcing terms. |
| `creeping_flow` and `laminar_flow` | Velocity and pressure on a fixed mesh. Declare density in kg/m³ and viscosity in Pa s in a [flow study](#solve-incompressible-flow). |
| `solid_mechanics` | Vector displacement in m. Choose the strain model, elastic properties and supports in a [stationary solid study](#test-a-solid-in-tension). |

For the transport and equation interfaces, `mpstudy` selects the fully coupled domain solver. Use `selection` to restrict a volume field to a region, or omit it for the whole component. Give every participating field name to `mpstudy`, including the names used in coefficient expressions. Supply numerical inputs in SI. For time-dependent storage set `initial` and a numerical `capacity`, with an optional `capacity_unit`. The electrical interfaces solve for a potential at each time. For contact between distinct regions see [Electrical power at a joint](#electrical-power-at-a-joint).

### Check the charge on a capacitor

The gap is 1 mm, the electrode area is 10 mm² and the relative geometry is uniform. Multiplying the absolute permittivity by area and dividing by gap gives a capacitance of 4 × 10⁻¹³ F. At 5 V the positive electrode should store 2 × 10⁻¹² C. Displacement points into the dielectric there, so the inward charge equals the negative of the outward flux.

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

The selection boxes use millimetres. The assembly uses metres. A small absolute tolerance makes the residual test meaningful on the picocoulomb scale. Double the out-of-plane thickness to check that both charge and capacitance double while potential stays fixed.

## Choose the geometry and the selections

Attach a complete `cadmesh` result with `mpcomponent`. Use `cadfragment` before meshing to retain shared material faces. A triangle surface embedded in three dimensions has no volume. Use a volume mesh for a solid.

- `mpselect` creates a named selection on the latest component. Use `region`, `boundary`, `interface`, `vertex` or `edge`. Omit options to include every entity of that kind.
- A box contains six coordinates in mesh units, ordered xmin, ymin, zmin, xmax, ymax, zmax. All vertices must lie inside or on the box. A planar mesh uses z = 0.
- `options(tags=[2,5])` selects mesh group identifiers. Use `cadgroups` to inspect them. For vertices and edges the numbers identify individual entities. Edges are sorted unique vertex pairs. A box and tags on the same selection must both match.
- Use `mpindices` to check the matching rows before assigning physics. Selection rows refer to the input mesh. When inspecting a solution use its own connectivity, especially at a finite contact.

Each update returns a new model. Assign it back to `m` or keep the previous value to compare variants. Complete a component before adding the next one. Use `mpstudy(m,"T",options(component="plate"))` to revisit an earlier component. Recreate the study after changing inputs.

## Give each region a material

Every cell needs exactly one material. A scalar conductivity is isotropic. A symmetric positive definite matrix gives a conductivity tensor in the mesh axes. Material sources are constant per material. Add further quantities with `mpproperty`.

| Quantity | Heat | Electric |
| --- | --- | --- |
| Field | temperature in K | potential in V |
| Conductivity | W/(m*K) | S/m |
| Volume source | W/m^3 | A/m^3 |
| Inward boundary flux | W/m^2 | A/m^2 |
| Robin or contact conductance | W/(m^2*K) | S/m^2 |
| Nodal reaction | W | A |

Use `mpconvert(1,"mm","m")` to convert compatible quantities. Enter products explicitly and use parentheses for a grouped denominator. Use K for absolute temperature. The symbol C means coulomb. Mesh coordinates use the component's length unit, which defaults to metres. For a planar model, give a positive thickness and its own unit or accept the default 1 m.

When sharing a material between studies, set `thermal_conductivity` and `electrical_conductivity` with `mpproperty`. The study prefers the matching name over `conductivity`. The same rule applies to `heat_source` and `current_source` relative to `source`. Other properties such as density are available to a native host as model data. The stationary equation uses only the active conductivity and source.

## Choose a field and conditions

Use `mpfield(m,"T","heat")` or `mpfield(m,"V","electric")`. The default unknown is real. Set `options(type="complex")` for two coordinates, `options(type="vector",width=3)` for three or `options(type="tensor",width=9)` for a 3 by 3 tensor. For a four-coordinate algebra use, for example, `options(type="algebra",algebra="H",width=4)`. The algebra identifier records the host's basis convention. The linear solver treats these coordinates independently. In a coupled study, a law can reference any real coordinate by name. A scalar load is broadcast. Supply a row of values for distinct loads.

An initial value sets the starting guess on free nodes. This affects solver work. A stationary study has no time step. The standard conduction solver covers the whole region. For separate unknowns on selected regions, boundaries and interfaces, see [Couple separate domains](#couple-separate-domains).

| Condition | How to specify it |
| --- | --- |
| Fixed field | `"fixed",options(value=300,unit="K")` |
| Inward heat flux | `"flux",options(value=60000,unit="W/m^2")` |
| Insulated face | `"insulated"` or leave the exterior face unassigned |
| Cooling to an ambient temperature | `"robin",options(value=290,unit="K",coefficient=4000,coefficient_unit="W/(m^2*K)")` |
| Periodic pair | `"periodic",options(paired="other")` on one of two translated, matching boundary meshes with opposite normals |
| Perfect interface | `mpinterface(m,"T","joint","continuity")` or leave the interface unassigned |
| Finite contact | `mpinterface(m,"T","joint","contact",options(coefficient=4000,coefficient_unit="W/(m^2*K)"))` |

A contact transfers heat at its conductance times the temperature jump. Zero conductance isolates the two sides. For pure conduction each connected part needs a fixed value or a positive Robin conductance to determine the absolute field. Assign a face only once per field.

## Read and check a solution

For ordinary conduction the flux is minus conductivity times the field gradient. The divergence of this flux equals the volume source. The single-field linear solver uses conjugate gradients with diagonal preconditioning. Set `tolerance` and `max_iterations` on the study to change the default relative tolerance of 1e-10 and limit of 5,000 iterations.

| Result | Interpretation |
| --- | --- |
| `points`, `cells`, `regions` | Solution coordinates in metres, one-based connectivity and input region IDs |
| `values`, `reactions` | One row per solution point and one column per real field coordinate |
| `flux` | One row per cell, with x, y and optionally z together for each coordinate |
| `sources`, `source_unit` | Mean volume source density in each cell, including the local Joule term |
| `integrals`, `integral` | Integrated generation for all coordinates and for the first coordinate, respectively |
| `measure` | Volume in m³, including planar thickness |
| `balances`, `balance` | Net supply for each coordinate and the signed value with largest magnitude |
| `iterations`, `residual` | Maximum iteration count and maximum recomputed free-equation residual norm across coordinates |
| `converged` | 1 on success. Invalid or unconverged studies raise a diagnostic |

Use `mpplot(sol,options(coordinate=2))` for the second real coordinate. A volume plot shows the exterior. At a contact two solution points may occupy the same position. Read the point IDs through each side's cells to recover the jump. For a periodic equation with shared prescribed points, sum reactions over the whole terminal. The solver stores a shared reaction at one prescribed point.

A small residual checks the assembled equations. Also compare the result with an analytical solution, refine the mesh and check the integrated supply. A global balance alone cannot detect a misplaced selection.

## Define a stationary equation

For each unknown `u`, Studio solves the conservation law

$$
\nabla\cdot\mathbf F = s,\qquad
\mathbf F=-D\nabla u+\mathbf f.
$$

The scalar source `s` can create or consume the quantity. Diffusion `D` must be positive. The additive flux `f` can depend on other fields or their gradients. Insulation and prescribed normal flux refer to the **total** flux. Check that a custom flux preserves a well-posed problem.

This example is a unit square. The solution `u = 1 + x` makes the x flux `−(2+x)+0.1(1+x)`. Its derivative is −0.9. This gives an independent check on the signs of the source and flux.

```p
record mesh=cadmesh(cadrectangle(0,0,1,1),0.1);
record m=mpmodel("Nonlinear transport");
m=mpcomponent(m,"square",mesh);
m=mpselect(m,"inside","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"film","inside");
m=mpfield(m,"u","equation",options(unit="1",source_unit="1/s",initial=1.5));
m=mpequation(m,"u",options(diffusion="1+u",source="-0.9",flux_x="0.1*u"));
m=mpboundary(m,"u","left","fixed",options(value=1,unit="1"));
m=mpboundary(m,"u","right","fixed",options(value=2,unit="1"));
record sol=mpsolve(mpstudy(m,"u"));
assert(abs(sol.integral+0.9)<1e-8);
mpplot(sol);
```

A formula can use coordinates in metres, field values, gradients such as `u_x` and `u_y`, and named scalar material constants in SI. A 3D equation can also use `z` and `u_z`. For a field with several coordinates use `q_1`, `q_2` and their gradients such as `q_1_x`. Set `coordinate=2` to apply a term only to the second coordinate, or `material="film"` to select a material. Avoid overlapping definitions of the same term.

Specify the field and source units in coherent SI. Flux units are source units times metres. Diffusivity units are flux units times metres divided by field units. A direct `mpequation` formula returns SI values. A property formula returns a number in the unit supplied to `mpproperty`. Studio checks the declared units and converts them at the boundary of the calculation. The author is responsible for dimensional consistency **inside** formulas.

## Couple electric current and heat

In the [3D feedback example](../examples/multiphysics/electricity/electrothermal-feedback/electrothermal-feedback.p), the conductivity decreases as temperature rises. Run this block to check how the temperature field changes the electrical power.

```p
record grid=cadmesh(cadbox(0,0,0,2,1,1),0.15);
record m=mpmodel("Electrothermal feedback");
m=mpcomponent(m,"block",grid,options(length_unit="m"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,1]));
m=mpmaterial(m,"conductor","bulk");
m=mpproperty(m,"conductor","thermal_conductivity",1,"W/(m*K)");
m=mpfield(m,"V","electric",options(initial=2));
m=mpfield(m,"T","heat",options(initial=300));
m=mpboundary(m,"V","left","fixed",options(value=4,unit="V"));
m=mpboundary(m,"V","right","fixed",options(value=0,unit="V"));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
native function real sigma_law(real T) {
    return 1.0/(1.0+0.01*(T-300.0));
}
m=mpproperty(m,"conductor","electrical_conductivity",@sigma_law,"S/m");
m=mpcouple(m,"joule_heating","V","T");
m=mpcouple(m,"temperature_feedback","T","V");
record study=mpstudy(m,"V,T",options(coupling="fully_coupled",jacobian="automatic"));
record run=mpsolve(study);
record temp=mpresult(run,"T");
display("Total heat generation in watts",temp.integral);
mpplot(run,options(field="T"));
assert(abs(temp.integral-4*1.973956)<0.01);
```

The electrical flux is the current density. At each integration point `joule_heating` adds its dot product with the local electric field (negative potential gradient) to the heat source. An explicit `temperature_feedback` link checks that the conductivity reads temperature. The formula itself creates the dependence. A law can also use a string such as `"1/(1+0.01*(T-300))"`. A native function must return a single supported expression with real arguments named after its inputs. The expression compiler differentiates the law once per evaluation using forward automatic differentiation.

| Study mode | How to choose |
| --- | --- |
| `one_way` | Solve in the listed order if later fields never affect earlier ones. Use it for voltage driving heat at constant conductivity. |
| `segregated` | Update each scalar equation in turn and repeat the sweep. This reduces the size of each linear solve. Strong feedback may stall. |
| `fully_coupled` | Assemble all derivative blocks and take a damped Newton step for the whole system. This is the default for systems. |

Coupled equations share one conforming component mesh. The system supports up to 16 real coordinates in total. A single linear field can have up to 64. Where contacts split the unknowns, the coordinates of one field share its own result mesh. Use `mpresult` to select another field before reading its points and cells.

### Check convergence and accuracy

The shared-field solver uses a degree-two quadrature rule on each triangle or tetrahedron. The Jacobian differentiates the discrete equations at these points. For each scalar equation the free residual norm must satisfy `norm <= absolute_tolerance + tolerance * scale`. Automatic scales use the first norm above the absolute tolerance, possibly at a trial step. Set `scales` to positive values in equation order if physical scales are known. The last entry of `history` is the largest scaled residual across equations. The history begins with the initial guess. A segregated iteration is a complete sweep. In one-way mode each accepted scalar step adds an entry.

Start with physically meaningful initial fields. For invalid trial states or slow progress inspect `backtracks`, check denominators and positive diffusivities, and try a smaller `relaxation`. A failed solve raises R2297. Agreement of two solvers on the same mesh tests the nonlinear iteration. To assess discretisation error, refine the mesh and compare with an independent reference.

## Follow a field through time

A transient study needs an initial state and a law for storage. For each field `u`, Studio solves **C ∂u/∂t + div F = source**. The capacity C converts a change in the field into a change in stored quantity. For temperature use volumetric heat capacity in J/(m³·K). For concentration in mol/m³ with a source in mol/(m³·s), use a dimensionless capacity of 1. The [insulated plate](../examples/multiphysics/heat-transfer/transient-heat/README.md) shows why a temperature profile can change while the total heat stays constant.

Supply `capacity` and `capacity_unit` in `mpfield`. For a layered solid a material property such as `T_capacity` overrides the field value on that material. A zero capacity gives an instantaneous constraint, as for a quasi-static electric potential. For a fixed-step study, specify a consistent starting potential if you need it in the initial frame. [Adaptive BDF](#choose-adaptive-time-steps-and-output-times) can [compute initial algebraic values](#initialise-differential-and-algebraic-fields).

Give `initial` a number or a formula in position and time such as `"300+20*cos(pi*x)"`. The formula uses SI coordinates and evaluates at `start_time`. In volume and surface source expressions `t` is the current time in seconds. For time-dependent exterior conditions, see [Apply a changing load](#apply-a-changing-load).

| Fixed-step study setting | Choice |
| --- | --- |
| `type="transient"` | Solve all selected fields together at each step. List region fields before boundary fields. |
| `start_time`, `end_time` and `step` | The default start is zero. Choose a later end and a positive maximum step in seconds. Studio divides the interval into equal steps that land on the end time. |
| `method` | `"backward_euler"` is first order and the default. `"bdf2"` uses backward Euler once, then two previous states for a second-order backward difference. |
| `save_every` | Keep every nth step plus both endpoints. Use larger intervals to reduce the space needed for the history. |
| `max_steps` | Limit the number of actual steps, including steps between saved states. The default is 10,000. |

The method uses linear finite elements with lumped capacity at the nodes. Each step uses a fully coupled Newton solve. Check time accuracy by halving `step` at fixed mesh size. Try [a reaction with a known solution](../examples/multiphysics/transport/transient-reaction/README.md) before combining time and mesh refinement.

## Transfer material between a volume and its surface

A sealed chamber initially contains one mole. Material leaves the fluid and adheres to the wall. Some of it can return. The wall concentration has units of mol/m², so adding it directly to a volume concentration in mol/m³ would have no physical meaning. Compare the integrated amounts instead.

```p
record mesh=cadmesh(cadrectangle(0,0,1,1),0.2);
record m=mpmodel("Closed chamber");
m=mpcomponent(m,"chamber",mesh);
m=mpselect(m,"inside","region");
m=mpselect(m,"wall","boundary");
m=mpmaterial(m,"fluid","inside");
m=mpfield(m,"u","equation",options(unit="mol/m^3",source_unit="mol/(m^3*s)",
    initial=1,capacity=1,capacity_unit="1"));
m=mpfield(m,"s","equation",options(location="boundary",selection="wall",
    unit="mol/m^2",source_unit="mol/(m^2*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.1"));
m=mpequation(m,"s",options(diffusion="0.01"));
m=mpexchange(m,"u","s","0.4*u-0.1*s","mol/(m^2*s)");
record bulk=mpsolve(mpstudy(m,"u,s",options(type="transient",method="bdf2",
    end_time=1,step=0.05,save_every=2)));
record film=mpresult(bulk,"s");
matrix error_max=max(abs(bulk.stored+film.stored-1));
assert(error_max(1)<1e-8);
display("Time (s) and amount on the wall (mol)",[film.times,film.stored]);
figure(1);
clf();
mpplot(bulk,options(field="s",frame=6));
```

The default thickness gives 1 m³ of fluid and 4 m² of wall. The rate `0.4*u-0.1*s` uses the fluid concentration at the wall. Positive values transfer material to the surface. Studio integrates the rate once per boundary quadrature point and applies opposite contributions to the two equations. Do not add a second flux for the same transfer. The table shows about 0.62 mol on the wall after one second. Frame 6 shows the wall at 0.5 s. The [membrane project](../examples/multiphysics/transport/membrane-exchange/README.md) checks the signed rates and the approach to equilibrium.

On a planar mesh the surface consists of exterior edges times thickness. In space it consists of exterior triangular faces. An exposed rim has zero tangential flux. Set a constant surface diffusion coefficient in `mpequation`, or omit it for local kinetics. A surface source creates or removes material independently of exchange. With `mpexchange`, each surface field receives one exchange law. For several transfers through one surface use `mptransfer`. Multiple surface fields may share a volume donor. Each law can use the local surface value and the traces of selected volume fields.

### Read a saved solution

Use `mpresult` to switch fields before reading data. A surface has its own mesh. Its rows need not coincide with the volume rows. The final `values`, `flux`, `sources` and `reactions` refer to the end time. `mpplot` accepts a one-based `frame` number, which defaults to the last saved state.

| Result | Meaning |
| --- | --- |
| `times` and `samples` | One time per saved state. Sample rows correspond to points. For width w, frame k occupies columns (k−1)w+1 through kw. |
| `stored` and `exchange` | One row per saved time and one column per coordinate. The first integrates capacity times the field. The second gives the instantaneous net exchange rate **into** the field. |
| `balance_history` | Signed generation, exchange and external supply minus the discrete storage rate. The first entry is zero by convention. Later entries use the integration steps even when frames are skipped. |
| `steps`, `iterations` and `backtracks` | Totals for the entire integration. `step_iterations` and `step_backtracks` refer to individual saved steps. `history` describes the final Newton solve. |

## Couple separate domains

A temperature field shared by two perfectly bonded materials has one value at their joint. A membrane can instead sustain a concentration difference. Give each side its own field so that both values can exist at the same point. If the membrane also stores material or has a local state, give it an additional surface field.

1. Fragment the geometry and mesh it once. Use `mpindices` to verify that each `"region"` selection contains the intended cells and each `"interface"` selection contains only the shared faces. Assign one material to every cell.
2. Give each region field a `selection` in `mpfield` or `mpphysics`. Leaving this out extends the field across the component. For an internal surface, use `location="interface"` and a named interface selection. For an exterior surface, use `location="boundary"` and a boundary selection.
3. Use `mpequation` for diffusion or local production. A surface equation gives tangential transport. For a local state without diffusion, use `mpkinetics` instead. A volume law can read other fields defined on those cells. An interface law can also read the limiting values (traces) of adjacent volume fields.
4. Specify the exchange once with `mptransfer(m,"joint","u","v",rate,unit)`. A positive rate leaves `u` and enters `v`. A negative rate reverses the flow. For two volumes, each selected face must separate the specified domains. A volume and a surface can exchange in either direction. A rate must have compatible units on both sides, such as mol/(m² s) for amount transfer or W/m² for heat.

Choose `options(type="domains")` for a stationary study or `options(type="transient",domains=1,end_time=1,step=0.05)` for a time history. Studio also selects this solver automatically for restricted region fields, interface fields, transfers, local kinetics, model parameters or boundary expressions. List the transfer endpoints and all fields read by the laws in the same study.

### Track transfer through a gate

Two unit cubes start with a total of one mole, all on the left. A planar mesh with unit thickness represents the cubes. The gate starts closed and tends to one with a time constant of 0.5 s. The permeability equals the opening fraction times 0.4 m/s. The exterior is sealed.

```p
record grid=cadmesh(cadfragment(cadrectangle(0,0,2,1),
    cadrectangle(0,0,1,1)),0.25);
record m=mpmodel("Gated transfer");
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
m=mpparameter(m,"rise",2,"1/s");
m=mpparameter(m,"speed",0.4,"m/s");
m=mpfield(m,"g","equation",options(location="interface",selection="joint",
    unit="1",source_unit="1/s",initial=0,capacity=1,capacity_unit="1"));
m=mpkinetics(m,"g","rise*(1-g)");
m=mptransfer(m,"joint","u","v","speed*g*(u-v)","mol/(m^2*s)");
record a=mpsolve(mpstudy(m,"u,v,g",options(type="transient",domains=1,
    method="bdf2",step=0.05,end_time=1,save_every=5)));
record b=mpresult(a,"v");
record gate=mpresult(a,"g");
matrix amount=a.stored+b.stored;
matrix drift=max(abs(amount-1));
display("Time, amount on the right and total amount",[a.times,b.stored,amount]);
assert(drift(1)<1e-7 && mpintegrate(b)>0);
assert(abs(mpaverage(gate)-(1-exp(-2)))<0.003);
```

At 1 s the analytical opening fraction is `1 − exp(−2)`, about 0.865. This mesh and step give about 0.123 mol on the right. The gate controls the rate and stores no material. Sum only the two amounts in moles. If the membrane binds the solute, include its stored amount as well, as in the [catalytic interface](../examples/multiphysics/transport/catalytic-interface/README.md). Halve the time step and refine the mesh separately to check the transferred amount.

A local differential state needs a positive capacity. With capacity one, `mpkinetics(m,"g","rise*(1-g)")` gives the time derivative. To solve an instantaneous relation such as `a = g²`, declare a second dimensionless field on the same support with `source_unit="1"`, no capacity and initial value zero for this example. Use `mpkinetics(m,"a","a-g*g",options(algebraic=1))`. For the fixed-step study, choose initial values that make the residual vanish. Include `a` in the study and use it in the rate law. An algebraic state cannot be a transfer endpoint. See the [selective membrane](../examples/multiphysics/transport/selective-membrane/README.md) for the complete differential and algebraic system.

### Put a gate on a shared face

A membrane can store a species per unit area or a local opening fraction. Use `mpphysics` with `membrane_transport` and a named interface selection. For an exterior surface use `location="boundary"`. The default units describe amount per area. For a dimensionless gate, override both `unit` and `source_unit`. To prescribe a local rate with `mpkinetics`, omit the diffusion and source terms in the physics declaration.

With three equal resistances in series and 3 V applied, the jump across the contact is 1 V. The rate then reduces to `1-2*g` per second. From an initially closed gate, the opening fraction is `(1-exp(-2*t))/2`.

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

Here voltage drives the gate. The [voltage-gated membrane project](../examples/multiphysics/membrane-dynamics/voltage-gated-membrane/README.md) also lets the opening fraction change the conductance. The constant-jump solution no longer applies in that case.

### Apply a changing load

Define a named scalar with `m=mpparameter(m,"ramp",5,"K/s")`. A fixed condition such as `mpboundary(m,"T","rim","fixed",options(value="300+ramp*t",unit="K"))` prescribes 305 K at 1 s. Use coordinates `x`, `y` and, in three dimensions, `z` in metres, with `t` in seconds. A fixed value can use these variables and parameters. Flux and Robin laws can also depend on local field values. For example, `"flux",options(value="2*(305-T)",unit="W/m^2")` supplies heat when the surface is cooler than 305 K. Use a named parameter for each constant needed in a formula. A material property name alone does not define a parameter.

### Measure a field or an interface

Select a field with `mpresult` before calling a measurement function. For the two regions above, `a` holds `u` and `b` holds `v`. Each field has its own node order. Comparing the same row in the two `values` arrays may compare unrelated points.

| Call | Interpretation |
| --- | --- |
| `mpintegrate(a)` | Integral over the selected volume or surface, including thickness in 2D. This integrates the field directly. Use `stored` for the capacity-weighted amount. |
| `mpaverage(b)` | Integral divided by the measure of the field's domain. |
| `mptrace(a,"joint")` | Column of limiting values at the selected face nodes. |
| `mpjump(a,"u","v","joint")` | First trace minus second at matching nodes. The initial jump is 1 mol/m³. |
| `mpprobe(a,[0.5,0.5])` | Piecewise linear interpolation at one or more points on the field's domain. One column per point, one row per saved time, or one row for a stationary study. |
| `mpflux(a,"joint")` | Integral of the final cell flux along the outward normal. Each face needs exactly one adjacent cell from this field. |
| `mpbalance(a)` | Final signed balance defect for the selected equation. Use `balance_history` to inspect saved steps. |

For `mpintegrate`, `mpaverage`, `mptrace` and `mpjump`, append `options(frame=1)` to read the initial saved frame. The default is the final value. Frame numbers count saved states, including the initial state. To inspect a probe history, display `[a.times,mpprobe(a,[0.5,0.5])]`. To sample a whole profile in one call, pass a matrix of positions in metres. Use one point per row with two columns in the XY plane or three in space. The output columns follow the point order.

Flux is positive outwards. A prescribed positive boundary load is inward. The cell gradient gives a mesh-dependent estimate of the outward flux. Use `exchange` to check paired transfer rates and the change in `stored` to check a closed inventory. In a transient system, a small balance defect can coexist with rapid net accumulation.

## Electrical power at a joint

Current flowing between two bodies can generate heat in the contact as well as inside the conductors. Use a separate voltage on each side. Give `mptransfer` the current density in A/m², positive from the first side to the second. Its product with the voltage jump is the local electrical power per area. Couple **both** voltages to the same temperature. Studio then includes the contact contribution once.

Each of the following two bodies has resistance 1 Ω. The contact adds another ohm. A 3 V drop therefore gives 1 A and 3 W, of which 1 W is released at the joint.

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

The final thermal result reports `joule_bulk`, `joule_contact` and their sum `joule_power` in watts. The volume integral `integral` includes the bulk Joule heat and other volume sources. It excludes the surface contribution. Adding `integral` to `joule_power` would count the bulk loss twice. In this example, the heat leaving the two fixed-temperature ends equals the electrical terminal power.

## Combine flow, drift and diffusion

Heat and concentration respond differently to a prescribed velocity. For `heat_transfer`, set the volumetric `capacity` and supply velocity components in m/s. Studio subtracts capacity times the directional derivative of temperature along the velocity from the heat source. For `transport_diluted_species`, advection enters the **flux**. Its x component is `-D*c_x + velocity_x*c - mobility*c*V_x`.

Declare the driving voltage first. Give the concentration field both a signed `mobility` in m²/(V·s) and the name of the `potential`. Here a 1 V rise per metre makes the drift exactly cancel the flow. A concentration drop of 1 mol/m³ over a metre then gives a purely diffusive outlet rate of 0.1 mol/s.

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

The velocity is input data. No momentum equation is solved. With advection or drift larger than the diffusive contribution, refine the mesh and inspect the minimum concentration for oscillations.

## Share one reaction rate between species

In an isolated volume, using the same rate to consume A and produce B makes it easy to check conservation. Supply `mpreaction` with the field names, signed stoichiometric coefficients in that order, one rate expression and its unit. All participants must occupy the same region. Other fields defined there can influence the rate. The [reactive chamber](../examples/multiphysics/transport/reactive-chamber/README.md) includes temperature feedback.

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

Here the coefficient vector `[-1,1]` gives a one-to-one conversion. Two independent checks matter. A + B should stay constant and A should approach its exact value exp(−0.4) mol at one second as the step is reduced. If two molecules of A form one of B, use `[-2,1]` and monitor A + 2B instead.

## Write a general or coefficient form equation

Both forms balance storage and the divergence of a physical flux against a source. Use `capacity` for the coefficient of the time derivative. Set `unit` for the field and `source_unit` for the source. Formulas may use field values, spatial coordinates and volume derivatives such as `u_x`. You are responsible for the physical dimensions of a formula.

| Quantity | General form | Coefficient form |
| --- | --- | --- |
| x flux | `-diffusion*u_x + flux_x` | `-c*u_x - alpha_x*u + gamma_x` |
| Source | `source` | `f - a*u - beta_x*u_x - beta_y*u_y`, with an additional `-beta_z*u_z` in 3D |

The y and z fluxes follow the same convention. The alpha terms occur inside the divergence. The beta terms occur outside it. Interchanging them can change both the PDE and the boundary flux.

The following stationary test prescribes an exact solution of 1 + x. Its x flux is −1 − x with derivative −1, which agrees with the source in both formulations.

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

## Use real coordinates of an algebra on selected regions

For a quaternion in basis order 1, i, j, k, left multiplication by i sends (a, b, c, d) to (−b, a, −d, c). Write each component law using `mpequation` and one-based names `q_1` through `q_4`. The basis tag records the convention. You supply the ordered product explicitly. With q initially 1, the exact rotation at one second has first two coordinates cos(1) and sin(1).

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

For transfer between two regions, declare equal-width fields and use the same basis on each side. Give `mptransfer` an explicit `options(coordinate=1)` for the first pair of coordinates. Supply a separate law for each other component that crosses the joint. The [quaternion subdomains project](../examples/multiphysics/algebra-valued-fields/quaternion-subdomains/README.md) checks the integrated solution. Two quaternion fields consume eight of the sixteen available real coordinates.

## Choose adaptive time steps and output times

The solver can take short steps while a field changes quickly and longer steps as it settles. Choose the times at which you need the answer separately from the internal time steps. Use `method="bdf"` for adaptive backward differentiation on a domain study. Adaptive studies use the IDAS solver. Omit `step` and `save_every`. The fixed-step choices remain `"backward_euler"` and `"bdf2"`.

### Check the cooling curve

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

### Set tolerances and sampling

Supply increasing `output_times` in seconds. Studio adds the start and end once each. Here the four saved times are 0, 0.1, 0.5 and 1 s. Each requested time is a strict stop, so a denser grid can change the solver's steps. Omitting the list requests just the endpoints. For sharp switches use events.

Set `rtol` for relative accuracy and `atol` in the field's SI units for small values. Use a scalar or one absolute tolerance per real coordinate in study order. An excessively large `min_step` can prevent convergence. Use `max_step` to resolve a fast transient and `max_steps` to limit work.

Set `max_iterations` for the Newton iterations in an adaptive step (default 8) and `max_ic_iterations` for initialisation (default 15). Both limits accept integers from 1 to 1000. Use `rtol` and `atol` for adaptive accuracy. Omit `tolerance`, `absolute_tolerance`, `relaxation`, `scales` and `max_backtracks`.

Repeat with tighter tolerances and compare the observable of interest. Then refine the mesh separately.

## Initialise differential and algebraic fields

Some fields store energy or material. Others satisfy an instantaneous constraint. Together they form a differential-algebraic system. At the start of an adaptive study the solver keeps the prescribed differential state and adjusts the algebraic unknowns and differential rates to satisfy the equations.

### Start a conductor at 300 K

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

### Diagnose an inconsistent start

Here voltage has zero capacity and temperature has positive capacity. The first absolute tolerance applies to V and the second to T. At each trial state the electric potential must be uniquely determined. Give each disconnected conductor a voltage reference. Check the initial gate values and all fixed boundary data if the solver cannot find a consistent state. If the residual decreases but reaches the iteration limit, try a larger `max_ic_iterations`.

This procedure supports regular index-one systems. To start all fields at equilibrium, first run a stationary study.

## Switch loads at times and thresholds

An event changes a named model parameter during an adaptive study. A scheduled event has a known time. A state event waits for a field average to cross a threshold. The solver applies the change and restarts the time integration with consistent algebraic data.

### Stop heating at a target temperature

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

### Define the switch

Use `time` in seconds. Add `period` to repeat a scheduled assignment. For a pulse train define separate on and off events with the same period. Each `value` uses the unit declared by `mpparameter`.

A threshold uses the spatial mean of a scalar field over its support. For example a local hot spot can exceed 302 K before the average reaches 302 K. Choose `direction=1` for rising, −1 for falling, or 0 for either. Set `max_step` small enough to resolve successive crossings and `max_events` to cap the number of changes.

Read `event_times` and `event_indices` together to identify the switches. A frame requested at a switch reports the state after the change.

## Inspect accepted steps and error estimates

Two runs can have the same saved frames and very different amounts of solver work. The adaptive solver reports a separate history of its accepted intervals.

### Inspect a fast reaction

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

### Interpret the history

| Field | Meaning |
| --- | --- |
| `times` and `samples` | Times and field values retained for output. |
| `step_times` and `timesteps` | End time and length of each accepted interval in seconds. |
| `orders` | Order used by the integration method. |
| `iterations_per_step` | Nonlinear solver work for the step. |
| `errors` | Estimated local time error scaled by tolerances, reported as a weighted root mean square. |
| `error_failures` and `convergence_failures` | Failed error tests and nonlinear convergence failures. |

Change the plot quantity to `"iterations"`, `"order"` or `"error"` to examine the other histories. A spike near a load change can be physical. Persistent small steps warrant a check of the units, the scale of each field and the initial values. Compare final concentrations against an independent solution to assess accumulated error.

## Start a transient study from equilibrium

A stationary study can supply the initial nodal values for a later transient. This is useful when a specimen equilibrates before an applied load begins to change.

### Apply a rising source to an equilibrated plate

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

### Keep the field layout consistent

Provide the complete result in `initial_solution`. Reuse the same domain component, mesh and field list in the same order. If you remesh the geometry, solve the stationary problem again on the new mesh. The new study sets its own clock and applies its own boundary values.

To continue a calculation from a saved simulation time, use a checkpoint.

## Sweep parameters and continue solutions

A parameter sweep solves the same study for a family of input values. Use named parameters in the model before you construct the study. Each parameter value uses its declared unit.

### Compare three boundary temperatures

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

### Read the table

Match each row of `parameters` to the same row of `table`. Its four columns are the spatial mean, minimum, maximum and integrated source for the selected scalar field. The first field is the default. The plot uses the last case.

Use one column per parameter. In `"paired"` mode each input row gives a case. In `"cartesian"` mode the two columns above give four combinations, with the last parameter changing fastest. Limit the number of requested cases with `max_points`.

For a stationary study `continuation=true` uses each successful state as the next guess. A recoverable failure can trigger intermediate solves up to `max_bisections` per interval. Only requested points enter the table. Check `attempts` and `bisections` to see the additional work.

## Save and resume a transient study

A checkpoint saves a simulation state to disk. When you resume a transient, the solver starts a new integration history at the saved time. This is a numerical restart, so a resumed trajectory can differ slightly from an uninterrupted calculation.

### Save a cooling plate after one second

Use a writable project folder. This script creates `cooling-demo-guide.mpstate` only if the file is absent. To run it again in the same directory choose a fresh filename. Loading a checkpoint reads its data. The solve starts when you call `mpresume`.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Cool down"),"plate",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,
    initial=310,capacity=1,source="300-T"));
record first=mpsolve(mpstudy(m,"T",options(type="transient",
    method="bdf",end_time=1,rtol=1e-8,atol=1e-8)));
string filename="cooling-demo-guide.mpstate";
if (!fs.exists(fs.path(filename))) {
    mpsave(first,filename);
    record saved=mpload(filename);
    record later=mpresume(saved,options(end_time=2,output_times=[1.5,2]));
    display("Checkpoint and end time (s)",saved.time,later.time);
    assert(abs(mpaverage(later)-300-10*exp(-2))<0.001);
}
```

### Check the restart

The saved time is 1 s. Give `end_time` as an absolute time, here 2 s. Supply new output times in the continuation interval. The stored model and current parameters include the effects of earlier events. A switch already applied at the restart time is not run again.

Checkpoints are versioned and limited to 64 MiB. Keep the original script and input data. A checksum detects accidental file damage. Use a trusted checkpoint and reserve `options(overwrite=true)` for an intentional replacement.

## Check spatial convergence

A small nonlinear residual tells you that the discrete equations were solved. To find out whether the mesh resolves the physics, repeat the calculation on finer grids. Watch both a quantity of interest, such as a heat rate, and the distribution of each field. A prescribed peak temperature can remain unchanged while the interior is still poorly resolved.

### Compare against a known mean

The plate below is one metre wide, with unit conductivity, a uniform heat source of 12 W/m³ and insulated horizontal edges. Both vertical edges are at 300 K. The exact temperature in kelvin is $T(x)=300+6x(1-x)$ for $x$ in metres. Its mean is 301 K. Use that independent value to check whether the successive differences give a useful picture of accuracy.

```p
record mesh=cadmesh(cadrectangle(0,0,1,1),0.3);
record m=mpcomponent(mpmodel("Mean temperature"),"plate",mesh);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300,source=12));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T",options(type="domains"));

% Use the same study snapshot for two independent runs.
record uniform=mpconvergence(study,options(min_levels=3,levels=3,
    field="T",quantity="mean",spatial_rtol=1e-6,field_rtol=1e-6));
record local=mpsolve(study,options(spatial_adaptive=true,max_refinements=2,
    quantity="mean",indicator="jump",mark_fraction=0.5,spatial_rtol=1e-6));
display("Uniform",uniform.spatial_history,uniform.spatial_status);
display("Local",local.spatial_history,local.spatial_status);
display("Errors in the mean (K)",abs(mpaverage(uniform)-301),abs(mpaverage(local)-301));
assert(uniform.spatial_levels==3 && abs(mpaverage(uniform)-301)<0.02);
figure(1);
clf();
subplot(1,2,1);
mpplot(uniform,options(quantity="convergence"));
xlabel("Triangles");
ylabel("Mean temperature (K)");
subplot(1,2,2);
mpplot(local,options(quantity="spatial_error"));
axis("equal");
title("Local flux jump indicator");
```

On the tested grid, 40, 160 and 640 triangles gave means of 300.95253, 300.98791 and 300.99696 K. The observed order was 1.97. The final change of 0.00905 K is larger than the requested relative tolerance times 301 K, so `level_limit` is the expected result. The final error against the exact mean is about 0.00304 K. These three numbers describe different things.

### Choose what to refine

| Setting | Interpretation |
| --- | --- |
| `refinement` | `mpconvergence(study)` refines uniformly. For local marking use `refinement="adaptive"` or `mpsolve(study,options(spatial_adaptive=true))`. Plain `mpsolve(study)` still performs a single solve. |
| `levels`, `min_levels` | The original mesh counts as level 1. Defaults are 3 and 2. Set both to 3 to require three complete solves if resources permit. Alternatively use `max_refinements` for the number of additional grids. At most 12 levels are allowed. |
| `field`, `coordinate`, `quantity` | Monitor the first field and coordinate 1 by default. Choose `maximum` (default), `minimum`, `mean`, `integral`, `source`, `joule_power` for heat, or `flux`. For flux also supply `boundary`, the name of a boundary or interface. Use SI units. |
| `spatial_atol`, `spatial_rtol` | Accept a change in the quantity up to the absolute tolerance plus the relative tolerance times the larger absolute value on the two grids. Defaults are zero and 0.001. Give a meaningful absolute tolerance when the answer is close to zero. |
| `field_atol`, `field_rtol` | Apply the same test to the RMS change of **each** field over its support. The scale is the larger RMS of the two solutions. The absolute tolerance defaults to zero and the relative tolerance defaults to `spatial_rtol`. Use relative tolerances for fields of different units. |
| `indicator` | `residual` uses cell size, measure and the source in the cell. `jump` detects discrepancies in the normal flux between neighbours. `recovery` compares each element gradient with a nodal average formed separately for each tag. `combined` averages the normalised contributions of the nonzero families. |
| `indicator_fields`, `mark_fraction` | By default all study fields influence marking. Use a comma-separated list such as `"T,V"` to restrict marking. Cells are ranked by decreasing score until the chosen share of the total is reached. The default share is 0.5. Zero total triggers a uniform comparison. |
| `max_elements`, `max_dofs`, `max_work`, `max_bytes` | Default limits are 100,000 cells, 100,000 vertices and real degrees of freedom, 1,000,000 degrees of freedom summed over solves and 512 MiB of estimated working storage. Conforming neighbours may also need subdivision. |

For linear elements this comparison interpolates the old P1 solution onto the new grid. It integrates the squared difference exactly on each straight simplex. For a quaternion or other multicoordinate field it sums the squares of the real coordinates before computing the RMS. Transfer preserves each parent integral to roundoff and keeps the two traces of a resistive joint separate.

### Read the result

- First check `spatial_converged`. Only `tolerance_reached` means that the quantity and all fields met their targets. `level_limit`, `element_limit`, `dof_limit`, `work_limit` and `memory_limit` return the last completed grid. If even the original solve is impossible, Studio reports an error. `converged` refers to the underlying solver.
- `spatial_history` contains the level, cell count, real DOFs, monitored value, absolute change, relative change, largest relative field change, observed order and number of marked cells before conformity adjustments. The first row has no previous solution. Only read column 8 when `rate_valid` is 1. It compares two successive changes on uniformly halved grids.
- `field_rms` and `field_changes` give absolute and relative RMS differences per field, in study order. `mesh` contains the complete final mesh in the original geometry units. Use `mpresult` to inspect a particular field on its own support in SI units.
- `residual_indicators`, `jump_indicators` and `recovery_indicators` give element values for the monitored coordinate. `indicators` is dimensionless. The `spatial_error` plot averages it at nodes for display. `marking_scores` covers the full volume mesh. Shared interface contributions are split between the neighbouring cells.

**Interpretation matters.** These indicators guide refinement. The source term omits transient storage and boundary loads. The result gives no certified error bound. On a straight grid, subdivision retains the original straight-sided geometry, so a curved wall may also require a finer CAD mesh. For transient studies each grid replays the whole interval from the original data and events. Only final spatial fields are compared. Check time accuracy independently, especially when a peak occurs before the last saved frame. A restart uses the final grid with fresh integration history.

## Separate field accuracy from geometry accuracy

A quadratic field (P2) can bend within a cell. On a straight triangle it has six independent values when all edges are quadratic. A tetrahedron has ten. A linear field (P1) uses the three or four corner values only. Refining the grid is one way to see a curved temperature profile. Increasing the polynomial degree is another.

### Test a plate with an exact solution

Keep both vertical edges at 300 K and insulate the horizontal edges. A uniform source of 12 W/m³ and conductivity of 1 W/(m K) give `T(x) = 300 + 6x(1 − x)` on the unit square. The centre reaches 301.5 K, the mean is 301 K and each vertical edge carries 6 W out of the unit-thickness plate.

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
record sol=mpsolve(mpstudy(m,"T",options(order=2,quadrature=6)));
matrix centre=mpprobe(sol,[0.5,0.5]);
assert(abs(centre(1)-301.5)<1e-7 && abs(mpaverage(sol)-301)<1e-7);
assert(abs(mpflux(sol,"left")-6)<1e-6 && abs(mpflux(sol,"right")-6)<1e-6);
display("Temperature at the centre",centre,"Real unknowns",sol.dofs);
mpplot(sol);
```

The default assembly rule on this path integrates reference polynomials through degree 5 on straight elements and 7 on curved ones. Set `quadrature` from 4 to 12 to check sensitivity to integration error. Capacity uses a consistent mass matrix, which couples neighbouring basis functions. With nonlinear material laws or curved maps, increasing the quadrature degree can change the result. A repeat at higher degree helps distinguish integration error from spatial error.

### Fit a curved boundary

Use `cadmesh(caddisk(0,0,1),0.2,options(geometry_order=2))` to put control points on curved edges. Check `mesh.measure` against the target area and inspect the boundary with `cadplot`. The geometry order is independent of the field order. A fine field on a polygon can still have a substantial error in total current because the electrode area is wrong. The [cylinder project](../examples/multiphysics/mesh-refinement/curved-cylinder/README.md) checks both current and cross-sectional area.

If Studio rejects a folded map, decrease the target element size near the tightest bend and regenerate the CAD mesh. Subsequent solution refinement subdivides the existing curved geometry. Regenerate from CAD when testing geometric convergence.

### Read a field on its own support

Use `orders=[2,1]` in a two-field study to give the first field quadratic functions and the second linear functions. All real coordinates of one field share a degree. Adjacent cells of different degrees share a linear trace. Read `element_orders` for the local degrees and `field_orders` for the maximum in each field. The time integrator reports its orders separately in `orders`.

`points` and `values` include independent edge nodes. `cells` lists corners. Use `mpprobe` to compare fields at common physical positions, and `mpintegrate` to compare totals. Two fields can have different row counts on the same mesh. For scalar volume fields `face_flux` gives integrated outward flux through the facet opposite each local vertex. `mpflux` sums the requested traces. `flux` remains a cell average. Check the global balance separately.

## Refine during a transient

When a reaction spreads across a domain, the region needing resolution can change over time. Choose interior checkpoints with `adapt_times`. At each stop the solver marks cells from the current fields, refines the mesh, transfers saved states and continues with fresh integration history. It carries the current parameter values forward. A switch at a checkpoint acts once.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.31);
record m=mpcomponent(mpmodel("Conversion"),"reactor",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"liquid","body");
m=mpphysics(m,"chemical_reaction","A",options(diffusivity=0.1,initial="1+0.5*cos(pi*x)"));
m=mpphysics(m,"chemical_reaction","B",options(diffusivity=0.1,initial=0));
m=mpreaction(m,"A,B",[-1,1],"A","mol/(m^3*s)");
record study=mpstudy(m,"A,B",options(type="transient",method="bdf",orders=[2,1],
    end_time=1,adapt_times=[0.25,0.5],adapt_fraction=0.5,output_times=linspace(0,1,21)));
record a=mpsolve(study);
record b=mpresult(a,"B");
matrix total=a.stored+b.stored;
assert(norm(total-total(1))<1e-6);
display("Mesh changes",a.adapt_history,"Final amount",total(end));
```

Each row of `adapt_history` gives time, cell counts before and after, real DOFs before and after, and the number marked before conformity repairs. `adapt_fraction` is the requested share of the marking score. It defaults to 0.5. Use up to 12 increasing interior times. The saved samples include those times, and the final mesh represents every frame. A checkpoint retains that mesh and the polynomial orders. The stop list is consumed. This mode supports local subdivision on a fixed physical domain. It does not coarsen cells or move boundaries. Use a separate `mpconvergence` run for a whole-interval comparison.

## Choose between smaller elements and higher order

In `mpconvergence` use `refinement="hp"` to let the solver subdivide a marked cell (h) or promote a neighbourhood from P1 to P2 (p). A large flux mismatch relative to the local load favours subdivision. The solver also splits cells that already use quadratic functions. Inspect `hp_history` for the level, monitored linear and quadratic element counts, requested splits, promotions and estimated change in the target.

For a stationary mean or integral add `indicator="goal"`. Studio transfers the solution to a richer space and solves a transposed linear system to estimate how much the residual affects the requested output. Column 6 of `hp_history` is a **signed correction**. Add it to the current value to estimate the enriched result. The nonnegative `goal_indicators` rank the volume cells. Large contributions can cancel in the signed sum. Check `spatial_status` before using a correction. A work limit can stop the enriched solve.

The [convergence project](../examples/multiphysics/mesh-refinement/quadratic-convergence/README.md) compares this estimate with a known mean. The estimate is first order in the residual. It gives no certified error bound. Transient outputs and extrema require other indicators. Extrema are measured at the field nodes.

## Test a solid in tension

A solid displacement field gives the movement of every material point from its reference position. A **traction** is the force per unit area applied at a surface. A **reaction** is the force needed to enforce a prescribed movement. Checking both is a useful way to catch a unit error or a misplaced support.

This strip measures 100 by 20 mm and is 2 mm thick. Its broad faces are free, so choose **plane stress**. A roller on the left blocks horizontal motion and one at the base blocks vertical motion. The strip can still contract as it stretches. The selection boxes use millimetres. The probe uses reference coordinates in metres.

```p
record mesh=cadmesh(cadrectangle(0,0,100,20),6);
record m=mpcomponent(mpmodel("Tension test"),"strip",mesh,
    options(length_unit="mm",thickness=2,thickness_unit="mm"));
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,20,0]));
m=mpselect(m,"right","boundary",options(box=[100,0,0,100,20,0]));
m=mpselect(m,"base","boundary",options(box=[0,0,0,100,0,0]));
m=mpmaterial(m,"sheet","body",options(young_modulus=2e9,poisson_ratio=0.25));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","left","roller",options(axis="x"));
m=mpboundary(m,"u","base","roller",options(axis="y"));
m=mpboundary(m,"u","right","traction",options(value=[2,0],unit="MPa"));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
matrix tip=mpprobe(sol,[0.100,0.010]);
matrix support=mpforce(sol,"left");
assert(abs(tip(1)-1e-4)<1e-9 && abs(tip(2)+2.5e-6)<1e-9);
assert(abs(support(1)+80)<1e-5 && abs(sol.strain_energy-0.004)<1e-8);
figure(1);
clf();
mpplot(sol,options(quantity="displacement_x",deformation_scale=100,show_original=true));
axis("equal");
title("Axial displacement (m), shape at 100x");
```

The loaded area is 40 mm². At 2 MPa the applied force is 80 N, and the left support supplies −80 N. The axial strain equals traction divided by Young's modulus, or 0.001. It gives a 0.1 mm extension and a stored energy of ½ × 80 N × 0.0001 m = 0.004 J. Changing `deformation_scale` changes only the drawing. The colours and the probe retain their physical values.

### Choose supports and a strain model

| Physical situation | Studio setting |
| --- | --- |
| Thin sheet with free faces | `mode="plane_stress"` solves for the thickness response locally. The out-of-plane strain can be nonzero. |
| Cross-section of a long body restrained along its length | `mode="plane_strain"` sets the out-of-plane displacement and its derivatives to zero. The out-of-plane stress can be nonzero. |
| Solid volume including all three displacements | Use tetrahedra and `mode="3d"`. |
| Bonded materials | Fragment the geometry, name each region and call `mpmaterial` once per region. The displacement is continuous through each bond. Use the same strain convention throughout. |

Use `"fixed"` to clamp every displacement component and `"displacement"` to prescribe a vector or a scalar on the chosen `axis`. A `"roller"` with an axis sets that component to zero. Without an axis, a roller constrains the normal to a planar face or straight edge. Restrain every rigid translation and rotation of each disconnected piece. A load cannot take the place of a support.

Specify `"traction"` as a vector and `"pressure"` as a scalar. A positive pressure on a cavity wall pushes the surrounding material away from the cavity. The applied traction and pressure use the reference surface, even when the solid moves. An unspecified face is free of applied traction. Set `body_force` in N/m³ or `gravity` in m/s² on `mpphysics`. For gravity supply a positive `density` in kg/m³ on each material.

### Select a material law

Set `material_model` on `mpphysics` for a default or on `mpmaterial` for a particular region. Enter elastic moduli in Pa. For an isotropic material use `young_modulus` with `poisson_ratio`, or `shear_modulus` with `bulk_modulus`. The default `linear_elastic` describes small strains and rotations. For a material with preferred directions align its axes with the coordinate axes.

| Law | Inputs and interpretation |
| --- | --- |
| `orthotropic` | Small strain. Set `constants=[E1,E2,E3,nu12,nu23,nu13,G12,G23,G13]`. For example, nu12 is the contraction in direction 2 per axial strain in direction 1 during uniaxial stress in direction 1. |
| `anisotropic` | Small strain. Give a symmetric positive definite 6 by 6 stiffness in `constants`. Use the order xx, yy, zz, xy, yz, xz and engineering shear strains. |
| `saint_venant_kirchhoff` | Uses Green–Lagrange strain with a quadratic energy. Check material stability before using large compressions. |
| `neo_hookean` | Uses an isochoric shear energy and a quadratic penalty for volume change. |
| `mooney_rivlin` | Two coefficients in Pa, `constants=[C10,C01]`. Initial shear modulus is 2(C10 + C01). |
| `yeoh` | Three coefficients in Pa, `constants=[C10,C20,C30]`. Initial shear modulus is 2C10. |
| `ogden` | Pairs in `constants=[mu1,alpha1,mu2,alpha2]` give moduli in Pa and nonzero dimensionless powers. Initial shear modulus is the sum of the moduli. |

For the last three laws, supplying `constants` and `bulk_modulus` suffices. A separately specified shear modulus must agree with the constants. With a Poisson ratio near 0.5, displacement elements alone can appear too stiff. Try `formulation="mixed"` with `order=2`. The solver uses quadratic displacement and linear pressure. Exactly 0.5 imposes an incompressibility constraint. Use plane strain or 3D with the isotropic linear, neo-Hookean, Mooney–Rivlin, Yeoh or Ogden law. See the [comparison of bending formulations](../examples/multiphysics/solid-mechanics/nearly-incompressible-solid/README.md).

## Verify a strain energy

A hyperelastic material stores energy as a function of deformation. Studio differentiates that energy for the stress and differentiates again for the Newton tangent. Here two side rollers prevent lateral expansion while the top of a one-metre square moves down 0.1 m. The out-of-plane stretch stays one. The built-in law and the formula should give the same force.

```p
record mesh=cadmesh(cadrectangle(0,0,1,1),0.35);
record m=mpcomponent(mpmodel("Confined block"),"block",mesh);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpselect(m,"bottom","boundary",options(box=[0,0,0,1,0,0]));
m=mpselect(m,"top","boundary",options(box=[0,1,0,1,1,0]));
m=mpmaterial(m,"rubber","body",options(shear_modulus=5e5,bulk_modulus=1e6));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_strain",material_model="neo_hookean"));
m=mpboundary(m,"u","left","roller",options(axis="x"));
m=mpboundary(m,"u","right","roller",options(axis="x"));
m=mpboundary(m,"u","bottom","roller",options(axis="y"));
m=mpboundary(m,"u","top","displacement",options(axis="y",value=-0.1,unit="m"));
record built=mpsolve(mpstudy(m,"u",options(load_steps=5)));
record user=mpenergy(m,"u","mu/2*(I1bar-3)+K/2*(J-1)^2");
record other=mpsolve(mpstudy(user,"u",options(load_steps=5)));
matrix f1=mpforce(built,"top");
matrix f2=mpforce(other,"top");
real s=0.9;
real exact=5e5*s^(-2/3)*(s-(s^2+2)/(3*s))+1e6*(s-1);
assert(abs(f1(2)/exact-1)<1e-5 && abs(f2(2)/exact-1)<1e-5);
display("Reaction in N",f1(2),f2(2),exact);
```

The elastic deformation gradient has diagonal entries 1, s, 1. Its volume ratio is s. The first invariant of its right Cauchy–Green tensor is 2 + s², so the isochoric invariant is $(2+s^2)s^{-2/3}$. Differentiating the energy with respect to s gives the nominal stress used in `exact`. The initial area is 1 m². The negative sign indicates the imposed compression.

In `mpenergy`, use `I1`, `I2`, `J`, `I1bar`, `I2bar` and material parameters `mu`, `K`, `lambda`. The formula supplies the **entire** energy density in J/m³, including its volumetric part. A material with its own explicit `material_model` retains that choice. Set it to `"custom"` to use the formula. Check the reference stress, small-strain response and stability over the required stretch range. Successful differentiation alone cannot establish a physically suitable material law.

The five load increments here describe a sequence of static equilibria. They have no duration. If Newton iteration fails, first check constraints, geometry and material parameters. Try smaller load increments by increasing `load_steps`. An inverted finite-strain element, an invalid energy domain or an incompatible imposed volume can prevent convergence. The solver uses a fixed reference mesh and bonded interfaces. Contact, sliding, plasticity and inertial dynamics require different models.

## Drive a solid with a scalar field

Solve the temperature or concentration on the same component. Studio samples the driving field at the solid integration points and computes the local stress-free extension. For a one-metre cube at 320 K relative to 300 K, the linear extension is 0.0004 in every direction. The rollers allow free expansion about the origin, so the centre should move 0.2 mm along each axis.

```p
record mesh=cadmesh(cadbox(0,0,0,1,1,1),0.35);
record m=mpcomponent(mpmodel("Heated cube"),"cube",mesh);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"front","boundary",options(box=[0,0,0,1,0,1]));
m=mpselect(m,"bottom","boundary",options(box=[0,0,0,1,1,0]));
m=mpmaterial(m,"alloy","body",options(young_modulus=2e9,poisson_ratio=0.25));
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"T","left","fixed",options(value=320,unit="K"));
m=mpphysics(m,"solid_mechanics","u",options(mode="3d"));
m=mpboundary(m,"u","left","roller",options(axis="x"));
m=mpboundary(m,"u","front","roller",options(axis="y"));
m=mpboundary(m,"u","bottom","roller",options(axis="z"));
m=mpcoupling(m,"thermal_expansion","T","u",options(alpha=2e-5,reference_temperature=300));
record sol=mpsolve(mpstudy(m,"T,u",options(order=1)));
record heat=mpresult(sol,"T");
matrix centre=mpprobe(sol,[0.5,0.5,0.5]);
assert(norm(centre-[2e-4,2e-4,2e-4])<1e-8);
assert(norm(heat.values-320)<1e-5);
figure(1);
clf();
mpslice(sol,options(plane="xy",position=0.5,quantity="displacement",vectors="displacement"));
axis("equal");
title("Displacement (m) at z = 0.5 m");
```

The heat problem is solved first. The displacement does not change conductivity, geometry or the driving field. To reuse a computed temperature, supply `solution=heat` in the coupling options and solve for `"u"` alone. For a composite give `alpha` in 1/K as a vector in material declaration order. The [bonded strip](../examples/multiphysics/solid-mechanics/bimetallic-strip/README.md) shows how different extensions produce bending.

For swelling use `mpcoupling(m,"chemical_swelling","c","u",options(beta=0.003,reference_concentration=2))`. Supply concentrations in mol/m³ and `beta` in m³/mol. Uniform `free_strain` on a material and the thermal and chemical contributions add. In finite strain their sum plus one must be positive.

## Read stresses and check equilibrium

- **Nodes.** `sol.values` gives displacement components in metres at `sol.points`. `sol.displacement` gives their magnitude. Use `mpprobe` for interpolated components at reference positions. Include quadratic edge nodes when reading the full field.
- **Cells.** Rows of `sol.stress` and `sol.strain` follow `sol.cells`. The six columns are xx, yy, zz, xy, yz, xz. The output shear strains are tensor components. Multiply them by two to form engineering shear strains. For finite strain, read Cauchy stress, Green–Lagrange strain and `sol.volume_ratio`. The trace `volumetric_strain` alone does not give the finite volume change.
- **Pressure and principal values.** `hydrostatic_pressure` is positive in compression. The mixed unknown `pressure` lives on the corner nodes. Principal stresses are ordered from largest to smallest. Principal directions may change sign or be indeterminate at equal stresses. The solver derives invariants from cell-averaged tensors. Refine locally before interpreting a high stress near a hole or a sharp corner.
- **Force.** Compare `sol.reaction_force+sol.applied_force` with zero. For a specific support use `mpforce(sol,"left")`. It sums the reactions of selected nodes. Summing two selections that share nodes can count the same reaction twice.
- **Views.** Choose `quantity="von_mises"`, `"stress_xy"`, `"strain_xx"`, `"principal_stress_1"` or `"strain_energy_density"` in `mpplot`. Use `vectors="displacement"` or a principal stress direction. For a 3D cut use `mpslice` with `plane` and `position` in reference metres. To retain part of the volume in a 3D view use `mpplot` with `clip="below"` or `"above"` and the same plane and position.

## Solve incompressible flow

A fluid study takes a single fixed component of 2D triangles or 3D tetrahedra. Its velocity is a vector field in m/s and its pressure is a scalar in Pa. Both are solved together. Choose `creeping_flow` for a viscous balance with no convective inertia. Choose `laminar_flow` to include transport of momentum. In each case test the choice against the expected speed, geometry and material properties. A large Reynolds number or a strongly disturbed wake may need physics beyond these single-phase, incompressible models.

### Recover a pressure difference

A channel two metres long has unit height and thickness. Prescribe the same parabolic velocity at its ends and leave the long sides as fixed walls. The viscosity is 1 Pa s. The velocity varies quadratically, so its second derivative gives a pressure gradient of −8 Pa/m.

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
real qin=mpflowrate(sol,"inlet");
real qout=mpflowrate(sol,"outlet");
assert(abs(qout-2/3)<1e-7 && abs(qin+qout)<1e-8);
display("Signed inlet and outlet rates (m^3/s)",qin,qout);
```

This study can recover the shape of the velocity profile on a coarse mesh because the Taylor–Hood element uses quadratic velocity and linear pressure. Curved walls and more general flows require convergence checks. `sol.values` has one row per velocity node. `sol.pressure` is a separate array on corner nodes. Probe both fields at the same physical positions to compare them. A closed velocity boundary leaves the pressure constant free. A zero-mean datum resolves that ambiguity. Pressure *differences* carry physical meaning independently of that choice.

### Assign boundaries

Name faces before using `mpboundary`. Selection boxes use input mesh units. Coordinates in expressions and in `mpprobe` use metres. Supply a velocity vector with `options(value=[1,0])` or a formula per component with `options(x="4*y*(1-y)",y="0")`. Use `x`, `y`, `z` for physical coordinates and `t` in seconds. A 3D velocity needs a third component.

| Type | Effect | Practical check |
| --- | --- | --- |
| `no_slip` | Fix all components at zero. This is the default on uncovered fluid faces. | Check corners shared with a moving inlet or lid. |
| `velocity` | Fix all components including tangential motion. | With all velocities prescribed the net outward flow must vanish. |
| `flow_rate` | Supply an inward volume flow in m³/s with `options(value=0.1)`. | On this flat inlet expect `mpflowrate` to report −0.1 m³/s since it measures outward flow. |
| `slip` | Constrain normal velocity and allow tangential motion. | Use a planar symmetry cut. |
| `pressure` | Apply a normal compressive traction of magnitude `value` in Pa with zero tangential traction. | Probe away from the open end before comparing a developed profile. |
| `normal_pressure` | Apply pressure and suppress tangential velocity. | Use a straight cut perpendicular to the developed flow. |
| `traction` | Set the stress vector on the outward normal in Pa. | Compare sign with the opposite force exerted on the wall. |
| `periodic` | Identify the velocity and pressure nodes on translated matching faces. | Specify `paired` on one face only. Node coordinates, edge nodes and connectivity must correspond. |

`mpflowrate(sol,"outlet")` integrates the outward normal velocity over a selection. A negative rate means net inflow. Rates on a planar mesh include the component thickness. `mpforce(sol,"wall")` gives the integrated force of the fluid on the wall in newtons. The absolute pressure reference matters on open patches. For example, adding a constant pressure changes the normal load on a strip.

### Choose viscosity and solver settings

Put `density` in kg/m³ and `dynamic_viscosity` in Pa s in the fluid material. For the nominally Newtonian case this coefficient can also be a positive function of position or time. A volume force density goes in `body_force` in N/m³. To check a shear-dependent constitutive law, drive a plate at a known speed.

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

This simple shear has rate 1 s⁻¹. The high-shear and zero-shear viscosities are 0.2 and 2 Pa s respectively. The plate area is 2 m². Compare the negative horizontal reaction with the viscosity calculated from the shear rate.

| `rheology` | Parameters |
| --- | --- |
| `newtonian` | Use the given dynamic viscosity. |
| `power_law` | Use `dynamic_viscosity` as the numerical consistency in SI, a positive `index` and a positive `regularization` in s⁻¹. |
| `carreau` | Supply zero-shear `dynamic_viscosity`, `infinite_viscosity`, `time_constant` in seconds and a positive `index`. |
| `bingham` | Give plastic viscosity, `yield_stress` in Pa and `regularization` in s⁻¹. |

For a steady nonlinear problem start with `method="newton"`. Compare `method="picard"` when a lagged iteration is useful. For laminar flow `continuation` ramps the convective term over the requested number of stages. This is a solution strategy without a physical time scale. Inspect residuals and compare the output across meshes. `solver` can select `auto`, `direct` or `gmres`. `grad_div` is a nonnegative penalty coefficient in Pa s for velocity divergence. A stronger penalty changes the discrete problem, so test sensitivity to it.

### Follow a wake in time

A fluid study stores up to 120 output times in `times` and can take smaller internal steps. The first frame includes prescribed velocities and the declared initial data. Use a compatible start or ramp up the inlet to avoid an impulsive change. The following example checks the outlet rate at the second saved time.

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

`scheme="bdf2"` starts at first order. `step` bounds the internal interval. If a load changes at known times, give increasing interior `events` so the solver lands at those times and restarts its history. Enable `adaptive=true` and choose `relative_tolerance` and `absolute_tolerance` for a step comparison on velocity and transported coordinates. Pressure is algebraic. A small time-step indicator alone cannot establish spatial convergence or the accuracy of pressure extrema.

For a piecewise change in drive, add `switch_times=[0.1],factors=[1,2]` to the options of a `velocity`, `traction`, `pressure` or `normal_pressure` boundary. This preserves the drive through 0.1 s and doubles it immediately afterwards. For multiple changes give strictly increasing switch times and one multiplier per interval. The solver lands on every interior switch automatically. A saved frame at a switch uses the left limit. When prescribing both end velocities in the channel example, change both together to preserve net flow.

A transient fluid study can continue from a checkpoint. After the 0.4 s channel run, write `mpsave(sol,"flow.chk")`, then use `record saved=mpload("flow.chk");` and `record continued=mpresume(saved,options(times=[0.4,0.5,0.6]));`. The first requested time must equal the checkpoint time. Use `end_time` instead of `times` if only the interval endpoints are needed. Specify new events for the continuation. BDF2 restarts at first order, so a resumed answer can differ from an uninterrupted run.

For a fixed snapshot, `mpstreamline(sol,seeds,options(step=0.01,max_steps=200))` follows the instantaneous direction with a spatial step in metres. Each seed row supplies the coordinates of one point. For a moving particle, use `mppathline` on the entire history with a time step in seconds. Check the saved-frame spacing because trajectories between snapshots depend on interpolated velocities. For either trace command, `offsets` has one more entry than the number of seeds. Trace `n` begins at row `offsets(n)` and ends at row `offsets(n+1)-1` of `points`, `speed` and `times`. A particle leaving the mesh can stop before the final output time.

For visualisation, use `mpplot` with `quantity="speed"`, `"velocity_x"`, `"pressure"` or `"vorticity"`. Set `vectors="velocity"` for arrows. To overlay streamlines give `seeds` and `streamline_step`. For a 3D speed map on tubes, give a positive `tube_radius`. For a section through the [circular pipe](../examples/multiphysics/fluid-flow/circular-pipe-flow/README.md) use `mpslice(sol,options(plane="xy",position=0.5,quantity="velocity_z",planar=true))`. Omit `planar` for a 3D view. Draw streamlines separately from sections and clipped views.

To inspect local mass conservation compare `divergence_l2`, `divergence_max` and `mpplot(sol,options(quantity="divergence"))` across meshes alongside the total boundary flux. The mixed formulation enforces incompressibility in the pressure test space. A small total flux imbalance need not bound pointwise divergence. The `wall_shear` plot shows an area-weighted mean of magnitudes at boundary nodes, extending them with zeros in the interior for display. Use the facet rows of `sol.wall_shear` for vectors.

## Couple a fluid to heat, species and solids

Specify velocity boundaries independently of thermal and species boundaries. Add a scalar physics declaration, attach `fluid_transport` and list the fluid first in `mpstudy`. Read the scalar with `mpresult`. The velocity is quadratic, while the transported coordinates have linear nodal fields.

### Check surface uptake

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

An `inlet` condition prescribes the incoming advected value. An `outlet` condition allows advective discharge with no imposed diffusive contribution. A `fixed` condition pins the nodal value. For a `robin` wall the signed transfer is the coefficient times the local field minus the external value, with the subtraction inside the product. Positive transfer removes tracer. The volume can also receive a source or lose material by decay. At a transient output include the storage rate in the balance.

Supply a species diffusivity in m²/s. For heat, use thermal conductivity in W/(m K), volumetric heat capacity in J/(m³ K) and temperature in K. The [microchannel](../examples/multiphysics/fluid-flow/heated-microchannel/README.md) uses a reservoir temperature and wall heat transfer coefficient in W/(m² K). A global conservation check and a local profile comparison answer different questions. Use both, particularly at high flow rates where an unresolved layer may still give a small balance residual.

### Transport algebra coordinates and charged species

A common velocity can carry several independent coordinates. For a quaternion use `m=mpphysics(m,"algebra_transport","q",options(algebra="H",width=4,diffusivity=0.1,initial=[1,0,0,0]));`. Set the inlet with `m=mpboundary(m,"q","inlet","inlet",options(value=[1,0,1,0]));`. Add the outlet, couple with `fluid_transport`, solve `"flow,q"` and read `mpresult(sol,"q")`. The four columns of `values` follow the declared order. The algebra label records the interpretation. Advection and diffusion act on each coordinate independently. Each entry in `balances` checks one coordinate. The limit is 16 real coordinates across all transported fields.

A species law can add a prescribed `drift` velocity in m/s or a `mobility` and a solved `potential` on the same mesh. To apply an electric force directly to the fluid use `m=mpcoupling(m,"electric_force","V","flow",options(solution=voltage,charge_density=1));`. Here `voltage` is a solution of field `V` in volts. The force per unit volume is minus the prescribed charge density in C/m³ times the potential gradient. This is one-way forcing. The transported species do not update the potential or the charge density.

### Let temperature drive motion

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

The buoyancy force is the negative product of reference density, thermal expansion coefficient, temperature departure and the gravity vector. With gravity down, a positive temperature departure drives the fluid up. This approximation is intended for small relative density changes. Choose `coupling="monolithic"` for a Newton solve with flow and temperature feedback assembled together. This mode requires Newton and a single continuation stage. Compare `coupling="segregated"` for alternating solves and check both velocity and temperature at common points.

### Transfer a load to a solid

Solve the fluid and name a physical wall. On a separate solid component define a matching surface and supports. Use `mpcoupling(s,"fluid_load","flow","u",options(solution=flow,from_boundary="wall",to_boundary="top"))` before creating the solid study. Match positions in physical space and use the same thickness for planar models. Compare the fluid force with the support reaction, accounting for all additional loads. Inspect the [elastic layer project](../examples/multiphysics/fluid-structure-interaction/flow-induced-cell-deformation/README.md) for a complete example.

The interface stays fixed during the flow solve. The solid displacement is a response to the calculated traction. If displacement significantly changes the passage, [solve the two-way problem](#let-fluid-traction-move-the-wall) with `mpfsi`.

## Move a boundary

A mesh is the numerical grid on which fields are represented. If you know the wall motion in advance, start with `mpmotion` to check it before adding a fluid or a transported field. Supply total displacement measured from the original position. Coordinates inside the expressions use metres even when a CAD model uses millimetres.

### Compress a chamber

The upper edge moves from 1 m to 0.75 m over one second. The lower edge stays fixed and the two sides shorten. With width 2 m and unit depth the final volume must equal 1.5 m³. This test checks the geometry alone. A sealed, incompressible fluid would require an outlet for this motion.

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

The minimum relative Jacobian compares each current element with its reference. A positive value is necessary for a valid mesh. `gcl_error` measures how closely the change in volume agrees with the swept boundary volume. It tests geometric conservation. A small geometric defect cannot establish accuracy of a flow solution.

Try `smoothing="elastic"` instead of Laplace smoothing for a strongly localised displacement. Prescribed motion and transport can request local refinement with `remesh_quality` and `max_remeshes`. [Deforming mesh](../examples/multiphysics/moving-meshes/deforming-mesh/README.md) shows where the mesh changes. Refinement can improve spatial resolution but cannot rescue an already folded element. Reduce the motion step or alter the geometry if Studio rejects a step.

### Conserve material on the surface and in the volume

Stretch a square while a dissolved tracer binds reversibly to the boundary. Dilution changes concentration. The test adds the amount in the expanding bulk to the amount on the changing surface. Without an external source or decay their sum should stay constant.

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

Use `relative_velocity` for motion of a tracer relative to the moving grid. For a material surface specify `surface_relative_velocity` separately. Use `surface` and `location="interface"` for a named interior interface. With several algebra coordinates, check the balance of **each signed coordinate**. The norm of their vector is not an additive inventory. [Moving quaternion field](../examples/multiphysics/algebra-valued-fields/algebra-valued-moving-domain/README.md) illustrates this distinction.

## Predict a vibration

To predict resonance, first find the natural frequencies of the unloaded structure, then apply a sinusoidal load at frequencies around the first mode. The model below is a taut square membrane with fixed edges. The transverse restoring force comes from tension. Plate bending would require a different structural model.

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

The first mode has a half wave across each side. A one-metre side, 8 N/m tension and 4 kg/m² mass per area give 1 Hz. The next two modes form a pair by symmetry. On a finite mesh their computed frequencies can differ slightly. Refine the grid and track the pair together. The forced response uses damping to keep the peak finite.

For a solid released from an initial displacement, choose `type="transient"`, supply `times` and examine the kinetic and strain energies. [Vibrating cantilever](../examples/multiphysics/solid-mechanics/vibrating-cantilever/README.md) follows their exchange. In [stress relaxation](../examples/multiphysics/solid-mechanics/viscoelastic-relaxation/README.md) the specimen is held still while part of its stored energy decays.

## Couple a fluid to a moving wall

Use the arbitrary Lagrangian–Eulerian (ALE) description when the computational grid moves through the fluid. The velocity relative to the grid transports momentum. The physical velocity transports a particle.

### Prescribe the wall trajectory

Translate a tank without changing its volume. The rightward displacement is 0.05 times the square of time, so the speed at 0.2 s must be 0.02 m/s.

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

The `moving_wall` condition matches the fluid velocity to the moving wall. The BDF2 scheme uses the preceding two states once it has enough history. Use [oscillating cylinder](../examples/multiphysics/moving-meshes/oscillating-cylinder/README.md) to see how a particle and a wall follow different trajectories.

### Let fluid traction move the wall

With two-way fluid–structure interaction (FSI), the pressure and viscous stress load the solid. The deformed solid changes the fluid geometry. Use `mpfsi` when that feedback matters. The fluid and solid need separate meshes with coincident interface geometry and opposing normals. The mesh nodes need not coincide. Match the thickness of planar models.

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

In this static test a pressure of 1 Pa acts on a layer with modulus 1000 Pa and thickness 1 m. At zero Poisson ratio the predicted displacement is 0.001 m. The solver interpolates displacements onto the fluid trace and applies the transpose map to the integrated loads. Check `force_error` and `work_error` to detect loss in this transfer. For transient interaction, give the solid a density, supply `times` and monitor `velocity_mismatch`. [Pulsatile duct](../examples/multiphysics/fluid-structure-interaction/pulsatile-elastic-tube/README.md) uses nonmatching tetrahedral meshes.

Start with `method="aitken"`. It adjusts relaxation from successive wall residuals. For small interfaces `method="newton"` differentiates the combined displacement residual numerically after solving the two subproblems. This condensed Newton solve is limited to 128 free interface coordinates. For larger interfaces `method="newton_krylov"` uses GMRES with directional differences of the condensed residual. All three methods keep fluid connectivity fixed. Check the minimum Jacobian throughout a run.

### Check the coupled solution under refinement

The [stationary beam project](../examples/multiphysics/fluid-structure-interaction/turek-hron-fsi1/README.md) reports displacement at the free end and force on the **combined cylinder and beam**. Run `mpfsibenchmark("FSI1",options(level=0,solver="direct"))`, then change the level to 1 and 2. The following values were measured with the Windows Release build. The last row comes from [Hron and Turek, Table 2](https://www.mathematik.tu-dortmund.de/papers/HronTurek2006a.pdf#page=17).

| Mesh | Tip x (mm) | Tip y (mm) | Drag (N) | Lift (N) |
| --- | ---: | ---: | ---: | ---: |
| 0 | 0.021640 | 0.832502 | 14.02549 | 0.772372 |
| 1 | 0.022314 | 0.832168 | 14.19395 | 0.768147 |
| 2 | 0.022488 | 0.827118 | 14.25792 | 0.765957 |
| Reference | 0.0227 | 0.8209 | 14.295 | 0.7638 |

All three meshes reached an interface displacement residual below 0.000000001 m. The coarsest horizontal tip displacement still differs from the reference by 4.67%. On level 2 the four relative differences are approximately 0.93%, 0.76%, 0.26% and 0.28%. This separates the effect of spatial resolution from the stopping criterion for the coupled solve.

[FSI2](../examples/multiphysics/fluid-structure-interaction/turek-hron-fsi2/README.md) accelerates the inflow over two seconds. Use the short script to inspect startup, or the [native host](../src/multiphysics/README.md#run-a-moving-study) to follow the full inlet ramp. Quantifying periodic response requires more cycles and separate time and space refinement.

## Inspect and resume a moving study

The following extension test stops halfway through the prescribed motion. The next segment starts at the accepted time and continues to a final volume of 1.2 m³.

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

Use `mpsave(s,"stretch.mpstate")` to save a full transient result and `mpload("stretch.mpstate")` to read it back. The first sample of the continuation repeats the final sample of the previous segment. When joining two traces keep just one copy of that time. Use the complete result as the restart input. Use `mpframe` to inspect an individual frame.

For a cut through a volume, set `plane` and `position` in metres. For a cutaway use `mpplot` with `clip="below"` or `clip="above"`. To create a movie, fix the axis and colour limits across frames. In [oscillating cylinder](../examples/multiphysics/moving-meshes/oscillating-cylinder/README.md) set `export_mp4=true` to export 17 speed frames with an available H.264 encoder.

## Write a weak equation

A weak equation describes the residual measured by a test function $v$. Studio constructs the test functions for each field. A call to `mpweak` adds the integral of $vR+\nabla v\cdot F$ to the selected equations. Use `value` for $R$ and `dx`, `dy`, `dz` for the components of $F$. For heat conduction the weak flux coefficient is $k\nabla T$. The physical heat flux has the opposite sign.

### Start with a plate

The following conductivity varies with temperature. The trial solution $T=300+10x$ gives $\nabla\cdot(k\nabla T)=1$. Setting the source term in the weak residual to +1 therefore gives a known linear solution. The prescribed values along the whole rim are part of this check.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record m=mpcomponent(mpmodel("Variable conductivity"),"plate",grid);
m=mpselect(m,"rim","boundary");
m=mpunknown(m,"temp",options(initial=300,unit="K"));
m=mplaw(m,"kappa",options(input="temp",formula="1+0.01*(T-300)",
    unit="W/(m*K)",expected_unit="W/(m*K)"));
m=mpweak(m,"temp",options(value=1,dx="kappa*temp_x",dy="kappa*temp_y"));
m=mpessential(m,"temp","rim","300+10*x");
record sol=mpweaksolve(m,options(check_tangent=true));
record audit=mpverify(sol,"300+10*x");
display(audit.report);
assert(audit.l2_error<1e-6 && sol.tangent_error<1e-7);
```

Use straight triangles or tetrahedra. The approximation is continuous and linear on each element. A region term uses the full gradient. For a boundary or interface term use the matching `location` and `selection`. There the assembler uses field traces and tangential gradients. Prescribed rows take precedence over integrated terms. A global row has a constant test function and a single unknown, useful for imposing a specified integral.

`mplaw` accepts a scalar or a symmetric positive definite tensor in row order. A 2D tensor named `k` supplies `k_11`, `k_12`, `k_21`, `k_22`. To use tabulated data specify increasing `temperatures`, corresponding `samples`, and a temperature field as `input`. Choose linear or shape-preserving cubic interpolation with `interpolation="pchip"`. Temperature outside the table raises an error by default. Constant extrapolation holds the endpoint and gives zero slope beyond it. Supply a coherent SI `expected_unit` when converting scaled data. General weak expressions still require a dimensional check by the modeller.

### Connect two meshes

Keep names unique across components. For overlapping layers with the same physical footprint use `mplink`. The next example has two unit volumes, unit heat capacities and no external sources. The equilibrated temperature should be 315 K. At a finite time the warmer layer is still warmer.

```p
record shape=cadrectangle(0,0,1,1);
record m=mpcomponent(mpmodel("Heat transfer"),"top",cadmesh(shape,0.25));
m=mpunknown(m,"hot",options(initial=340,unit="K"));
m=mpweak(m,"hot",options(value="hot_t"));
m=mpcomponent(m,"base",cadmesh(shape,0.17));
m=mpunknown(m,"cold",options(initial=290,unit="K"));
m=mpweak(m,"cold",options(value="cold_t"));
m=mplink(m,"hot","cold",options(rate=2));
record heat=mpweaksolve(m,options(times=linspace(0,1,11)));
record sink=mpresult(heat,"cold");
assert(norm(heat.integrals+sink.integrals-630)<1e-7);
display(heat.integral,sink.integral);
```

The transfer operator $P$ maps the source field to the target by integrating products of linear basis functions over their element intersections and dividing by target nodal measures. Identical supports with matching elements use the identity up to node permutation. For exchange the target gets the integrated load $kW(Pu-v)$ and the source gets its negative transpose transfer. A constant field transfers exactly. A general field can be smoothed by the projection. Use `source_boundary` and `target_boundary` for coincident boundary traces. Geometries with gaps require a different model.

`mode="one_way"` disables the return load. `mode="mean"` drives a target with the measure-weighted source mean and permits physically separated domains. For two-way mean feedback declare both directions. Interpret `link_defects` as rates left unbalanced by the requested link, before constraints. Check the actual total amount separately. For example, fixed temperature nodes can exchange energy with the exterior.

### Advance and resume a field

In a time study each suffix `_t` denotes the backward difference. Fields without a rate can impose algebraic equations on the new state. Supply consistent initial values, especially for differential–algebraic systems. The first output contains the initial state with the prescribed data applied. `adaptive=true` compares one full backward Euler step with two half steps. The accepted state comes from the two half steps. `times` sets the requested outputs.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.35);
record m=mpcomponent(mpmodel("Relaxation"),"plate",grid);
m=mpunknown(m,"u",options(initial="1+x"));
m=mpweak(m,"u",options(value="u_t+u"));
record sol=mpweaksolve(m,options(times=[0,0.1,0.2]));
record resumed=mpresume(sol,options(times=[0.2,0.3,0.4]));
record uninterrupted=mpweaksolve(m,options(times=[0,0.1,0.2,0.3,0.4]));
assert(norm(resumed.values-uninterrupted.values)<1e-9);
assert(abs(resumed.integral-1.5/(1.1^4))<1e-9);
record spatial=mpverify(resumed,"(1+x)/1.4641");
assert(spatial.l2_error<1e-9);
mpplot(resumed);
```

Use `mpsave` on the complete result and `mpload` before resuming from disk. The first time of a restart is the last saved time. The example uses fixed steps for a direct comparison. With adaptive steps, changing the output times can change the internal step sequence.

### Solve and check a coupled model

| Task | Choice | Evidence to inspect |
| --- | --- | --- |
| Solve closed, strongly coupled equations | `method="newton"` | Final residual and convergence history |
| Update separate fields successively | `method="segregated"` | All diagonal field blocks must be solvable |
| Apply the tangent without forming a Jacobian | `method="newton_krylov",preconditioner="none"` | GMRES iteration count |
| Precondition a Krylov solve | `"block"` or `"amg"` | These choices assemble data. Use multigrid for suitable symmetric diffusion operators |
| Use the optional PETSc backend | `method="petsc"` | Assembled GMRES with ILU, Jacobi or no preconditioner |
| Trace a sequence of equilibria | `continuation="load",parameters=[0,0.5,1]` | One solution column per parameter. The previous state starts the next solve |
| Check a computed state tangent | `check_tangent=true` | Two directional differences compared with assembled and directly applied derivatives |
| Estimate a final parameter derivative | `sensitivity="gain",increment=0.0001` | Two perturbed solves. Repeat with another increment to check stability |

The time and continuation grids are separate alternatives. A continuation grid can miss a turning point. For coupled algebra coordinates give `mpweakproduct` the result rows, left fields and right fields in basis order, followed by the algebra definition. For nested products introduce one field group per intermediate result to retain the chosen parentheses.

Use `mpverify` to compare a spatial field with a function of position and time. The L2 error integrates the squared difference by degree-six quadrature and takes its square root. A small maximum nodal error alone can hide errors between nodes. For several positive errors and corresponding spacings use `mporder` to estimate the slope in log space. The returned order characterises the tested sequence.

## Start with Model Builder

The **Modelling** tab in the ribbon and its classic menu open the same editor. A model tree organises the definitions, geometry, mesh, materials, equations, studies and results of a Studio script. Expand a body under **Geometry** to see its editable properties. The compact tree groups the operations created by the transformation handles under the body they affect. Named inputs and shared branches stay separate. The **Geometry** view updates automatically as you edit supported dimensions and shapes. Choose **Build Mesh** or **Solve** when you want a numerical calculation.

### Inspect an opening before solving

Open the [window project](../examples/multiphysics/model-builder/builder-window/project.pprj), select [builder-window.p](../examples/multiphysics/model-builder/builder-window/builder-window.p) and choose **Modelling → Open from Editor**. The model subtracts a rectangular cutter from a conducting plate. A 1 V potential difference drives current through the thickness.

| View | What to try | What to look for |
| --- | --- | --- |
| **Geometry** | Rotate the frame. Select `width`, change its expression from `1` to `1.5` and pause. Choose **Apply** to keep the edit. | The opening widens symmetrically. The outer dimensions stay fixed. |
| **Mesh** | Choose **Build Mesh**. Zoom in near a corner of the opening. | The tetrahedra end at the inner walls. The opening stays empty. |
| **Results** | Choose **Solve**. Probe the upper and lower faces of the remaining material. | The upper face is at 0 V and the lower face at 1 V. The vertical walls are insulated. |

Choose **Run Checks** and read **Study log**. The opening removes another 0.5 m² of conductor. The current density remains 4 A/m², so the outlet current falls from 20 A to 18 A. These numbers are also useful for checking that an edit has reached the solver.

To inspect the cut, select the cutter in the tree and enable **Through selected step**. The plate and cutter are now separate objects. Choose the cutter in the object list and select **Isolate** to see its dimensions. Turn off **Isolate** and **Through selected step** to see the finished frame. If an imported CAD file changes on disk, choose **Refresh** to reread it.

The geometry preview uses surface triangles for drawing. The solver mesh has its own element sizes and connectivity. Use **Geometry** to identify a body and its entry in the tree. Use **Mesh** to select tagged regions or boundaries for a calculation. Rebuild or solve after editing the model.

The preview can evaluate real dimension expressions and explicit point arrays used by CAD operations. It does not run the complete script. If a coordinate depends on a computed field or mesh, supply a real design parameter for the preview or use **Run File** for the full calculation.

### Edit a body in the compact tree

Start with **New model → Blank model** and choose **Add → Geometry → Torus**. A torus is a tube bent into a ring. Its major radius measures the distance from the ring centre to the centre of the tube, and its minor radius measures the tube itself.

Expand the torus under **Geometry**. Select a property, enter the values below and choose **Apply** before continuing. **Revert** abandons a pending edit.

| Property | What to enter | What changes |
| --- | --- | --- |
| **Dimensions** | Keep the major radius at `1` and the minor radius at `0.25`. | The ring has outer diameter 2 × (1 + 0.25) = 2.5 model units. Selecting the body itself also shows the original parameters and expressions. |
| **Rotation** | Set the axis to `(1, 0, 0)` and the angle to `90` degrees. | The ring turns from the XY plane into the XZ plane. In a planar sketch, rotation is restricted to Z. |
| **Scale** | Enter `1.5`. | The outer diameter reaches 3.75 model units. Both original radii stay editable. Scaling uses a positive uniform factor. |
| **Position** | Set X to `2`, leaving Y and Z at zero. | The centre of the torus moves to (2, 0, 0) in model units. |

**Position** shows the current coordinates of an object's reference point. For a primitive with numeric coordinates, this is its centre, base centre or lower corner. For example, a torus uses its centre and a box uses its lower corner. When the original point cannot be read directly, Studio tracks where the transformations send the origin, preserving coordinate expressions. The numeric **Rotation** and **Scale** settings specify the overall orientation and uniform factor about that reference point.

Enable **Show Transformation History** above the tree to inspect the individual steps in execution order. Compare the `cadrotate` angle with **Generated script**. The script uses radians, so a 90° rotation appears as about 1.5708. Clear the option to return to the compact tree. Switching views leaves the model, generated script, `.pmp` file and undo history unchanged.

A hand-written transform retains its arguments under **Dimensions**. The placement fields then describe further changes to its output. Shared inputs and separately named construction steps remain visible. Renaming a generated output in the history can split a group. Check later references after renaming.

### Move, rotate and scale a solid

Open **Modelling → Model Builder → New model** and select one of the three exercises below. Choose **Run Checks** once to see the starting values in **Study log**. In **Geometry**, select a body and choose the transformation. Drag a handle to change the body. Dragging the empty background rotates the camera.

| Exercise | Try this in Geometry | Check after the edit |
| --- | --- | --- |
| [Move and snap](../examples/multiphysics/model-builder/builder-move/builder-move.p) | Select `sample`, choose **Move** and set **Snap** to **Grid** with spacing 0.25 m. Drag the red X arrow from x = −1 m to x = 1 m. | The centre moves 2 m along a temperature gradient of 10 K/m. Its equilibrium temperature rises from 290 K to 310 K. |
| [Rotate a solid](../examples/multiphysics/model-builder/builder-rotate/builder-rotate.p) | Select `strip`, choose **Rotate** and set **Snap** to **15°**. Drag the blue Z ring through six steps in a single turn. | The projected length along X falls from 3 m to 1 m. The voltage span falls from 15 V to 5 V. |
| [Scale a solid](../examples/multiphysics/model-builder/builder-scale/builder-scale.p) | Select `pad`, choose **Scale** and set **Snap** to **0.1×**. Drag a square handle to a factor of 1.5. | The electrode area grows by a factor of 2.25 and thickness by 1.5. At 1 V the current rises from 4 A to 6 A. |

For a move, grab one axis to lock the other two coordinates, a plane handle to change two coordinates or the centre to move parallel to the screen. **Vertex**, **Edge** and **Surface** use another visible body as the target. For example, undo the sample move, choose **Vertex** and drag the X arrow towards a corner of the post at x = 1 m. Only X changes. Use **Off** for free adjustment. Vertex, edge and surface targets use the display tessellation. For exact alignment on a curved shape, use numeric coordinates or a formula in the settings.

Press **Esc** during a drag to cancel it. The mouse handles rotate and scale about the centre of the object's bounding box. For a box the mouse pivot differs from the lower corner used by the numeric settings. Parts of one partition move together about their shared pivot. To edit an operand before a Boolean operation, select its geometry step and enable **Through selected step**. Inspect **Generated script** to see the recorded change. The example scripts recompute their probes or boundary locations from the current geometry. In your own models, check any fixed selection boxes, prescribed positions and probes before rebuilding the mesh and solving again.

Use **Undo** and **Redo** to compare edits. Right-click a body in **Geometry** or its tree entry and choose **Delete**. Like **Remove**, this deletes the whole grouped object in the compact tree. To delete a single operation, enable **Show Transformation History** and select just that step. Review any downstream steps that need its output.

### Save and reopen a model

1. Choose **File → Save As** in Model Builder and give the model a `.pmp` file name. **File → Save** updates that file after further edits.
2. Leave **Include mesh and results** checked to keep the current numerical mesh and field data used by the viewer. Clear it before saving to keep a smaller file containing the model settings. Neither choice saves the Command Window workspace or the running solver.
3. Choose **File → Open** to return to the model. You can also choose **Modelling → Open Model** in the main Studio window. When the file contains a mesh or results, inspect them in their respective views. Otherwise choose **Build Mesh** or **Solve** to compute them.
4. Use **File → Revert to Saved** to discard edits made since the last save. Use **Send to Editor** to create a separate script that you can save as a `.p` file.

Keep referenced CAD files with the model, preserving their relative paths. After changing an external file, use **Refresh** in **Geometry**, rebuild the mesh and solve again so that the fields correspond to the new shape.

### Distinguish materials from fields

In the [two-part assembly](../examples/multiphysics/model-builder/builder-assembly/builder-assembly.p), click the lower and upper parts in **Geometry**. Their colours identify material assignments. In **Results**, the colour scale represents temperature in kelvin. The two blocks meet at a single temperature because the interface has perfect thermal contact. At the default conductivities, the temperature drops 40 K in the lower block and 20 K in the upper block. Set `k_cap` to `2`, apply the edit and solve again. The geometry stays the same, but each layer now accounts for 30 K of the drop.

To colour a body before meshing, assign a material to the entire region or use a selection box that contains the complete part. If a selection needs generated tags, covers only a portion of a body or overlaps another assignment, check the actual selection in **Mesh**. Geometry colours alone cannot verify a material assignment.

For a curved example, open the [sphere with a cooled cap](../examples/multiphysics/model-builder/builder-sphere/builder-sphere.p). Inspect the CAD surface, the mesh facets and a section of the solved temperature field. When checking the generated heat, use the volume of the tetrahedra that took part in the calculation.

### Change the load on a plate

Choose **Modelling → Model Builder → New model → Heated plate**. Select `hot`, set its expression to `380` and choose **Apply**. The plate is two metres wide. The right end remains at 300 K, and insulation at the other two edges leaves a one-dimensional temperature variation. At steady state the temperature falls by 40 K per metre. The centre temperature and the spatial mean should both be 340 K.

Choose **Solve**. Inspect the field, then select **Probe** and click near the centre. Choose **Run Checks** to include the midline calculation and assertions after the solver. The **Study log** contains the value at the exact midpoint. If an assertion refers to the original dimensions or loading, revise the reference calculation before interpreting that check. Undo or redo an edit to recover previous inputs. Rebuild or solve after changes.

### Make a new component

1. Choose **New model → Blank model**. Under **Add → Geometry**, make a rectangle or a box. Enter dimensions in the settings panel. A Boolean operation takes two previously defined operands. For a perforation, put the plate first and the cutter second. You can also select **Import geometry** for STEP, IGES or BREP geometry. Keep an imported file available and edit its path if you move the model.
2. Choose **Add → Mesh → Generate mesh**. Check the shape name and the maximum element size. Select **Build Mesh** to generate triangles or tetrahedra. Inspect **Element quality**. The mouse wheel zooms, the left button rotates a solid, another button pans and **Fit** restores the view.
3. Add a model and mesh component under **Component**. The component's length unit converts CAD coordinates to physical dimensions. Choose **Domain** or **Boundary** under **Pick** and click the mesh. **Use Selection** creates a named set, assigns a material or applies a condition. A tag can denote several elements. Edge and vertex picks produce bounding boxes. Check what the box contains before using it as a constraint.
4. **Refine near pick** replaces the local refinement box. Enter a target edge length smaller than the global size. Build again, inspect the elements and confirm the tags after any geometry changes. Use the mesh view for assignments and a solved view for probes.
5. Choose a material and add the physics. Use the displayed equation and unit hints to fill in the coefficients. Enter numbers, references or the appropriate quoted law. Match field names on the boundary and coupling steps. Set initial values for a transient study. Choose **Apply** to accept each step. The model checker and solver diagnose invalid names, incompatible properties and missing constraints.
6. Add a stationary or time-dependent study and a solve step under **Studies**. For a parameter sweep choose a named model parameter, a range and a study that uses that parameter. The visual result is the last parameter point. Use the table in the generated script to inspect the entire sweep.

### Work between the tree and a script

Inspect **Generated script**, then choose **Send to Editor**. Save the new tab as a `.p` file. Edit the declarations and choose **Modelling → Open from Editor**. The source tab remains available, including any unsaved work. A script can also be run independently with **Run File** or `penta-run --headless-figures`. Here is a complete input for the builder.

```p
% Pentarnion Model Builder 1
real hot=380;
record plate=cadrectangle(0,0,2,1);
record grid=cadmesh(plate,0.15);
record m=mpmodel("Heat balance");
m=mpcomponent(m,"plate",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"solid","bulk",options(conductivity=5,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","left","fixed",options(value=hot,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record study=mpstudy(m,"T");
record sol=mpsolve(study);
matrix centre=mpprobe(sol,[1,0.5]);
assert(abs(centre(1)-(hot+300)/2)<1e-6);
display("Centre temperature (K)",centre);
figure(1);
clf();
mpplot(sol);
title("Temperature (K)");
```

The versioned format covers supported declarations and calls. The writer normalises whitespace and preserves expression grouping. Procedural code such as loops, user function bodies and file writes stays in the source editor. If import fails, read the diagnostic in **Study log**. Keep the unsupported code in a separate script and open the declarative part.

### Interpret and share results

Select a field, then choose a cross-section or isosurface for a solid. Drag the level slider to move the plane or change the iso value. **Compare** opens a second view of the current solution. For the Joule heating example, examine temperature beside voltage. For elasticity, the deformation factor changes only the display. A streamline follows a single velocity frame. A particle path integrates through the saved sequence. Choose **Probe** to set the starting point.

The viewer interpolates corner samples on linear simplices, including for higher-order studies. Its mean and integral describe the whole interpolated field. For high-order accuracy use the solver's probes and integrals. Use `mpplot` for fields on separate meshes and **Run File** for the full scripted figures. Use **Export** for a PNG of the main view, an HTML report with the model and study log, or a self-contained HTML animation with a time slider. Frames play at equal intervals. Read the physical time from the frame.

## Electrochemistry and cellular models

Start with **Modelling → Model Builder → New model → Electrochemistry and cells**. Choose **Run Checks** to build the mesh, compute the solution and evaluate the project's numerical tests. In **Results**, change the field and time frame. To work with an existing mesh, choose **Add → Studies** and select the study type. To edit the plots, open the corresponding example project and run its script.

### Choose a length scale and electrical model

| Question | Command and modes | Mesh and units |
| --- | --- | --- |
| What potential stops ion transport? What current flows at an electrode? | `mpions` with `nernst`, `diffusion` or `electrode` | Planar display mesh. Set the physical profile `length` in metres. Potential is in V. |
| Is there net charge in a double layer? Does the fluid move? | `mpions` with `double_layer`, `pnp` or `electroosmosis` | One spatial coordinate. Use `intervals` to refine the transport calculation. |
| How does a patch respond to an applied current or voltage? | `mpmembrane` with `passive`, `voltage_clamp`, `hodgkin_huxley` or `markov` | Independent patches on a triangular mesh. Input time in ms, voltage in mV and current density in µA/cm². |
| How does diffusion redistribute a tracer? | `mpcell` with `calcium` or `nucleus` | Tetrahedra. The default mesh unit is 1 µm. |
| How does electrical activity couple across the membrane? | `mpcell` with `branched`, `coupled` or `swelling` | Electroneutral conducting volumes. The default mesh unit is 1 µm. Voltage is in V, time in s. |
| Can the bulk accumulate charge? | `mpcell` with `resolved` | Three-dimensional Poisson–Nernst–Planck (PNP). The default mesh unit is **1 nm**. Use planar end electrodes normal to x. |

All three commands take a mesh, a quoted mode and an optional `options(...)` record. Use straight elements. Solute concentration is in mol/m³, diffusivity in m²/s and temperature in K. Set `length_scale` explicitly in metres per mesh unit when changing between cellular and nanoscale studies. All returned `times` are in **seconds**, including membrane output.

### Check signs against a known voltage

For one species with valence $z$, the equilibrium potential on the right relative to the left is $RT\log(c_L/c_R)/(zF)$. A tenfold drop in concentration gives opposite voltages for opposite charges. Omitting `voltage` requests equilibrium. Setting it to zero allows a concentration-driven current.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record pos=mpions(grid,"nernst",options(left=100,right=10,valence=1));
record neg=mpions(grid,"nernst",options(left=100,right=10,valence=-1));
assert(abs(pos.metrics.equilibrium-0.05915935)<1e-8);
assert(abs(pos.metrics.equilibrium+neg.metrics.equilibrium)<1e-10);
display("Equilibrium (mV)",1000*pos.metrics.equilibrium);
```

For a binary salt, `diffusion` solves for zero **net** current. The individual ions can still cross the membrane. Supply both `permeability_plus` and `permeability_minus` to represent a selective interface. The repeated position in `traces.distance` gives the two sides of the jump. The separate `electrode` study balances Butler–Volmer reaction current against transport to the surface. In `electroosmosis`, a charged layer drives steady axial flow in a slit. The velocity is a fully developed profile.

### Compare the charging time and the channel response

For an isolated passive patch the voltage obeys $C_m\,dV/dt=I_{\rm app}-g_L(V-E_L)$. Doubling capacitance doubles the time constant while leaving the steady voltage unchanged. Channels in `hodgkin_huxley` and `markov` add state-dependent ionic currents. A voltage clamp supplies the current required to hold the imposed voltage. An instantaneous step carries a finite charge per unit area even when its duration is zero.

```p
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record rc=mpmembrane(grid,"passive",options(cm=1,g_leak=0.1,current=1,duration=10));
matrix voltage=rc.solutions.voltage.values;
assert(abs(voltage(1,1)+55+10*exp(-1))<1e-6);
display("Voltage at one time constant (mV)",voltage(1,1));
```

A gradient of density or capacitance varies patch properties with position. Patches do not conduct laterally. Use a coupled volume for electrical communication between membrane sites.

### Inspect both sides of a membrane

Make a conforming interface with `cadfragment`. In `coupled` the enclosed region is the cell and the exterior is a conducting bath. In `nucleus` the inner region is the nucleus, with a permeable envelope. In `branched` and `swelling` the bath is well mixed and has finite volume.

```p
record pair=cadfragment(cadsphere(0,0,0,7),cadsphere(0,0,0,5));
record grid=cadmesh(pair,1.4);
record sol=mpcell(grid,"coupled",options(voltage_initial=-0.065,frames=11));
assert(sol.metrics.mass_error<1e-9 && sol.metrics.charge_error<1e-17);
mpslice(sol,options(field="voltage",plane="xy",position=0,planar=true));
display("Membrane voltage (mV)",1000*sol.metrics.voltage_mean);
```

- `mpresult(sol,"voltage")` selects a field. Its `values` give the last frame. Each row of `samples` corresponds to one vertex, with components grouped by frame. Use `frame=1` to see the initial state in a transient calculation.
- `mpslice` accepts `xy`, `xz` or `yz` and a position in mesh units. Nodal fields average incident element data. Use `sol.traces.membrane_voltage` to recover the area-weighted jump before averaging. The bath mean is the bulk potential reference.
- `sol.metrics.mass_error` measures relative solute drift. `sol.metrics.charge_error` accumulates absolute charge defects in C for active cells. Check both quantities, then repeat with smaller time steps and a finer mesh. A small balance defect alone does not establish spatial accuracy.
- For `swelling` use `mpplot(sol,options(field="displacement",coordinate=1,deformation_scale=1))`. Colour shows the x component. The complete vector moves each display vertex. The model updates volume, area, concentration, capacitance charge and stretch-sensitive gates together.

### Understand the approximations

The compartment solver exchanges material between tetrahedra using positive face-area to centroid-distance weights. This conservative graph approximation can have spatial bias on skew elements. Current uses lagged concentrations and the transport update is split in time. Swelling uses one uniform dilation about the centroid, concentration-dependent elasticity and radial viscous drag. Local bending and general fluid circulation require a different mechanical model.

The `resolved` study solves a separate binary electrolyte problem with blocking electrodes. It couples a linear tetrahedral Poisson solve to exponentially fitted ion fluxes. It does not include the cellular channel model. Check `poisson_error`, positivity, conservation and time-step sensitivity. These examples use illustrative parameters. For other kinetic laws, see the [standalone C++ example](../src/multiphysics/examples/cellular_host.cpp).

## Scope and native C++ use

The [weak-form host](../src/multiphysics/examples/weak_host.cpp) reproduces the variable-conductivity plate with an in-memory mesh. Link `penta::mp_weak_study` and `penta::mp_material_laws` and call `solveWeakStudy`. The [native guide](../src/multiphysics/README.md) describes the solver callback and storage conventions.

Use `penta::mp_flow` with `penta/flow.hpp` for a steady solve and `penta::mp_flow_bc` for constraints. Link `penta::mp_flow_time` for `solveFlowStudy` in `penta/flow_time.hpp`. The transport and feedback libraries are `penta::mp_flow_transport` and `penta::mp_flow_coupled`. For wall loads and traces use `penta::mp_fluid_structure` and `penta::mp_streamlines`. See `src/multiphysics/examples/flow_host.cpp`.

Domain studies use fully coupled Newton iteration for up to 16 real coordinates in total, including local states and algebra coordinates. Volume laws can depend on fields and their gradients. Give `mptransfer` a rate depending on both traces to model a finite resistance between two region fields. Use the standard conduction solver for periodic boundary pairs and the shared-field `mpinterface` contact condition.

For an independent C++20 application, `penta::mp_physics` provides `addPhysics` in `penta/physics.hpp` to turn a physics declaration into a field and its governing terms. The `penta::mp_assembly` library exposes `expandCoordinates` and `evaluateLaw` in `penta/assembly.hpp` to expand real coordinate blocks and evaluate fluxes, sources, power and derivatives. For a complete solve link `penta::mp_interface`, include `penta/interfaces.hpp` and call `penta::mp::solveDomains` with a model and a system study. Supply `TimeOptions` for a transient study. The `penta::mp_domain`, `penta::mp_kinetics` and `penta::mp_observables` libraries expose the underlying operations. The [standalone C++ example](../src/multiphysics/examples/interface_host.cpp) builds a two-layer strip from four triangles and checks its heat transfer. See the [native library guide](../src/multiphysics/README.md) for build details.

For adaptive integration, build with SUNDIALS IDAS, include `penta/advanced.hpp` and pass a `StudyPlan` to `penta::mp::solveStudy`. An empty plan requests a stationary study. Set `adaptive` for a transient and supply the initial nodal values per real coordinate in `initial` when continuing from another solution. The native `AdaptiveOptions` accepts one absolute tolerance or one per degree of freedom. Studio expands a coordinate tolerance across the corresponding nodes.

| C++ target | Purpose |
| --- | --- |
| `penta::mp_time` | Check time limits and normalise output times. |
| `penta::mp_idas` | Integrate a system of differential and algebraic equations. |
| `penta::mp_events` | Track scheduled actions and threshold crossings. |
| `penta::mp_studies` | Call a host solver for each parameter point. A `SweepRetry` allows continuation to subdivide a difficult interval. |
| `penta::mp_checkpoint` | Encode and decode a bounded binary state. The host supplies a compatibility identifier and controls file access. |

For [a native mesh study](../src/multiphysics/examples/spatial_host.cpp), link `penta::mp_convergence` and call `solveConvergence`. Its dependencies `penta::mp_estimation`, `penta::mp_refinement` and `penta::mp_transfer` can also be used independently.

Link `penta::mp_adaptation` and call `solveAdaptiveMesh` from [adaptation.hpp](../src/multiphysics/include/penta/adaptation.hpp) for mixed degrees, dynamic refinement or hp comparisons. The [capacitor host](../src/multiphysics/examples/hp_host.cpp) verifies a signed mean correction of 4/3 V.

For solid mechanics, link `penta::mp_elasticity`, include [penta/mechanics.hpp](../src/multiphysics/include/penta/mechanics.hpp) and call `penta::mp::solveSolid`. The [standalone solid example](../src/multiphysics/examples/solid_host.cpp) uses a C++ mesh. Link `penta::mp_constitutive` to evaluate stress and the local tangent with [SolidLaw](../src/multiphysics/include/penta/constitutive.hpp) independently of the mesh. For section data and deformed views use `penta::mp_field_sampling` with [penta/deformation.hpp](../src/multiphysics/include/penta/deformation.hpp).

## Reproduce the examples

Browse the [examples by topic](../examples/multiphysics/README.md). Open the project's `project.pprj` and choose **Run File**. Each script includes numerical checks.

### Model Builder

| Project | Prediction |
| --- | --- |
| [Heated plate](../examples/multiphysics/model-builder/builder-heated-plate/README.md) | Change the end temperatures and check the mean against their average. |
| [Window cutout](../examples/multiphysics/model-builder/builder-window/README.md) | Change a Boolean operand and predict the current through the remaining frame. |
| [Move and snap](../examples/multiphysics/model-builder/builder-move/README.md) | Move a sample to an alignment post and predict the change in centre temperature. |
| [Rotate a solid](../examples/multiphysics/model-builder/builder-rotate/README.md) | Relate the voltage span of a strip to its orientation in an electric field. |
| [Scale a solid](../examples/multiphysics/model-builder/builder-scale/README.md) | Scale a conducting pad and compare the predicted current with the computed flux. |
| [Perforated plate](../examples/multiphysics/model-builder/builder-perforated-plate/README.md) | Subtract a disk, inspect local mesh quality and probe a line outside the opening. |
| [Layered wall](../examples/multiphysics/model-builder/builder-layered-wall/README.md) | Follow the temperature across a material interface. |
| [Two-part assembly](../examples/multiphysics/model-builder/builder-assembly/README.md) | Identify two materials in Geometry, then probe their shared interface in Results. |
| [Sphere with a cooled cap](../examples/multiphysics/model-builder/builder-sphere/README.md) | Vary the radius and compare CAD volume, mesh volume and heating power. |
| [Conducting block](../examples/multiphysics/model-builder/builder-conducting-block/README.md) | Locate the electrodes on a three-dimensional mesh and check the voltage. |
| [Joule heating](../examples/multiphysics/model-builder/builder-joule-heating/README.md) | Compare electric potential with the resulting temperature. |
| [Transient heat](../examples/multiphysics/model-builder/builder-transient-heat/README.md) | Step through a decaying temperature mode and export an animation. |
| [Load sweep](../examples/multiphysics/model-builder/builder-load-sweep/README.md) | Relate maximum temperature to source strength over thirteen solves. |
| [Channel flow](../examples/multiphysics/model-builder/builder-channel-flow/README.md) | Check the parabolic flow rate and trace streamlines. |
| [Channel startup](../examples/multiphysics/model-builder/builder-pulse/README.md) | Trace particles through a sequence of 21 velocity fields. |
| [Clamped beam](../examples/multiphysics/model-builder/builder-solid-beam/README.md) | Compare the support reaction with the applied traction. |
| [Block cross-section](../examples/multiphysics/model-builder/builder-slice/README.md) | Locate the 330 K isosurface and compare it with a plane cut. |
| [Weak equation](../examples/multiphysics/model-builder/builder-weak-equation/README.md) | Edit a residual and verify the integral of the computed solution. |

### Heat transfer

| Project | Prediction |
| --- | --- |
| [Multilayer slab](../examples/multiphysics/heat-transfer/multilayer-slab/README.md) | 310 K at the joint and 0.08 W through both layers |
| [Thermal contact](../examples/multiphysics/heat-transfer/thermal-contact/README.md) | Two temperatures of 320 K and 305 K, with 0.06 W transferred |
| [Composite heat transfer](../examples/multiphysics/heat-transfer/composite-heat-transfer/README.md) | Check temperatures of 335, 330 and 310 K and a 20 W heat rate. |
| [Composite thermal sphere](../examples/multiphysics/heat-transfer/composite-thermal-sphere/README.md) | Compare the computed centre and contact jump with the spherical solution of 307 K and 2 K. |
| [Anisotropic conduction](../examples/multiphysics/heat-transfer/anisotropic-conduction/README.md) | Rotate the heat flux with a symmetric tensor. |
| [Tabulated conductivity](../examples/multiphysics/heat-transfer/tabulated-conductivity/README.md) | Evaluate conductivity and its temperature derivative. |
| [Transient heat](../examples/multiphysics/heat-transfer/transient-heat/README.md) | A 20 K temperature mode decays to about 7.45 K amplitude in one second. |
| [Adaptive heat transfer](../examples/multiphysics/heat-transfer/adaptive-heat-transfer/README.md) | Compare the temperature with 300 + 8x exp(−3t) at the requested times. |

### Electricity and Joule heating

| Project | Prediction |
| --- | --- |
| [Conducting block](../examples/multiphysics/electricity/conducting-block/README.md) | 5 mA at 1 V, equivalent to 200 ohms |
| [Multilayer conductor](../examples/multiphysics/electricity/multilayer-conductor/README.md) | A 5 V bias across three layers and two contacts gives 2 A. |
| [Parallel-plate capacitor](../examples/multiphysics/electricity/plate-capacitor/README.md) | Recover electrode charge from the displacement flux. |
| [Joule heating](../examples/multiphysics/electricity/joule-heating/README.md) | A 2 V uniform strip transfers 0.02 W to a thermal study. Its analytical midpoint temperature is 302.5 K |
| [Nonuniform Joule heating](../examples/multiphysics/electricity/nonuniform-joule/README.md) | 4 and 2 W/m³ in equal volumes give 6 W. The hottest point is at x = 0.875 m. |
| [Electrical busbar](../examples/multiphysics/electricity/joule-busbar/README.md) | Compare terminal power with heat removed from an L-shaped conductor. |
| [Temperature-dependent resistor](../examples/multiphysics/electricity/temperature-dependent-resistor/README.md) | At fixed voltage the current falls as the resistance rises. |
| [Resistive contact heating](../examples/multiphysics/electricity/resistive-contact-heating/README.md) | A 5 V supply gives 7 W in the solids and 3 W at the two joints. |
| [Electrothermal feedback](../examples/multiphysics/electricity/electrothermal-feedback/README.md) | A 4 V bias gives an analytical current of 1.973956 A and a peak temperature of 301.9804 K. |
| [Pulsed Joule heating](../examples/multiphysics/electricity/pulsed-joule-heating/README.md) | Each 2 V pulse dissipates 8 W while the supply is on. |

### Transport and reactions

| Project | Prediction |
| --- | --- |
| [Nonlinear diffusion](../examples/multiphysics/transport/nonlinear-diffusion/README.md) | The nodal solution is 1 + x. Boundary supplies of −1 and 4 balance a −3 volume integral. |
| [Coupled reaction and diffusion](../examples/multiphysics/transport/coupled-reaction-diffusion/README.md) | The concentrations sum to 1 and the integrated transfer approaches 0.861057 m³/s. |
| [Transient reaction](../examples/multiphysics/transport/transient-reaction/README.md) | The BDF2 error falls about fourfold on halving the step. |
| [Stiff reaction and diffusion](../examples/multiphysics/transport/stiff-reaction-diffusion/README.md) | The total amount of three species stays constant as fast and slow reactions proceed. |
| [Two-compartment diffusion](../examples/multiphysics/transport/two-compartment-diffusion/README.md) | The two amounts sum to one mole at every saved time. |
| [Surface diffusion](../examples/multiphysics/transport/surface-diffusion/README.md) | A coating on the top of a cube smooths while its total amount stays constant. |
| [Bulk and surface diffusion](../examples/multiphysics/transport/bulk-surface-diffusion/README.md) | Compare dissolved and bound amounts. |
| [Membrane exchange](../examples/multiphysics/transport/membrane-exchange/README.md) | The two amounts sum to one mole throughout adsorption. |
| [Selective membrane](../examples/multiphysics/transport/selective-membrane/README.md) | Check the opening law against 1 − exp(−2t) and compare uptake of two solutes. |
| [Catalytic interface](../examples/multiphysics/transport/catalytic-interface/README.md) | Include the bound intermediate when adding the substrate and product inventories. |
| [Core–shell particle](../examples/multiphysics/transport/core-shell-particle/README.md) | A time-dependent concentration at the outer surface drives uptake into the coating and core. |
| [Reactive chamber](../examples/multiphysics/transport/reactive-chamber/README.md) | Reaction heat changes the rate of conversion from A to B. |

### Electrochemistry

| Project | Prediction |
| --- | --- |
| [Nernst equilibrium](../examples/multiphysics/electrochemistry/ion-equilibrium/README.md) | Check zero net current. |
| [Selective ion diffusion](../examples/multiphysics/electrochemistry/ion-membrane-diffusion/README.md) | Measure a potential jump. |
| [Electrical double layer](../examples/multiphysics/electrochemistry/ion-double-layer/README.md) | Compare equilibrium and charging. |
| [Electroosmotic channel](../examples/multiphysics/electrochemistry/ion-electroosmosis/README.md) | Check the slit velocity. |

### Membrane dynamics

| Project | Prediction |
| --- | --- |
| [Passive membrane charging](../examples/multiphysics/membrane-dynamics/membrane-passive/README.md) | Compare two RC time constants. |
| [Voltage clamp](../examples/multiphysics/membrane-dynamics/membrane-voltage-clamp/README.md) | Separate capacitive and ionic currents. |
| [Hodgkin–Huxley spike](../examples/multiphysics/membrane-dynamics/membrane-action-potential/README.md) | Count spikes. |
| [Markov channel](../examples/multiphysics/membrane-dynamics/membrane-markov/README.md) | Check probability conservation. |
| [Voltage clamp at a membrane](../examples/multiphysics/membrane-dynamics/voltage-clamp-membrane/README.md) | Check the instantaneous voltage jump and the slower response of the gate. |
| [Voltage-gated membrane](../examples/multiphysics/membrane-dynamics/voltage-gated-membrane/README.md) | The voltage jump drives the opening fraction and the gate changes the current. |
| [Membrane DAE](../examples/multiphysics/membrane-dynamics/membrane-dae/README.md) | Compare charging with the discrete recurrence. |

### Cell modelling

| Project | Prediction |
| --- | --- |
| [Cell with nucleus](../examples/multiphysics/cell-modelling/cell-with-nucleus/README.md) | A dimensionless state controls transfer between two compartments. |
| [Branched cell with organelles](../examples/multiphysics/cell-modelling/branched-cell-organelles/README.md) | Track the total amount across the cytoplasm, nucleus and two vesicles. |
| [Nuclear calcium exchange](../examples/multiphysics/cell-modelling/cell-nuclear-calcium/README.md) | Track nuclear uptake. |
| [Branched cell kinetics](../examples/multiphysics/cell-modelling/cell-branched-kinetics/README.md) | Map local channel activity. |
| [Intracellular and extracellular transport](../examples/multiphysics/cell-modelling/cell-electrodiffusion/README.md) | Check charge and solute balances. |
| [Osmotic swelling](../examples/multiphysics/cell-modelling/cell-osmotic-swelling/README.md) | Relate strain, volume and gating. |
| [Multiscale cell](../examples/multiphysics/cell-modelling/multiscale-cell/README.md) | Follow a fast change in permeability and slow exchange between the two compartments. |
| [Nuclear transport](../examples/multiphysics/cell-modelling/adaptive-nuclear-transport/README.md) | Check transfer across a tagged envelope between independently resolved regions. |
| [Curved nuclear transport](../examples/multiphysics/cell-modelling/curved-nuclear-transport/README.md) | Check the exchange of two regions through a gate on a curved interface. |
| [Branched cell](../examples/multiphysics/cell-modelling/adaptive-branched-cell/README.md) | Track how a sealed, branching volume redistributes a tracer. |
| [Curved branched cell](../examples/multiphysics/cell-modelling/curved-branched-cell/README.md) | Measure tracer loss in a sealed volume with tapered branches. |
| [Deformable cell with nucleus](../examples/multiphysics/cell-modelling/deformable-cell-with-nucleus/README.md) | Compare strain energy under the same traction with two nuclear moduli. |
| [Deforming cell](../examples/multiphysics/cell-modelling/deforming-cell-transport/README.md) | Check conservation across a deforming cell boundary. |
| [Perfusion](../examples/multiphysics/cell-modelling/perfusion-around-branched-cell/README.md) | Measure tracer uptake at a fixed surface. |

### Solid mechanics

| Project | Prediction |
| --- | --- |
| [Cantilever beam](../examples/multiphysics/solid-mechanics/cantilever-beam/README.md) | Compare tip motion with beam theory and balance a 1,000 N end load. |
| [Stress around a hole](../examples/multiphysics/solid-mechanics/perforated-plate-stress/README.md) | Measure the stress concentration and compare with a plate of infinite width. |
| [Pressurised cylinder](../examples/multiphysics/solid-mechanics/pressurised-cylinder/README.md) | Compare radial motion through the wall with the thick-cylinder solution. |
| [Pressurised spherical shell](../examples/multiphysics/solid-mechanics/pressurised-spherical-shell/README.md) | Use three symmetry planes and check the radial displacement in 3D. |
| [Bonded elastic block](../examples/multiphysics/solid-mechanics/composite-elastic-block/README.md) | Check strain on either side of a joint and a total stored energy of 625 J. |
| [Nearly incompressible solid](../examples/multiphysics/solid-mechanics/nearly-incompressible-solid/README.md) | Compare P1 and mixed P2/P1 deflections and check the support reaction. |
| [Hyperelastic compression](../examples/multiphysics/solid-mechanics/hyperelastic-compression/README.md) | Compare a built-in energy, a user formula and the analytical compressive force. |
| [Thermal expansion](../examples/multiphysics/solid-mechanics/thermal-expansion/README.md) | Compare 0.5 mm of free extension with 1 MN of compressive reaction when held. |
| [Bimetallic strip](../examples/multiphysics/solid-mechanics/bimetallic-strip/README.md) | Predict the bend from the difference in free extension of two equal layers. |
| [Electrothermal actuator](../examples/multiphysics/solid-mechanics/electrothermal-actuator/README.md) | Check 40 W of electrical heating, a peak of 340 K and the resulting motion. |
| [Chemical swelling](../examples/multiphysics/solid-mechanics/chemical-swelling/README.md) | Compare both displacement components with a cubic solution. |
| [Vibrating cantilever](../examples/multiphysics/solid-mechanics/vibrating-cantilever/README.md) | Track kinetic and strain energy. |
| [Elastic membrane](../examples/multiphysics/solid-mechanics/elastic-membrane/README.md) | Find modes and a resonance peak. |
| [Viscoelastic relaxation](../examples/multiphysics/solid-mechanics/viscoelastic-relaxation/README.md) | Compare stored energy with exponential decay. |

### Fluid flow

| Project | Prediction |
| --- | --- |
| [Poiseuille flow](../examples/multiphysics/fluid-flow/plane-poiseuille-flow/README.md) | Check a quadratic profile and the pressure gradient in a channel. |
| [Couette flow](../examples/multiphysics/fluid-flow/couette-flow/README.md) | Measure the friction force on a moving wall. |
| [Circular pipe](../examples/multiphysics/fluid-flow/circular-pipe-flow/README.md) | Recover the flow rate in a pipe with a curved wall. |
| [Lid-driven cavity](../examples/multiphysics/fluid-flow/lid-driven-cavity/README.md) | Compare the primary vortex for creeping and inertial flow. |
| [Cylinder drag and lift](../examples/multiphysics/fluid-flow/flow-around-cylinder/README.md) | Compare the integrated load with the DFG reference. |
| [Flow around a sphere](../examples/multiphysics/fluid-flow/flow-around-sphere/README.md) | Account for the finite outer radius in the drag estimate. |
| [Vortex shedding](../examples/multiphysics/fluid-flow/transient-vortex-shedding/README.md) | Follow the wake and export a short movie. |
| [Microfluidic mixer](../examples/multiphysics/fluid-flow/microfluidic-mixer/README.md) | Compare concentration profiles at two diffusivities. |
| [Microfluidic transport](../examples/multiphysics/fluid-flow/microfluidic-transport/README.md) | Inspect the effect of electric drift opposing the prescribed flow. |
| [Heated microchannel](../examples/multiphysics/fluid-flow/heated-microchannel/README.md) | Compare outlet profiles at two inlet speeds. |
| [Natural convection](../examples/multiphysics/fluid-flow/natural-convection-cavity/README.md) | Measure the circulation driven by a temperature difference. |

### Moving meshes

| Project | Prediction |
| --- | --- |
| [Moving piston](../examples/multiphysics/moving-meshes/moving-piston/README.md) | Check piston displacement and volume. |
| [Deforming mesh](../examples/multiphysics/moving-meshes/deforming-mesh/README.md) | Inspect quality before and after refinement. |
| [Oscillating cylinder](../examples/multiphysics/moving-meshes/oscillating-cylinder/README.md) | Follow a particle near a translating wall. |

### Fluid–structure interaction

| Project | Prediction |
| --- | --- |
| [Fluid loading](../examples/multiphysics/fluid-structure-interaction/flow-induced-cell-deformation/README.md) | Apply fluid traction to a solid and measure its reaction. |
| [Compliant microchannel](../examples/multiphysics/fluid-structure-interaction/compliant-microchannel/README.md) | Check deformation under known pressure. |
| [Pulsatile elastic tube](../examples/multiphysics/fluid-structure-interaction/pulsatile-elastic-tube/README.md) | Apply a pulse to an elastic duct roof. |
| [Turek–Hron FSI1](../examples/multiphysics/fluid-structure-interaction/turek-hron-fsi1/README.md) | Measure the stationary beam deflection. |
| [Turek–Hron FSI2](../examples/multiphysics/fluid-structure-interaction/turek-hron-fsi2/README.md) | Inspect the first 6 ms of inlet acceleration. |

### Algebra-valued fields

| Project | Prediction |
| --- | --- |
| [Quaternion subdomains](../examples/multiphysics/algebra-valued-fields/quaternion-subdomains/README.md) | Check conservative transfer and the integrated Hamilton rotation. |
| [Quaternion reaction](../examples/multiphysics/algebra-valued-fields/quaternion-weak-reaction/README.md) | Distinguish left and right multiplication. |
| [Quaternion diffusion](../examples/multiphysics/algebra-valued-fields/adaptive-quaternion-diffusion/README.md) | Compare all four coordinates against an exact decaying rotation. |
| [Quaternion diffusion with P2 fields](../examples/multiphysics/algebra-valued-fields/quadratic-quaternion-diffusion/README.md) | Track diffusion and rotation of a four-coordinate field. |
| [Algebra-valued moving domain](../examples/multiphysics/algebra-valued-fields/algebra-valued-moving-domain/README.md) | Track all four quaternion inventories. |

### Mesh refinement

| Project | Prediction |
| --- | --- |
| [Perforated plate](../examples/multiphysics/mesh-refinement/adaptive-perforated-plate/README.md) | Track the hot spot as flux jumps guide local refinement near the bore. |
| [L-shaped domain](../examples/multiphysics/mesh-refinement/l-shaped-domain/README.md) | Inspect the gradient near a 270° corner. |
| [Graded Joule heater](../examples/multiphysics/mesh-refinement/adaptive-joule-heating/README.md) | Compare the coupled thermal field against a cubic profile. |
| [Charged capacitor](../examples/multiphysics/mesh-refinement/adaptive-capacitor/README.md) | Check the exact mean of 19/3 V and the convergence order on tetrahedra. |
| [Layered thermal joint](../examples/multiphysics/mesh-refinement/multilayer-interface-refinement/README.md) | Keep a 20 K temperature jump across a refined interface. |
| [Reaction and diffusion](../examples/multiphysics/mesh-refinement/adaptive-reaction-diffusion/README.md) | Check spatial decay and conservation of two species in a sealed chamber. |
| [Spherical shell](../examples/multiphysics/mesh-refinement/adaptive-spherical-shell/README.md) | Separate finite element error from the effect of faceted walls. |
| [Quadratic heat transfer](../examples/multiphysics/mesh-refinement/quadratic-heat-transfer/README.md) | Compare the centreline, mean and two outward heat rates with exact values. |
| [Quadratic capacitor](../examples/multiphysics/mesh-refinement/quadratic-capacitor/README.md) | Resolve a quadratic potential inside a charged dielectric. |
| [Quadratic convergence](../examples/multiphysics/mesh-refinement/quadratic-convergence/README.md) | Compare P1, P2 and goal-oriented hp estimates of a mean. |
| [Curved spherical shell](../examples/multiphysics/mesh-refinement/curved-spherical-shell/README.md) | Separate geometry error from solution error on concentric spheres. |
| [Curved cylinder](../examples/multiphysics/mesh-refinement/curved-cylinder/README.md) | Check current against electrode area and conductivity. |
| [Quadratic Joule heating](../examples/multiphysics/mesh-refinement/quadratic-joule-heating/README.md) | Measure feedback between the electric field and temperature. |
| [Mixed-order reaction and diffusion](../examples/multiphysics/mesh-refinement/mixed-order-reaction-diffusion/README.md) | Follow a conserved amount across two changes of mesh. |

### Study controls

| Project | Prediction |
| --- | --- |
| [Stationary to transient](../examples/multiphysics/study-controls/stationary-to-transient/README.md) | The first transient frame reproduces the nonuniform temperature at shutdown. |
| [Consistent electrothermal start](../examples/multiphysics/study-controls/consistent-electrothermal-start/README.md) | Check that the first frame already satisfies the voltage boundary conditions while the strip is at 300 K. |
| [Threshold-controlled heater](../examples/multiphysics/study-controls/threshold-controlled-heater/README.md) | The heater turns off at a mean of 305 K despite a nonuniform field. |
| [Conductivity sweep](../examples/multiphysics/study-controls/conductivity-sweep/README.md) | With 12 W/m² entering the slab, increasing its conductivity reduces the peak temperature. |
| [Cubic continuation](../examples/multiphysics/study-controls/nonlinear-continuation/README.md) | Reuse each equilibrium at the next load. |
| [Simulation restart](../examples/multiphysics/study-controls/simulation-restart/README.md) | Compare the resumed solution with an uninterrupted run across two rate changes. |

### Equations and solvers

| Project | Prediction |
| --- | --- |
| [General and coefficient form PDEs](../examples/multiphysics/equations-and-solvers/general-and-coefficient-pde/README.md) | Recover the same linear profile from the two forms of the equation. |
| [Weak Poisson](../examples/multiphysics/equations-and-solvers/weak-poisson/README.md) | Test the sign of a distributed source. |
| [Prescribed mean](../examples/multiphysics/equations-and-solvers/global-mean-constraint/README.md) | Remove the constant ambiguity of a Neumann problem. |
| [Heat exchange](../examples/multiphysics/equations-and-solvers/nonmatching-heat-exchange/README.md) | Conserve energy between independent meshes. |
| [Nonlocal feedback](../examples/multiphysics/equations-and-solvers/nonlocal-feedback/README.md) | Connect separated regions through their means. |
| [Matrix-free diffusion](../examples/multiphysics/equations-and-solvers/matrix-free-diffusion/README.md) | Compare GMRES with and without multigrid. |
| [Manufactured solution](../examples/multiphysics/equations-and-solvers/manufactured-convergence/README.md) | Measure error, convergence and sensitivity. |

The cell projects illustrate transport and mechanics on scaled geometries. The parameters serve as numerical examples. Moving studies require positive element Jacobians. Prescribed motion and transport can refine the material mesh between accepted frames. Two-way interaction couples separate meshes through coincident surfaces. Arbitrary transfer between unrelated volume meshes is outside this implementation.

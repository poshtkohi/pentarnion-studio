 {"PENTA-pde","Partial Differential Equations","Toolboxes · Native PDEs and finite elements",QStringLiteral(R"HELP(
Choose a PDE solver from the equation form, spatial domain and boundary data. Start with a smooth solution or a conservation law that gives you something independent to check.

## Choose a solver

| Problem | Solver | Supply |
| --- | --- | --- |
| One-dimensional reaction–diffusion | `pdesolve` | A spatial axis, initial nodal values and a reaction callback |
| Two-dimensional reaction–diffusion on a uniform rectangle | `pdesolve2` | Two axes, an initial field and a reaction callback |
| Stiff advection–diffusion–reaction | `pdeimplicit` | The domain, initial states, transport data and a checked reaction callback |
| Periodic conservation law on a line or rectangle | `pdeflux` | Cell faces, initial cell averages, a checked physical flux and a characteristic-speed bound |
| Elliptic problems on meshes | `femsolve`, `femsolve3` or `femsystem` | A mesh, source data and the appropriate boundary conditions |
| Transient high-order finite elements | `femtime` | A fixed tagged mesh, native state equations and initial and boundary data |

## Work through an example

- [Heat Equations and Sampled Fields](penta-help://topic/PENTA-pde-diffusion) compares one- and two-dimensional diffusion against exact sine modes.
- [Conservative Fluxes and Cell Averages](penta-help://topic/PENTA-pde-flux) follows a wave around a periodic domain and verifies the integral.
- [Finite Elements and Mesh Refinement](penta-help://topic/PENTA-pde-finite-elements) builds a triangular mesh and measures the error in a Poisson solve.

## Check the result

Record which boundary conditions you used, where the solution values live, and which times were retained. For time-dependent problems, refine the spatial mesh and time step separately and compare the same physical quantity on each run. For a Pentarnion field, choose a named basis coordinate or a defined invariant before making a scalar plot. Keep the multiplication parentheses in the model so interpreted expressions, compiled callbacks and figures all refer to the same equation.

## Examples in Studio

Open `examples/pdes-and-finite-elements/pde-patterns/heat_equation_check.p` for a rectangular heat equation, `examples/pdes-and-finite-elements/1D-clifford-wave-pde/1D-clifford-wave-pde.p` for a two-field conservation law, or `examples/pdes-and-finite-elements/high-order-finite-elements/mesh-refinement-convergence.p` for a mesh convergence study.
)HELP")},
 {"PENTA-pde-diffusion","Heat Equations and Sampled Fields","Toolboxes · Partial Differential Equations · Reaction–diffusion",QStringLiteral(R"HELP(
## One-dimensional heat equation

Start with the heat equation \(u_t=\nu u_{xx}\) on \([0,1]\), fixed zero values at both ends and the sine wave \(u(x,0)=\sin(\pi x)\). Its exact solution is \(\exp(-\nu\pi^2t)\sin(\pi x)\). A sine mode tests boundary values, diffusion and sample times together.

```p
% Diffusion is supplied in the solver options. The reaction term is zero.
native function real heat_source(real u, real t, real x) {
    return 0.0;
}

real pi = 3.141592653589793;
real nu = 0.1;
matrix x = linspace(0.0, 1.0, 33);
matrix initial = sin(pi*x);
record heat = pdesolve(heat_source, x, initial,
    options(method="fd", boundary="dirichlet", diffusion=nu,
        t1=0.1, time_step=0.0005, sample_step=0.05));

% Result rows are saved times. Columns are nodes along x.
matrix values = pdecoeff(heat, 0);
matrix final_row = values(end,:);
matrix exact_row = exp(-nu*pi*pi*heat.t(end))*initial;
matrix largest = max(abs(final_row-exact_row));
display("Final sampled time", heat.t(end));
display("Maximum heat error", largest(1));
assert(abs(heat.t(end)-0.1) < 1.0e-12);
assert(largest(1) < 1.0e-4);
```

The final saved time is \(0.1\) and the maximum error is about \(7.2\times10^{-5}\). Try 65 nodes with a time step four times smaller and compare the errors. Halving the node spacing makes \(\nu\Delta t/h^2\) four times larger at fixed \(\Delta t\), so the step and grid choices are coupled for explicit diffusion.

## Two-dimensional heat equation

On the unit square, choose \(\sin(\pi x)\sin(\pi y)\). Both spatial derivatives contribute to decay, so the exponent is \(-2\nu\pi^2t\). The IMEX Euler option steps the diffusion implicitly and evaluates the reaction explicitly.

```p
native function real heat_source_2d(real u, real t, real x, real y) {
    return 0.0;
}

real pi = 3.141592653589793;
real nu = 0.1;
matrix x = linspace(0.0, 1.0, 17);
matrix y = linspace(0.0, 1.0, 17);
[matrix X, matrix Y] = meshgrid(x, y);
matrix initial = sin(pi*X).*sin(pi*Y);
record heat = pdesolve2(heat_source_2d, x, y, initial,
    options(integrator="imex_euler", boundary="dirichlet", diffusion=nu,
        t1=0.1, time_step=0.0005, sample_step=0.1));

% A slice has y rows and x columns, in the same layout as initial.
matrix final_field = pdeslice(heat, size(heat.t,1));
matrix exact_field = exp(-2.0*nu*pi*pi*heat.t(end))*initial;
matrix errors = abs(final_field-exact_field);
matrix largest = max(errors(:));
display("Maximum square heat error", largest(1));
assert(largest(1) < 0.002);
```

The maximum error is about \(6.0\times10^{-4}\). In Studio, add `imagesc(x,y,final_field)` after the check to view the last sample. A Pentarnion field uses the same grid layout. In `pdeslice(field,time_index,coefficient)`, the retained-time index starts at one and the coefficient starts at zero for the scalar component. The following four indices select \(i,j,k,\ell\).

## Diagnose a run

- Use both endpoints for the Dirichlet grid in these scripts. For a periodic nodal grid, omit the repeated endpoint and supply the full period.
- A smaller `sample_step` retains more output. Change `time_step` to refine integration and keep the sample times fixed when comparing runs.
- If reducing the step leaves the error almost constant, refine the spatial grid. If a reaction remains stiff with IMEX Euler, consult the fully implicit reaction solver `pdeimplicit`.

## Examples and contracts

Open `examples/pdes-and-finite-elements/pde-patterns/pentarnion_coefficient_fields.p` to see all five coefficient fields and `examples/pdes-and-finite-elements/pde-patterns/heat_equation_check.p` for the heat test as a project source. See `specs/pde_geometry_v0_2.txt` and `specs/implicit_pde_v0_2.txt`.

[Partial Differential Equations](penta-help://topic/PENTA-pde) · [Conservative Fluxes and Cell Averages](penta-help://topic/PENTA-pde-flux)
)HELP")},
 {"PENTA-pde-flux","Conservative Fluxes and Cell Averages","Toolboxes · Partial Differential Equations · Finite-volume methods",QStringLiteral(R"HELP(
## Advect a smooth periodic wave

Solve \(u_t+u_x=0\) on a unit interval with periodic boundaries. The exact solution translates to the right at unit speed. The finite-volume unknowns are cell averages, so compare with exact averages over the translated cells. For a cosine wave the cell-average amplitude is \(\sin(\pi h)/(\pi h)\), where \(h\) is the cell width.

```p
native function real transport(real t, real x, real normal, real u) {
    % For this model F(u)=u and the numerical interface normal is +1.
    return normal*u;
}

integer cells = 64;
real pi = 3.141592653589793;
real h = 1.0/cells;
real final_time = 0.2;
matrix faces = (0:cells)/cells;
matrix centers = ((0:(cells-1))+0.5)/cells;
real average_factor = sin(pi*h)/(pi*h);
matrix initial = average_factor*cos(2.0*pi*centers);

record sol = pdeflux(transport, faces, initial,
    options(times=[0.0,final_time], speed=1.0, cfl=0.4, order=2));
matrix final_averages = sol.fields.u.coefficients(end,:);
matrix exact_averages = average_factor*cos(2.0*pi*(centers-final_time));
matrix largest = max(abs(final_averages-exact_averages));
matrix drift = max(abs(sol.fields.u.conservation_drift));
display("Maximum cell-average error", largest(1));
display("Maximum integral drift", drift(1));
assert(largest(1) < 0.012);
assert(drift(1) < 1.0e-12);
```

The last row contains the translated wave. The maximum cell-average error is about \(0.0083\), and the integral drift is at the level of round-off. Double the number of cells and compare the error and drift separately. The periodic interface contributes equal and opposite fluxes to its neighboring cells, while the reconstruction and limiter affect the shape of the wave.

## Supply the right inputs

- Use \(N+1\) faces including both endpoints and \(N\) initial averages. The periodic endpoints represent one interface. The result also provides its own center coordinates in `sol.x`.
- Set `speed` to a safe upper bound for the absolute normal characteristic speeds on all states the solver will use, including reconstructed states. Here \(dF/du=1\), so the bound is known exactly.
- Use `order=1` to begin with piecewise constant reconstruction and forward Euler. `order=2` uses limited slopes and two-stage SSPRK2. Its `cfl` must be at most \(0.5\).
- For multiple fields, return fluxes in the order of the declared state arguments. Keep each field's declared algebra and use `settings.parameters` to supply fixed trailing parameters.

## Inspect algebra-valued fields

Each `sol.fields` entry includes coefficient rows at the retained times. Within a row, the coefficients for a cell are adjacent. For a field of width \(m\), select the zero-based coefficient \(c\) over all \(N\) cells with column indices `(c+1):m:(m*N)`. The order of the basis labels is stored with the field.

## Examples and contract

Open `examples/pdes-and-finite-elements/1D-clifford-wave-pde/1D-clifford-wave-pde.p` to see two coupled Clifford fluxes, initial cell averages by quadrature and an independent characteristic comparison. See `specs/pde_flux_v0_2.txt` for supported types, return fields and resource settings.

## Planar fluxes on a rectangle

Use the five-argument form `pdeflux(flux,x_faces,y_faces,initial_fields,settings)` on a uniform periodic rectangle. A planar native callback starts with `real t, real x, real y, real nx, real ny`, then its declared states and parameters. Return the physical flux through that normal. Studio shares each oriented face flux between its two neighbours and advances both spatial directions in the same step.

An initial field has one row per y cell and one column per x cell. In the result, sample `q` occupies coefficient rows `(q-1)*ny+1` through `q*ny`. Columns run along x with the field's complete basis coordinates next to each other. The cell area weights the conservation diagnostics. With a common speed bound, the reported CFL is `dt*speed*(1/dx+1/dy)`.
[Partial Differential Equations](penta-help://topic/PENTA-pde) · [Heat Equations and Sampled Fields](penta-help://topic/PENTA-pde-diffusion)
)HELP")},
 {"PENTA-pde-finite-elements","Finite Elements and Mesh Refinement","Toolboxes · Partial Differential Equations · Finite element methods",QStringLiteral(R"HELP(
## Solve and refine a Poisson problem

For \(-\Delta u=f\) on the unit square with zero Dirichlet boundary values, prescribe \(u(x,y)=\sin(\pi x)\sin(\pi y)\). Differentiation gives \(f=2\pi^2u\). The manufactured solution lets you measure the error throughout the domain.

```p
native function real source(real x, real y) {
    return 19.739208802178716*sin(3.141592653589793*x)*sin(3.141592653589793*y);
}
native function real exact_solution(real x, real y) {
    return sin(3.141592653589793*x)*sin(3.141592653589793*y);
}

% Vertices are rows. Triangle indices are one based.
record base = trimesh([0,0;1,0;1,1;0,1;0.5,0.5],
    [1,2,5;2,3,5;3,4,5;4,1,5],
    options(boundary_tags=[1,2,1;2,3,2;3,4,3;4,1,4]));
record coarse_mesh = meshrefine(base, options(levels=1));
record fine_mesh = meshrefine(base, options(levels=2));

% Both runs use the same manufactured source and zero Dirichlet data.
record coarse = femsolve(coarse_mesh, @source, options(order=1, exact=@exact_solution));
record fine = femsolve(fine_mesh, @source, options(order=1, exact=@exact_solution));
display("Coarse and fine L2 errors", coarse.l2_error, fine.l2_error);
display("L2 error reduction", coarse.l2_error/fine.l2_error);
assert(fine.l2_error > 0.0 && fine.l2_error < coarse.l2_error);
```

The \(L^2\) error drops from about \(0.098\) to \(0.027\). This measures approximation accuracy against the exact solution. In Studio, use `femplot(fine)` to see the finite element field on the refined mesh. Try `order=2` on the coarse mesh to compare polynomial order with mesh refinement.

## Match the mesh and boundary data

To start from a CAD domain, use [Geometry and Meshing](penta-help://topic/PENTA-geometry-and-meshing). The [group and field example](penta-help://topic/PENTA-cad-fem) shows how to pass generated cells and boundary groups to the solvers. For stationary heat, electrical conduction or [coupled reaction and diffusion](penta-help://topic/PENTA-mp-reactions), [Multiphysics Modelling](penta-help://topic/PENTA-multiphysics-modelling) connects the mesh to named regions, materials and boundary conditions.

- `femsolve` handles scalar elliptic problems on triangular meshes. `femsolve3` handles tetrahedral volume meshes. Boundary tags identify where to apply conditions on each mesh.
- Use `femsystem` for coupled elliptic fields and `femtime` for time-dependent high-order problems on a fixed mesh. These have their own callback signatures and boundary defaults.
- For pure Neumann elliptic problems, check that the source and boundary flux satisfy the compatibility condition. Use the solver's mean or gauge setting where the solution is determined up to a constant.
- If refinement gives little improvement, check the forcing sign, the named boundary tags and the regularity of the exact solution before changing solver tolerances.

## Examples and contracts

Start with `examples/pdes-and-finite-elements/high-order-finite-elements/mesh-refinement-convergence.p` or `examples/pdes-and-finite-elements/unstructured-volume-fem/tetrahedral-elliptic.pw`. More boundary and time-dependent contracts are in `specs/fem_system_v0_2.txt` and `specs/fem_time_v0_2.txt`.

[Partial Differential Equations](penta-help://topic/PENTA-pde) · [Heat Equations and Sampled Fields](penta-help://topic/PENTA-pde-diffusion)
)HELP")},
 {"PENTA-optimisation","Optimisation","Toolboxes · Native optimisation and fitting",QStringLiteral(R"HELP(
Choose the solver from the quantity you can evaluate. A scalar cost, a vector of residuals, observations and a set of competing objectives lead to different interfaces.

## Choose a solver

| Your inputs | Use | Inspect |
| --- | --- | --- |
| Scalar objective with a smooth local basin | `minimize` with L-BFGS | Point, objective, history and stopping status |
| Objective with nonlinear equality or inequality constraints | `minimize` with SLSQP or another constraint-capable method | Point, feasibility and explicit constraint residuals |
| Vector of residuals that you define | `lsqfit` or `lsqnonlin` | Residuals, fitted parameters and Jacobian diagnostics |
| A model evaluated at observed inputs | `curvefit` | Fitted values, residuals, weights and covariance validity |
| Observations along an ODE trajectory | `odefit` | Fitted parameters and initial state, integration and sensitivities |
| Bounded basins or competing objectives | `evolve` or a bounded global `minimize` method | Best candidate, search budget, seed and Pareto samples when requested |

## Work through an example

- [Local and Constrained Optimisation](penta-help://topic/PENTA-optimisation-local-and-constrained) solves Rosenbrock's problem and checks an active inequality independently.
- [Least Squares, Robust Fits and ODE Data](penta-help://topic/PENTA-optimisation-fitting) fits a line, tests a robust loss and recovers the parameters of a decay model.
- [Bounded Global and Evolutionary Searches](penta-help://topic/PENTA-optimisation-global-and-evolution) combines a seeded population search with local refinement and computes a Pareto set.

## Read a result

Inspect the result status alongside each computed number. Check feasible points by evaluating the constraints at the returned coordinates. Compare fitted values and residuals against observations before interpreting parameters. Record bounds, seeds, starting points and evaluation budgets so you can reproduce a search. Use `OutputFcn` for progress monitoring on supported solvers and keep numerical callbacks focused on the objective, constraints or model.

Open `examples/optimization-and-control/optimization/main.p`, `examples/inference-and-experiment-design/least-squares/main.p`, or `examples/optimization-and-control/iteration-callbacks/main.p` for longer runnable examples. See `specs/research_v0_2.txt` for solver options, result fields and stopping criteria.
)HELP")},
 {"PENTA-optimisation-local-and-constrained","Local and Constrained Optimisation","Toolboxes · Optimisation · Objective functions and feasible sets",QStringLiteral(R"HELP(
## Find a local minimum

Rosenbrock's objective has a narrow curved valley ending at \((1,1)\). Both squared terms vanish there. Start from \((-1.2,1)\) and use the derivative of the checked native objective.

```p
native function real rosenbrock(real x, real y) {
    return (1.0-x)*(1.0-x) + 100.0*(y-x*x)*(y-x*x);
}
record fit = minimize(rosenbrock, [-1.2,1.0],
    options(algorithm="lbfgs", jacobian="analytic", max_evaluations=2000));
display("Minimum point and objective", fit.x, fit.objective);
display("Stopping status", fit.status);
assert(fit.converged && norm(fit.x-[1,1]) < 1.0e-5);
```

The point should be close to \([1,1]\) and the objective close to zero. The two leading callback arguments follow the order of the entries in the starting vector. Use \(\left\Vert x-x_*\right\Vert\) to compare the point with a known target and use the returned objective when no exact minimizer is available.

## Enforce an equality and an inequality

Minimize the squared distance to \((2,2)\) subject to \(x=y\) and \(x+y\le 1\). The solution on the feasible line is \((0.5,0.5)\). Studio interprets an inequality callback as \(c(x)\le 0\) and an equality callback as \(h(x)=0\).

```p
native function real squared_distance(real x, real y) {
    return (x-2.0)*(x-2.0) + (y-2.0)*(y-2.0);
}
native function real sum_limit(real x, real y) {
    return x+y-1.0;
}
native function real equal_coordinates(real x, real y) {
    return x-y;
}

record fit = minimize(squared_distance, [0,0],
    options(algorithm="slsqp", inequality=sum_limit, equality=equal_coordinates,
        lower=[-3,-3], upper=[3,3]));
real inequality_value = fit.x(1)+fit.x(2)-1.0;
real equality_value = fit.x(1)-fit.x(2);
display("Feasible point", fit.x);
display("Inequality and equality values", inequality_value, equality_value);
assert(fit.converged && fit.feasible && norm(fit.x-[0.5,0.5]) < 1.0e-6);
assert(inequality_value <= 1.0e-6 && abs(equality_value) < 1.0e-6);
```

Both boundary residuals should be near zero. Inspect `fit.constraint_violation` and `fit.feasible` before interpreting the objective as a constrained solution.

## Diagnose a run

- Use smooth objectives with derivative-based methods such as L-BFGS and SLSQP. For smooth bounded problems with derivatives unavailable, try BOBYQA. Nelder–Mead is a derivative-free local search.
- If a constraint-capable algorithm reports infeasibility, evaluate each callback at the initial and returned points. Check the sign convention and scale constraints expressed in different units.
- If a budget ends the run, inspect the status and history before raising the budget. For a poorly scaled model, rescale parameters so that steps in each coordinate have comparable effects.

For the complete example including a bounded global candidate, open `examples/optimization-and-control/optimization/main.p`. For progress callbacks, open `examples/optimization-and-control/iteration-callbacks/main.p`.

[Optimisation](penta-help://topic/PENTA-optimisation) · [Bounded Global and Evolutionary Searches](penta-help://topic/PENTA-optimisation-global-and-evolution)
)HELP")},
 {"PENTA-optimisation-fitting","Least Squares, Robust Fits and ODE Data","Toolboxes · Optimisation · Estimation and residuals",QStringLiteral(R"HELP(
## Fit a line through observations

The five measured samples follow an approximately linear trend. Fit the intercept and slope. For `curvefit`, put the fit parameters first in the callback signature, then the observed input coordinate.

```p
native function real line_model(real intercept, real slope, real x) {
    return intercept+slope*x;
}
vector xdata = 0:4;
vector ydata = [1.1,2.8,5.1,7.2,8.8];
record fit = curvefit(line_model, [0,0], xdata, ydata,
    options(method="lm", jacobian="analytic", covariance=1));
display("Intercept and slope", fit.x);
display("Weighted residual norm", fit.weighted_residual_norm);
display("Usable local covariance", fit.covariance_valid);
assert(fit.converged && norm(fit.x-[1.04,1.98]) < 1.0e-7);
assert(fit.covariance_valid);
```

The least-squares solution is an intercept of \(1.04\) and a slope of \(1.98\). Inspect `fit.fitted` and `fit.residuals` to see where the line agrees with the observations. The covariance describes local uncertainty under the reported assumptions. Parameter uniqueness and identifiability need separate checks. If the experiment naturally provides residuals, use `lsqfit` or `lsqnonlin` with a residual callback.

## Reduce the influence of an outlier

Four values cluster at \(1\) and the fifth is \(100\). Use a constant model with Huber loss and a transition scale of \(1\) in residual units.

```p
native function real constant_model(real location, real x) {
    return location;
}
vector xdata = 0:4;
vector readings = [1,1,1,1,100];
record robust = curvefit(constant_model, 0.0, xdata, readings,
    options(loss="huber", loss_scale=1.0));
display("Huber location", robust.x);
assert(robust.converged && abs(robust.x-1.25) < 1.0e-5);
```

The robust location is \(1.25\). At that point the four small residuals balance the bounded influence of the outlier. Choose the loss scale from the uncertainty in your measurements and report the loss with the fit.

## Estimate a decay rate and initial state

Use nonuniform observation times from \(y(t)=2\exp(-0.7t)\). Bind the ODE parameter by name and ask `odefit` to estimate both that parameter and the initial state.

```p
ode decay(t,real y;real rate) {
    y' = -rate*y;
}
vector times = [0,0.13,0.45,0.9,1.4,2.0];
matrix observations = (2.0*exp(-0.7*times))';
record fit = odefit(decay, 1.0, times, observations,
    options(parameters=options(rate=0.2), fit_parameters="rate", fit_initial=1,
        lower=[0.01,0.1], upper=[3.0,5.0], integrator="bdf",
        jacobian="analytic", rtol=1e-10, atol=1e-12));
display("Estimated rate and starting value", fit.parameters.rate, fit.initial);
display("Data residual norm", fit.residual_norm);
assert(fit.converged && abs(fit.parameters.rate-0.7) < 1.0e-6);
assert(abs(fit.initial-2.0) < 1.0e-6);
```

The observations are one column with a row per sample time. This fit estimates `rate` first and the initial state second, so the bounds follow the same order. The solver integrates the parameter and initial-state sensitivities along with the solution for the analytic fit Jacobian. When a fit is unstable, inspect the residuals at the exact observation times, refine the integration tolerances and try several physically meaningful initial guesses.

## Further examples

Open `examples/inference-and-experiment-design/least-squares/main.p` for residual and cost plots or `examples/inference-and-experiment-design/least-squares/ode_fit.p` to plot the fitted trajectory. See `specs/research_v0_2.txt` for observation weights, covariance and fit options.

[Optimisation](penta-help://topic/PENTA-optimisation) · [Ordinary Differential Equations](penta-help://topic/PENTA-ode)
)HELP")},
 {"PENTA-optimisation-global-and-evolution","Bounded Global and Evolutionary Searches","Toolboxes · Optimisation · Seeded searches and Pareto trade-offs",QStringLiteral(R"HELP(
## Search a box and refine the best point

Start with a bounded two-dimensional objective with known minimum \((0.25,-0.5)\). A seeded population search finds a candidate. A separate local run refines the candidate, with a stopping status of its own.

```p
native function real quadratic_bowl(real x, real y) {
    return (x-0.25)*(x-0.25) + (y+0.5)*(y+0.5);
}
record candidate = evolve(quadratic_bowl, [0.9,0.8],
    options(algorithm="jde", lower=-1.0, upper=1.0, seed=42,
        population=24, max_generations=80));
assert(candidate.objective < 1.0e-4);

record refined = minimize(quadratic_bowl, candidate.x,
    options(algorithm="lbfgs", lower=-1.0, upper=1.0, jacobian="analytic"));
display("Evolutionary candidate and search status", candidate.x, candidate.status);
display("Local refinement and objective", refined.x, refined.objective);
assert(refined.converged && norm(refined.x-[0.25,-0.5]) < 1.0e-6);
```

The candidate should have an objective below \(10^{-4}\) and the refined point should be close to \([0.25,-0.5]\). The exact answer here comes from the known quadratic. For an unknown problem, compare independently seeded runs and use a mathematical certificate when you need to establish a global minimum.

## Find a trade-off between two objectives

Minimize \(x^2\) and \((x-2)^2\) together for \(x\in[0,2]\). Moving towards one endpoint improves one objective and worsens the other. A Pareto set contains points for which an improvement in either objective requires a trade-off.

```p
native function [real first, real second] two_objectives(real x) {
    return x*x, (x-2.0)*(x-2.0);
}
record front = evolve(two_objectives, 1.0,
    options(algorithm="nsga2", lower=0.0, upper=2.0, seed=42,
        population=24, max_generations=35));
display("Sampled Pareto points", size(front.pareto_f,1));
display("Search status", front.status);
assert(size(front.pareto_f,2) == 2 && size(front.pareto_f,1) >= 12);
```

The result contains a collection of nondominated samples with one objective per column. In Studio, use `plot(front.pareto_f(:,1),front.pareto_f(:,2))` to inspect their objective-space trade-off. Change the seed or population size to see how the sampled points cover the same continuous front.

## Diagnose a search

- Specify finite bounds and inspect their physical meaning. A best point near a bound may indicate a genuine boundary solution or a range that needs further investigation.
- Record the seed, population, generation or evaluation budget and returned status. A completed budget yields the best candidate found within that search.
- Choose the objectives and their units before comparing solutions. For a multiobjective result, examine each coordinate alongside the objective values and any constraints.

Open `examples/optimization-and-control/evolutionary-optimization/main.p` for jDE, iDE, CMA-ES, a genetic algorithm and an NSGA-II figure. See `specs/evolution_v0_2.txt` for search options and result fields.

[Optimisation](penta-help://topic/PENTA-optimisation) · [Local and Constrained Optimisation](penta-help://topic/PENTA-optimisation-local-and-constrained)
)HELP")},

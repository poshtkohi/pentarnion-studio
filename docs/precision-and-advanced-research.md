# Precision and advanced research in Studio

This development build extends Studio's optional symbolic workflow module and the existing discovery and continuation routines. Programs, worksheets, the Command Window and `penta-run` use the same checked operations.

## Milestone coverage

The [research operation capability matrix](research-operation-capabilities.md)
records current supported inputs, backends and evidence by operation. The
milestone table below describes the earlier development build.

| Milestone | Implemented scope | Remaining work |
| --- | --- | --- |
| M0 Numerical domains | Explicit binary64, exact rational symbolic, MPFR point and Arb enclosure contracts described below. The existing provider worker and local build were inspected. | A first-class runtime and execution ABI for all these domains. |
| M1 Exact and higher-precision arithmetic | Exact integer/rational computation within a 16,384-bit coefficient budget. Exact decimal-text and binary64 conversions, lossless MPFR/MPC real and complex point coefficients, explicit 2–1000 digit evaluation, exact quadratic-field arithmetic and polynomial division, dense real MPFR linear solves, and bounded nonstiff MPFR ODE, tangent, and finite-time QR integration. | Separate first-class numeric storage and unrestricted mixed-domain promotion, general exact algebraic fields, stiff and direct complex ODE integration, and broader numerical kernel coverage. |
| M2 Parameter cases | Native scalar linear and quadratic cases, bounded polynomial matrix rank/nullspace cases with exact specialization, and diagonal first-integral families. | General parametric nonlinear elimination, complete multivariate guard feasibility, tested comprehensive Gröbner and real QE providers, and verified region plots. |
| M3 Certified equilibria | Arb box exclusion and Krawczyk uniqueness for exact autonomous rational fields in up to four coordinates. The report retains subdivision coverage. Exact positive definiteness of a supplied Lyapunov matrix and interval negative definiteness of the resulting derivative form give sufficient local stability evidence. | Wider coefficient domains, automatic Lyapunov matrix search, and certified periodic or global dynamics. |
| M4 Integrability and symmetry | Bounded commuting polynomial field search, fixed-cofactor Darboux families, automatic bounded homogeneous rational integrals for planar quadratic fields, and exact verification of supplied rational auxiliary trajectories with initial data. | General nonhomogeneous and higher-dimensional Darboux solving, automatic Jacobi ansatz construction, and general model-parameter integrability. |
| M5 Search and diagnostics | Complete joint parameter rows in the existing parallel scheduler, with replay and checkpoints. Seeded Latin hypercube sampling and exact rational dependencies of lowered algebra-word dictionaries. Deterministic refinement of labelled designs preserves candidate and parent identities for replay and uses the existing parallel discovery path. | Automatic regime inference, broad trajectory observables, and a dedicated graphical workflow. |
| M6 Hopf and continuation | Binary64 Hopf first Lyapunov coefficient, qualification of criticality, optional periodic shooting and Floquet diagnostics, bounded two-parameter fold/Hopf continuation, branch plotting, and continuation from a persisted accepted-batch checkpoint with the stored tangent and adaptive next step. | Higher-precision criticality, restoration inside an in-flight corrector, codimension-two analysis and branch switching. |
| M7 Identification and equivalence | Exact rational relations between bracketed dictionary columns, supplied affine-flow certificates, and bounded exact search over coordinate permutations and optional sign reflections with positive constant time rescaling. Integral word fitting accepts aligned affine dictionary columns for multiple observed trajectories, reports numerical and supplied structural rank, and checks observed increments on held-out paths. | Automatic model discovery directly from raw trajectories, held-out predictive simulation, and automatic duplicate grouping. |
| M8 Chart clocks and compactification | Positive physical-clock transformation on tested regular square charts, with the physical clock retained as a state. Exact directional compactification of autonomous real rational-coefficient polynomials, with chart overlap, physical-clock conversion, finite and infinite physical escape for supported monomial examples, and up to five dimensions. | General escape-time reconstruction and compactification outside the supported polynomial domains. |
| M9 Follow-on work | Outside the requested implementation scope. | Formal deformations, Poisson discovery, holonomic continuation, extended validated dynamics and normal forms. |

## Domain and execution rules

- Ordinary `integer`, `real`, `complex`, matrices and the numerical solvers keep the established machine arithmetic. Ordinary integer division keeps its existing semantics.
- `symexact("0.1")` constructs exactly one tenth. `exactbinary(0.1)` constructs the exact rational stored by the binary64 value. Exact integers and canonical reduced rationals are exposed through the symbolic scalar and matrix types. This path is bounded and signals a resource limit if the coefficient budget is exceeded. Small-rational fitting from approximate observations remains separate work.
- `vpa(expression, digits[, options(...)])` evaluates closed real expressions, selected matrices and real algebra coefficients with MPFR. Complex scalar formulas use GNU MPC when enabled. In closed source use `I`, for example `vpa("sqrt(-4)+0*I",100)`. Quoted source and available exact formulas preserve input digits. Existing real variables enter as their actual binary64 values. Bindings may use exact source strings such as `options(x="1/3")`. Larger working precision cannot restore information already discarded. `evalf` still explicitly converts to the ordinary numeric domain.
- Each MPFR operation sets its own precision and rounds to nearest with ties to even. A stored node carries its binary significand, base-two exponent and bit precision. The symbolic workspace format preserves that source and its precision metadata. Binary64 model and residual ABIs retain their original cache identities. The new symbolic point path uses no compiled model cache and leaves the abstract algebra identity independent of the precision.
- Symbolic arithmetic remains exact where supported. Operations on approximate coefficients can build symbolic expressions. Evaluate those explicitly with `vpa` to perform the point calculation at a selected precision. A point approximation establishes no certified enclosure or exact identity.
- Research reports preserve execution, coverage and evidence separately. A local equilibrium certificate concerns the given region. A partially resolved cover keeps its unresolved leaves. The local stability test uses a sufficient Lyapunov inequality and reports inconclusive boxes as such.

## Try the workflows

Open the projects `precision-and-certified-dynamics`, `exact-parameter-cases-and-flows`, `exact-bracketed-word-dictionaries` and `bifurcation-point-refinement` from the examples directory. The first project includes both program and worksheet forms of a Pentarnion scalar-slice workflow. It compares three joint parameter rows, replays a trajectory, refines an equilibrium using MPFR, certifies a rational box using Arb, records the compactification and exports a reproducible figure and archive.

Start a bounded point refinement with `sympoly("mp_refine_root", x^2-2, x, options(initial=1, digits=100, tolerance="1e-75"))` after declaring `syms x real;`. The residual and Newton correction use the selected working precision. The result is a candidate for the exact-box operation `sympoly("certify_equilibrium", F, x, options(lower=symexact("1.4142"), upper=symexact("1.4143"), bits=192))`.

Use `searchrows([-1,0],[1,2],options(samples=16,seed=42))` to produce complete, stratified joint rows. Pass that matrix as `options(parameter_rows=design)` to `discoverplan` or `discover`. Order columns by the model's declared parameter coordinates. This replicates each row only for explicitly supplied initial conditions and gamma values.

To start a directional compactification, declare four real symbols and use `sympoly("compactify", x^2, [x;z;t;tau], options(initial=2))`. The physical-coordinate chart is open at `z=0`. The regular extension records the boundary separately and reports an exact elapsed physical time of one half.

For a regular square chart, use `symtransform(model, chart, options(clock_rate=rho, time=tau))`. The clock rate is restricted to the recorded positive domain. Time and periods in the transformed system refer to its independent variable `tau` until the physical clock is reconstructed.

## Further multiprecision examples

The **Complex multiprecision and MPFR ODEs** project contains checked script and worksheet pairs. `mpodesolve(model, initial, sample_times, options(...))` accepts a checked real-coordinate ODE or symbolic model. Use exact source strings for parameter values and tolerances where their decimal digits matter. Time, coefficients, states, tolerances, and optional tangent matrices stay at the requested working precision. The nonstiff extrapolation method uses an embedded local error estimate, and its QR rates describe the supplied finite physical time interval. Terminal states, incomplete histories, and local error availability have distinct status fields.

Supply rank-one `bigint`, `rational` or `mpreal` tensors for initial values and sample times. With a dedicated precision scalar or tensor input, the default working precision is at least 50 digits and at least the highest stored point precision in these inputs. An explicit `digits` setting controls solver precision. The MPFR solver uses round-to-nearest and reads the stored points directly.

A tensor input enables `mpreal` outputs alongside the original symbolic matrices. Set `tensor_outputs=1` to request them for other inputs or `tensor_outputs=0` to omit them. Read `t_tensor(sample)` and `values_tensor(sample,state)` when `has_tensor_values` is true. Optional `tangent_tensor(sample,row,column)` and `growth_rates_tensor(state)` have their own availability flags. The growth rates describe the last sampled elapsed time. A partial result retains the samples that were reached. The [precision tensor ODE example](../examples/ordinary-differential-equations/multiprecision-tensor-ode) checks a time interval smaller than a binary64 clock can resolve and a nonsymmetric tangent matrix.

`mplinsolve(A,B,digits)` uses complete pivoting and reports numerical rank, input residuals, and reciprocal condition estimates.
Rank-one or rank-two dedicated precision tensors can supply both real and complex inputs. Check `has_tensor_outputs` before using the returned `value_tensor`. Complex solves use the real block infinity norm for diagnostics. At insufficient precision the result may be a candidate or an unavailable solution. The inference is numerical. The exact quadratic-field examples demonstrate arithmetic and division with an explicit embedding in \(\mathbb Q(\sqrt d)\).

Studio runs its native symbolic engine in C++. Existing `symadvanced` calls
without a native implementation report `unavailable_provider`. MATLAB and
Python source export generate standalone target bundles.

## Local build

Enable `PENTA_BUILD_SYMBOLIC_WORKFLOW` and set `PENTA_MPFR_ROOT` to a matching MPFR/GMP SDK and `PENTA_FLINT_ROOT` to a FLINT 3 SDK. The Windows project-local UCRT64 dependency directory provides MPFR and GMP. Set `PENTA_MPC_ROOT` to an ABI-compatible GNU MPC SDK to enable complex multiprecision. The local Windows development configuration uses `C:/msys64/ucrt64` for MPC. The symbolic workflow is a lazy module, and each optional backend is configured separately. The existing compiler and runtime pins apply. Build the usual Studio and CLI targets with CMake/Ninja. To run an example with figures headlessly, pass `--headless-figures` to `penta-run`. Run the combined example from a writable project folder because it exports an archive and PNG.

- [GNU MPFR arithmetic and exact binary conversions](https://www.mpfr.org/mpfr-current/mpfr.html)
- [FLINT ball arithmetic](https://flintlib.org/doc/guide/types/ball-arithmetic.html)
- [Krawczyk-style inclusion and validated solutions](https://www.tuhh.de/ti3/paper/rump/Ru94.pdf)

Code::Blocks navigation projects can be regenerated with `cmake -P tools/generate-codeblocks.cmake`. The MSYS2 lock resolver runs in PowerShell. The Linux MFEM extraction and Pagmo patch stages use CMake.

## Initial Windows verification

- Built the Studio executable, CLI, optional symbolic workflow DLL and focused test targets with the project-local UCRT64 SDK and the existing FLINT 3 SDK.
- All 18 selected Windows CTest suites passed, including exact polynomials, Arb certificates, symbolic language, discovery, continuation, and offscreen worksheet and desktop regressions. The pinned offline provider passed all 13 worker tests. A separate compiler syntax check exercised the scalar source with MPFR disabled.
- Seven program and worksheet example pairs completed headlessly and produced byte-identical paired transcripts. The combined run used 100 working digits for Newton refinement and verified a unique, locally exponentially stable equilibrium on [1.4142, 1.4143]. Studio reported a valid integrity hash when reopening the exported research archive.
- The bounded benchmark used 96 independent scalar ODEs with an already compiled callback and identical retained final states. Across five runs, median solver time was 3.81 ms with one worker and 2.53 ms with two. These times describe this local short-run workload.
- Linux and interactive desktop performance are outside this verification run.

## Native Windows verification

The Windows Studio and CLI were rebuilt after removing the interpreter launcher and its worker. The checked export suite covers MATLAB and Python bundle generation.

- All 29 selected Windows regression suites passed, including the native Linux packaging contract, checked code export, MPFR and MPC arithmetic, ODE time and tangents, dense solves, exact quadratic fields, conditional polynomial matrices, Arb certificates, native continuation checkpoints, adaptive rows, word fitting, and offscreen worksheets.
- Eleven new program and worksheet pairs and the Jacobi example pair completed with the runtime search path limited to the Studio deployment and Windows system folders. An import-table audit found no Python imports across 396 Windows binaries. Examples recover a complex contribution of order 10 to the minus 150, preserve a physical time increment of 10 to the minus 12 around 10 to the 30, and retain exact radical coefficients while lowering an ordered Pentarnion product.
- The resumed two-parameter fold matches the equivalent uninterrupted accepted branch. The word fit recovers the planted coefficients 2 and minus 3, with a held-out observed-increment RMS of approximately 9.16 times 10 to the minus 16.
- Code::Blocks generation matches the previous generator after normalizing line endings. The native MSYS2 resolver matches all 99 packages in the pinned lock. Pagmo and MFEM staging passed controlled archive/header fixture tests. The N-D suite uses a native direct DFT reference for the axis-2 case.

Broader integration, transforms and equation solving supplied by the retired backend still need native implementations. The Linux C++ packager passed contract fixtures on Windows. Actual ELF relocation remains to be tested on Linux. The pinned Windows developer SDK retains upstream components for GDB and VTK, including their interpreter files. The Studio application and its local deployment use the native runtime. On Linux, use an installed compatible PETSc SDK for the optional PETSc module.

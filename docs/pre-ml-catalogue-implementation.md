# Pre-ML catalogue implementation

These operations use native code and share the same checked entry points
in programs, worksheets and headless execution. The scopes below describe
the operations delivered for each release. See [Native research operation capabilities](research-operation-capabilities.md) for supported inputs, backends and evidence by operation.

| Release | Delivered scope | Catalogue work still open |
| --- | --- | --- |
| A · exact and multiprecision foundations | Dedicated exact integer, rational and Gaussian rational entries, declared algebraic number-field tensors, real and complex point tensors, weighted statistics, stiff precision Radau through 16 real or eight complex states with clock-dependent mass matrices, sparse and matrix-free GMRES and BiCGSTAB, verified composita through degree 32, exact bivariate and trivariate rational feasibility within defined projection bounds, rank charts with open parameter intervals and containing-field specialization, complex entire matrix functions through mixed third derivatives, and symmetric or selected differential tensors and contractions through order 256. [Release A](pre-ml-release-a.md) | Coverage limits include general coupled semialgebraic problems outside the supported projection classes, broader solver and callback domains, and matrix and tensor operations outside the documented dimensions and work budgets. |
| B · algebraic classification | Verified rational factorization, square-free decomposition and GCD. Exact one-parameter quadratic and cubic root partitions with degree drops, repeated roots, poles and verified samples. Certificates for supplied maps between exact rational algebras, signed-permutation search and complete rational isomorphism classification for unital two-dimensional tables. Exact polynomial syzygies, fully bracketed word spaces and quotients by supplied identity spans, certified coordinate subspaces and exact closure equations on pivot charts, second-order associative deformation certificates, verified regular chains and monic toric towers, including certified torsion-free, cyclic and noncyclic Laurent lattice quotients, verified separated monic primary decomposition via coprime residue fields, certified ideal arithmetic, elimination, saturation and finite and separated positive-dimensional primary decomposition over prime fields, exact rational univariate and multivariate principal primary decomposition, verified lexicographic shape-position classification and primary decomposition, finite rational polynomial radicals with real and complex point counts, and primary decomposition for bounded multigenerator finite rational quotients and positive-dimensional ideals resolved by verified factors, saturation, localized graph charts, and finite generic fibres with exceptional components, certified primitive principal fibres beyond quotient-enumeration bounds, and sparse cyclic and noncyclic certificates for finite quotient dimension up to 32, with a square-free elimination and saturation route for larger generic nilpotent thickenings whose reduced support fits the enumeration limit, and exact sparse idempotent lifting from reduced quotients with shared algebraic residue fields, and exact coordinate-factor splitting for oversized generic fibres. Release B adds verified ideals over number fields and finite extensions, interacting positive-dimensional prime-field charts, rational polynomial prime covers and translated chains, real quantifier projections, and full GL(Q) isomorphism certificates for the supported monogenic classes. | Arbitrary positive-dimensional primary decomposition and general regular-chain construction outside the certified classes, unrestricted real parameter decompositions, and basis-change classification for general multiplication tables. |
| C · differential structure | Exact constant-coefficient input-output relations for polynomial observations and verified Gauss and rational generalized hypergeometric power-series recurrences with resonant parameter cases. Exact ordered composition, application and formal adjunction of scalar polynomial differential operators, plus annihilators for sums, products, derivatives, antiderivatives and polynomial pullbacks of their solutions. Exact Taylor coefficients for polynomial initial-value problems, operator-to-series recurrence conversion and independent exact holdout checks for reconstructed recurrences, exact rational ansatz synthesis and planar integrating factors, and scalar Fuchsian monodromy and matrix continuation with commuting residues and nilpotent winding sums on closed polygonal paths, exact finite input-output jet elimination on clock-dependent and autonomous models and supplied invariant branches, exact affine invariant-chart reduction and finite IVP constraint and measured-jet compatibility, rational differential identifiability for autonomous, timed and independently driven systems, verified localized differential prime decomposition for supported rational ODEs with multiple constraints and an optional clock, joint differential invariance under independent drift and rational control fields, exact first-jet decomposition and higher-index polynomial or guarded rational jet graphs for square and rectangular DAEs, plus mixed-rank singular strata certified by exact polynomial regular branch extensions or persistent jet graphs, and rank-deficient affine blocks with independently free smooth velocity controls, exact Poisson tensor, Hamiltonian and Casimir checks, and Poisson tensor reconstruction for constant skew and fixed-Casimir families, bounded-degree Casimir potential discovery in three dimensions and all planar polynomial skew tensors. The Release C additions below cover derivative jet normal forms, invariant branch discovery, finite-jet rank strata for singular DAEs, global trajectory tests with constrained inputs, joint Poisson potential and multiplier search, polynomial integrability and point symmetries, complex special-function enclosures, ramified series, ordered operator factorization, and validated noncommuting matrix transport. The follow-up adds scalar separant splitting, multivariate radical-cover verification, local singular DAE lifting, implicit known-input laws and certified regular singular endpoint connections. [Further Stage C extensions](#rank-deficient-charts-higher-order-factors-and-stokes-data) cover free-rate charts, exact real parameter projections, Poisson blocks, Newton refinements in embedded fields, exterior-power factors, Jordan endpoints and triangular Stokes systems. | Differential branches with no certified finite-jet chart after compatibility projection, real feasibility and nonlinear Poisson synthesis outside the verified classes, and Newton refinements requiring a new coefficient field. Operator factorization beyond the verified Fuchsian and exterior-power classes, and irregular systems outside the certified triangular Borel and common-decay sector models. |
| D · dynamics and certificates | Scalar interval certificates for selected real expressions and validated proper real quadrature and improper rational half-line integrals, affine linear flow bounds and certified local nonlinear real flow enclosures. Exact Lyapunov solves and Hurwitz classification for small rational matrices, common quadratic Lyapunov certificates for finite vertex families, regional polynomial Lyapunov witness verification and a finite diagonal certificate search, certified rectangular trapping regions and annular planar periodic orbits and supplied embedded periodic curves in three to six real polynomial states, validated planar periodic orbit discovery and adaptive affine-section search over a bounded period box in three to six states, including least-period certificates, automatic coordinate sections, validated discovery from wide-region numerical probes, regional containment and crossing identity checks, exhaustive all-space classification of rational affine-linear fields with verified resonances and of exact radial polynomial oscillators with polynomial angular rates, radial hyperbolic lifts, and verified global polynomial conjugacies, whole-box periodic exclusion and exact global or closed-box weak Lyapunov exclusion with zero-drift stationarity proofs, exact local planar Hopf certification at rational candidates, verification of exact homoclinic and heteroclinic paths and discovery of signed heteroclinic segments between supplied rational equilibria, exact Sylvester, Riccati and state-space certificate operations, a small strictly convex quadratic program solver, exact affine semidefinite witness verification and complete one-variable affine semidefinite optimization, univariate quartic sum-of-squares certificates, and two-point and selected multipoint nonlinear ODE boundary-value solving by shooting or adaptive collocation. | See [Stage D](#stage-d-validated-dynamics-and-certificates) for the later flow, automatic-window, connection, bifurcation, escape, multiprecision BVP and SOS extensions. General all-space nonlinear orbit searches, arbitrary connection or center-manifold discovery, rigorous multiprecision BVP continuation and unconstrained nonrational cone certification remain outside the verified classes. |
| E · geometry, inference and physical modelling | Exact rational metric curvature, geodesic flow, rational charts and parallel transport, higher-order Euler–Lagrange and holonomic action certificates, exact dimensional modelling and shared uncertain rational scales, exact and enclosed nonlinear dependent-input Shapley effects, protocol and schedule design, and native Bayesian inference including Hamiltonian Monte Carlo and noncentred correlated hierarchical Gaussian models. | See [Stage E](#stage-e-geometry-inference-and-physical-modelling) for supported inputs and limits. |
| F · model classes and scale | Certified retarded and neutral propagation for guarded rational and elementary models, factor-free contact jets, coupled vector and algebra-valued Itô integration, certified cubic tetrahedral reaction–diffusion, Raviart–Thomas vector flux and sparse structure-preserving reduction of conservative finite-volume diffusion models. | See [Stage F](#stage-f-extensions) for supported models and certificate limits. |

## A. Exact and multiprecision foundations

- [Entire multiprecision matrix functions](multiprecision-entire-matrix-functions.md)
  preserve Jordan coupling, support singular phi1 exponential steps and give the
  first and mixed second Fréchet derivatives of the exponential with noncommuting directions.
  Additional phi functions and trigonometric derivatives use the same refinement check.
  [Entire-function derivatives program and worksheet](../examples/linear-algebra-and-tensors/entire-matrix-functions-and-derivatives)
  [Mixed derivative program and worksheet](../examples/precision-arithmetic/multiprecision-mixed-exponential-sensitivity)

- [MPFR and MPC parameter sensitivities](multiprecision-ode-parameter-sensitivity.md)
  integrate the analytic variational equations for bound parameters in real
  or interleaved complex-coordinate ODEs, including constant mass problems.
- [Multiprecision sparse conjugate gradients](multiprecision-sparse-cg.md)
  use native MPFR with an independently recomputed residual and an exact
  diagonal-dominance check for the supported symmetric storage.

## B. Algebraic classification

### Release B additions

| Item | Implemented capability |
| --- | --- |
| B1 · Coefficient fields | Certified reduced Gröbner bases, normal forms, elimination, saturation and intersection over rational number fields and finite extensions of prime fields. Univariate operations include GCD, resultant, square-free decomposition and irreducible factorization over finite extensions. [Exact extension-field ideals](exact-extension-field-ideals.md) |
| B2 · Positive-dimensional ideals over prime fields | Interacting ideals can use exact linear graph charts, open and closed saturation splits, and verified intersections. A principal irreducible factor with a certified power gives a primary leaf. Nilpotent powers and radicals remain separate in the report. [Prime-field decomposition](release-b-primary-decomposition.md#interacting-positive-dimensional-ideals-over-prime-fields) |
| B3 · Rational primary decomposition and regular chains | Exact elimination computes kernels of supplied polynomial maps and verifies a complete prime cover by intersection. Translated monomial staircases produce checked regular chains while retaining primary multiplicities. [Rational decomposition](release-b-primary-decomposition.md#polynomial-prime-covers-over-the-rationals) |
| B4 · Real parameter regions | Exact real quantifier elimination over the supported bivariate and ordered trivariate polynomial classes. Projection onto one or two coordinates retains certified boundaries, connected components when closure adjacency is proved, and numerical display data derived from exact samples. [Quantified parameter regions](quantified-real-parameter-regions.md) |
| B5 · Algebra isomorphisms and deformation loci | Full rational basis changes with explicit certificates for supported monogenic algebras through dimension eight. The same class gives computable automorphisms. An affine or quadratic multiplication family has exact one-parameter associativity, commutativity and fixed-unit loci. [Rational isomorphisms and multiplication families](split-monogenic-and-parameter-structure.md) · [Quadratic residue fields](quadratic-residue-field-isomorphisms.md) |

The exact outcomes apply to the stated coefficient, input and work domains.
A general unresolved ideal, projected region, or structure outside those
domains retains a partial or unresolved result. Only verified
obstructions certify absence.

### Earlier verified Release B operations

- [Regular chains](regular-chain-decomposition.md) verify triangular
  saturation and initial regularity. [Monic toric prime
  towers](monic-toric-primary-decomposition.md) use a checked injective
  parametrization. [Prime-field elimination and
  saturation](prime-field-elimination-saturation.md) retain exact
  coefficient certificates over the declared prime field.

- [Exact polynomial syzygies](exact-polynomial-syzygies.md) recover and
  verify a generating set of coefficient relations between ideal generators.
- [Multilinear word spaces](multilinear-word-quotient.md) enumerate bracketed
  words and form the quotient by a supplied exact identity span.
- [Coordinate subalgebras and ideals](coordinate-algebra-spaces.md) enumerate
  closed coordinate subspaces. [Exact pivot charts](exact-subspace-charts.md)
  retain closure equations for continuous families.
- [Associative deformations](associative-deformation.md) find an exact
  second-order correction or verify a rational obstruction.

- <code>sympoly("ideal_decompose",F,X)</code> computes primary components
  for a bounded finite rational quotient without requiring shape position.
  It also verifies monomial decompositions, including embedded components,
  and lifts selected triangular substitutions. Read `complete` to distinguish
  a complete decomposition from an unresolved case.
  [Finite, monomial and triangular cases](multigenerator-ideal-decomposition.md)
  [Factor, saturation and localized chart splits](positive-dimensional-primary-decomposition.md)
  [Generic-fibre and exceptional-component contract](generic-fibre-primary-decomposition.md)
  [Generic-fibre program and worksheet](../examples/symbolic-polynomials-and-ideals/generic-fibre-primary-decomposition)
  [Primitive principal fibres with wider bases](../examples/symbolic-polynomials-and-ideals/wide-generic-primary-decomposition)
  [Monic Laurent towers with cyclic or noncyclic torsion](monic-laurent-primary-decomposition.md)
  [Separated monic equations](positive-dimensional-primary-decomposition.md#separated-monic-equations)
  [A 30-dimensional cyclic generic fibre](../examples/symbolic-polynomials-and-ideals/cyclic-generic-fibre-primary-decomposition)
  [A 30-dimensional noncyclic generic fibre](../examples/symbolic-polynomials-and-ideals/noncyclic-generic-fibre-primary-decomposition)
  [Exact coordinate split of a 45-dimensional generic fibre](../examples/symbolic-polynomials-and-ideals/generic-coordinate-factor-split)
  [Finite-quotient program and worksheet](../examples/symbolic-polynomials-and-ideals/multigenerator-ideal-decomposition)
- `sympoly("modular_primary_decompose",...)` handles certified finite
  Frobenius factors and positive-dimensional products with monomial
  primary factors over prime fields.
  [Positive-dimensional program and worksheet](../examples/symbolic-polynomials-and-ideals/positive-dimensional-prime-field-decomposition)
  [Sparse projector lifting for larger finite quotients](../examples/symbolic-polynomials-and-ideals/sparse-finite-primary-decomposition)
  [Positive-dimensional program and worksheet](../examples/symbolic-polynomials-and-ideals/positive-dimensional-primary-decomposition)

- <code>sympoly("principal_primary",F,X)</code> decomposes a rational
  principal ideal into irreducible factor powers and verifies their
  reconstruction. It reports multiplicities and the radical generator.
  [Contract](principal-primary-decomposition.md)
  [Program and worksheet](../examples/symbolic-polynomials-and-ideals/multivariate-principal-primary)

- <code>sympoly("factor",E,[x;y;...])</code> verifies reconstruction over Q.
  Multivariate factorization, GCD and square-free decomposition use
  optional FLINT. The factorization route accepts up to four variables,
  256 input terms and degree 32.
  [Example](../examples/symbolic-polynomials-and-ideals/exact-multivariate-factorization)
- <code>sympoly("quadratic_root_partition",[a;b;c],t)</code> checks real
  parameter cells for <code>a(t)*x^2+b(t)*x+c(t)=0</code>. Source poles,
  algebraic boundaries, finite roots and identically zero equations have
  distinct statuses. Inputs are rational functions of one real parameter.
  [Example](../examples/symbolic-polynomials-and-ideals/symbolic-quadratic-root-partition)
- Quadratic and cubic families with two to four real parameters have disjoint
  polynomial sign regions, with exact rational and algebraic slice witnesses
  and distinct unresolved feasibility status.
  [Contract and examples](multivariate-root-regions.md)
- <code>symstructure("verify_isomorphism",A,B,T)</code> verifies a rational
  map from A to B. Its columns are images of the source basis. The kernel
  checks invertibility, ordered products and unit data. A nonmultiplicative
  map returns an exact product witness.
  [Example](../examples/algebra-and-identities/verify-dual-algebra-isomorphism)

- <code>symstructure("search_isomorphism",A,B,options(scope="signed_permutation",max_nodes=...))</code>
  searches signed coordinate permutations between exact rational tables
  of dimension 1–8. It verifies each returned map and distinguishes
  complete exhaustion of this scope from a search-budget stop.
  [Example](../examples/algebra-and-identities/signed-basis-isomorphism-search)
- [Rational isomorphism in dimension two](rational-unital-2d-isomorphism.md) compares exact trace-zero squares and returns a verified map or a square-class obstruction.

- <code>sympoly("modular_groebner",F,X,options(prime=p))</code> and
  <code>modular_normal_form</code> compute and verify bounded ideal
  operations over a declared prime field. The existing rational
  operations retain their separate semantics.
  [Example](../examples/symbolic-polynomials-and-ideals/prime-field-ideal-normal-form)

- <code>sympoly("primary_univariate",F,x)</code> decomposes a rational
  univariate ideal. It verifies the monic generator against the original
  generators and returns its radical, irreducible primary powers and
  pairwise orthogonal Chinese remainder projectors. Nonconstant primary
  factorization uses optional FLINT.
  [Example](../examples/symbolic-polynomials-and-ideals/univariate-primary-ideal)

- <code>sympoly("shape_position",F,X)</code> verifies a lexicographic
  triangular representation over the rationals in the supplied variable
  order. It reports distinct real and complex solution counts when the
  parameter polynomial is within the square-free and Sturm budget.
  [Scope and result format](lexicographic-shape-position.md)

- <code>sympoly("zero_dimensional_radical",F,X)</code> verifies the radical
  of a bounded finite rational polynomial ideal through its quotient
  trace form. It counts real, complex and optionally sign-conditioned
  real points. [Scope](finite-polynomial-radical.md)
- <code>sympoly("shape_primary_decomposition",F,X)</code> lifts checked
  univariate primary factors through the verified last-coordinate
  shape equations. The report retains CRT idempotents and nilpotence
  indices. [Example](../examples/symbolic-polynomials-and-ideals/exact-shape-primary-decomposition)

## C–E. Differential, stability and scaling workflows

### Release C additions

| Item | Native implementation | Certificate scope |
| --- | --- | --- |
| C1 | `differential_normal_form` with explicit jet rings, orderly and elimination rankings, and certificates in the prolonged input generators | Exact rational polynomial jets up to the declared order |
| C2 | `discover_invariant_branches` with generated candidates and exact cofactor checks | Bounded polynomial search and verification of each invariant hypersurface |
| C3 | `dae_jet_decompose` with singular rank strata, saturated projection, and persistent-rank prolongation | Finite polynomial jets, including implicit highest derivatives |
| C4 | `trajectory_identifiability` with two-copy differential closure and exact global parameter coincidence tests | Explicit rational analytic ODEs and the documented initial domains |
| C5 | `constrained_output_eliminate` and shared input-IVP laws in the trajectory test | Preserved polynomial input constraints and exact finite output-jet elimination |
| C6 | `poisson_synthesize` with simultaneous Casimir and multiplier search | Three-dimensional polynomial tensors formed from a potential gradient and a polynomial multiplier, with a supplied Hamiltonian |
| C7 | `integrability_test`, `search_time_symmetries` and `reduce_integral_level` | Exact generic first-integral rank, bounded polynomial point symmetry bases and regular integral-leaf charts |
| C8 | `special_function_enclosure` with certified complex ball evaluation and parameter derivatives | The listed functions, branch choices and precision bounds |
| C9 | `ramified_series` at zero or infinity with optional rational Newton refinements | Exact formal power, Laurent and Puiseux coefficients for a simple final edge |
| C10 | `operator_factor` and the common-left-multiple closure | Exact ordered division, bounded automatic factor search and least derivative order over the rational function field |
| C11 | `fuchsian_matrix_transport` for noncommuting residues | Validated path-ordered transport along regular polygonal paths, including closed loops |

The operation references give the assumptions and resource limits.

- [Differential jets, DAE strata and invariant branches](polynomial-differential-jets.md)
- [Global trajectory identifiability and constrained inputs](trajectory-identifiability.md)
- [Exact flow structure, series and differential operators](exact-flow-structure-and-series.md)
- [Certified special functions and noncommuting Fuchsian transport](release-c-special-functions-transport.md)

The local Windows release build passed all 627 selected regression tests on
23 November 2026, including eight Release C program and worksheet pairs,
and passed the offscreen startup check. All eight programs also passed
the static checker and their worksheet code cells matched their program code.

### Implicit differential systems and singular endpoints

The updated local Windows build passed 635 selected regression tests,
including the four new program and worksheet pairs and the native
polynomial and complex-enclosure suites. Studio passed the offscreen
startup check. Linux and macOS were outside this verification run.

| Operation | What the certificate establishes |
| --- | --- |
| [`differential_characteristic_decompose`](differential-characteristic-decomposition.md) | Automatically splits ordinary scalar differential-polynomial equations on the highest-derivative separant. The singular branch is lowered in order. |
| [`differential_decompose` with polynomial maps](differential-ideal-decomposition.md#verify-a-polynomial-radical-cover) | Certifies a supplied multivariate prime cover of the stabilized localized radical, including nonreduced seeds. |
| [`dae_analytic_lift`](analytic-dae-lifting.md) | Certifies a local analytic solution through a singular jet using a checked scalar chart or supplied higher-order implicit chart. |
| [Implicit known-input laws](implicit-known-input-laws.md) | Both trajectory identifiability and output elimination use verified implicit derivative graphs, with first differentiated constraints, domain exclusions and optional algebraic rate coordinates. |
| [`fuchsian_singular_connection`](fuchsian-singular-connections.md) | Encloses the connection between two pole-normalized Frobenius bases for noncommuting nonresonant systems and for commuting resonant endpoint blocks. |

### Extended Stage C coverage

The local Windows release build passed all 649 selected regression tests,
including seven new program and worksheet pairs. The program texts passed
the static checker, their worksheet code matched, and offscreen Studio
startup passed.

| Item | New certified operation or search |
| --- | --- |
| C1 | Weighted orderly rankings for finite differential jet rings |
| C2 | Coupled characteristic splitting with exact Jacobian, elimination and persistent-branch certificates |
| C3 | Automatic rational contact charts for supported coupled and higher-order singular DAEs |
| C4 | Exact real sign exclusion on supported coincidence ideals and automatic verified rational ambiguity witnesses |
| C5 | Repeated exact elimination and differentiation of hidden input constraints before certifying a regular input law |
| C6 | Rank-two nonlinear Poisson synthesis in two to six coordinates with optional Hamiltonian discovery |
| C7 | Darboux-product rational invariants, rational point symmetries with a specified denominator, and polynomial-chart reductions |
| C8 | Mixed special-function derivatives, integer-order Bessel extensions and an enclosed nonalgebraic scaled-erfc asymptotic expansion |
| C9 | Automatic Newton refinements through rational multiple roots and exact terminal algebraic coefficient fields |
| C10 | Rational Weyl division, bounded rational-solution factor search and greatest common right divisors with Bézout evidence |
| C11 | Validated logarithmic Frobenius connections for noncommuting resonances at finite regular singular endpoints |

References and paired examples

- [Coupled differential charts](coupled-differential-charts.md)
- [Trajectory identifiability](trajectory-identifiability.md#real-signs-and-automatically-discovered-witnesses) and [hidden input constraints](implicit-known-input-laws.md#hidden-constraints-from-repeated-elimination)
- [Rank-two Poisson synthesis, rational invariants and differential operators](exact-flow-structure-and-series.md)
- [Mixed special functions and automatic Newton branches](mixed-special-functions-and-newton-branches.md)
- [Singular-endpoint Frobenius connections](fuchsian-singular-connections.md)

### Rank-deficient charts, higher-order factors and Stokes data

On 23 November 2026, the local Windows Release build passed all 661 selected
CTest cases in 61.25 seconds. The run included six new program and worksheet
pairs. Each program passed `penta-check` and matched its worksheet's code.
Studio passed the offscreen startup check. This verification used Windows.

| Area | New supported case |
| --- | --- |
| Differential and analytic DAE charts | Lower-rank pivots that determine constrained rates while leaving independent rates free. The differential certificate holds for arbitrary smooth free-rate jets. The analytic lift checks a compatible constant choice through the requested full initial jet. |
| Real trajectory classification | An explicit real parameter projection uses polynomial consequences of unequal-parameter saturation and the strict inequalities together. |
| Nonlinear Poisson tensors | Independent rank-two Poisson blocks synthesize nonlinear tensors of generic rank four or six with a verified Hamiltonian. |
| Newton–Puiseux | Repeated real algebraic leading roots can be refined in the current embedded number field, with exact residual checks. |
| Rational differential operators | Exterior-power search reconstructs higher-order right factors from certified decomposable Wronskians, with exact right division. |
| Jordan endpoints | Exact generalized bases and nilpotent homological inversion certify regular singular connections, including positive integer resonances. |
| Irregular endpoints | Exact Borel residues and complex interval enclosures certify Stokes matrices for block-triangular monomial pullbacks. |

References and examples

- [Rank-deficient coupled differential charts](rank-deficient-coupled-charts.md)
- [Real parameter projections](trajectory-identifiability.md#real-signs-and-automatically-discovered-witnesses)
- [Nonlinear Poisson blocks and exterior-power factors](exact-flow-structure-and-series.md)
- [Refinement in an embedded algebraic number field](algebraic-newton-refinement.md)
- [Jordan Frobenius connections](jordan-frobenius-connections.md) and [irregular Stokes matrices](irregular-stokes-connections.md)

### Hidden constraints, rank-one factors and coupled irregular connections

| Area | Scope of the new verification |
| --- | --- |
| [Hidden constraints and free rates](hidden-constraints-and-free-rates.md) | Exact elimination of control jets under a guarded pivot discovers necessary retained equations. The solver checks the projection, preserves the zero-pivot branch, and retries decomposition. The analytic lift can check and prolong hidden constraints. |
| [Automatic rational first-order factor search](FUCHSIAN_RANK_ONE_FACTORIZATION.md) | For the supported regular-singular class with rational poles, the indicial equations enumerate every rational residue family. Within the work limits, the solver finds an exact right factor or proves absence. An exact exponential gauge can extend the class. |
| [Coupled logarithmic Stokes matrices](coupled-irregular-connections.md) | Lateral connections include logarithmic terms from two interacting couplings and deeper paths with removable internal poles. Reverse orientation is checked by triangular matrix inversion. |
| [Irregular polynomial sector connections](irregular-polynomial-connections.md) | Complex interval quadrature and independent tail bounds enclose two decay-normalized frames for block-triangular systems with nonmonomial exponential modes. The solver detects shared power-map pullbacks. |

Each reference links to paired programs and worksheets.

The Windows Release build passed all 669 selected CTest cases in 62.99 seconds
on 23 November 2026. The four new example pairs passed execution. Their programs
passed static checking and matched their worksheet code. Studio passed the
offscreen startup check.

### Implicit DAE rates, automatic exterior factors and iterated sector transport

On 23 November 2026, the local Windows Release build passed all 675 selected
CTest cases in 62.26 seconds. The suite included all seven new example pairs
from these two Stage C updates. Their programs passed static checking and
matched their worksheet code. Studio passed the offscreen startup check.

- [Automatic implicit DAE rate charts](analytic-dae-lifting.md#automatic-implicit-rate-chart)
  use an exact nonzero rate Jacobian minor to verify a local analytic graph.
  The chart checks contact conditions, the initial jet and every source
  residual. A rank-deficient chart can retain selected free rates.
- [Automatic Fuchsian exterior factorization](AUTOMATIC_FUCHSIAN_EXTERIOR_FACTORIZATION.md)
  uses compound indicial roots to derive gauge families and degree bounds
  for proper right factors. It verifies the Plücker equations and exact
  ordered recomposition. Rational compound roots can occur even when the
  scalar exponents are irrational.
- [Iterated polynomial sector connections](strict-upper-polynomial-connections.md)
  handles general strictly upper-triangular coupling through order eight,
  given two rays with strict decay on every active edge. Validated Taylor
  transport and nilpotent tail estimates enclose all coupling path lengths
  through the supplied matrix.

### Singular branches and automatic irregular normalization

- [Singular DAE rate components](analytic-dae-lifting.md#singular-rate-components)
  derive reduced equations from exact factors or verified ideal
  combinations, then check the original residuals and the requested
  jet on each resulting analytic branch. Distinct continuations through
  an intersecting anchor are kept distinct.
- [First-order factors at algebraic poles](FUCHSIAN_ALGEBRAIC_POLE_FACTORIZATION.md)
  use field norms and an exact trace pairing to recover Galois-equivariant
  indicial residues in the field of each irreducible pole divisor.
  The resulting rational right factors pass exact ordered recomposition.
- [Constant irregular bases](automatic-constant-irregular-normal-forms.md)
  discover and verify a full triangular flag over Gaussian rationals from
  the Laurent coefficient blocks. Compatible decay rays give a certified
  connection in the discovered basis.
- [Polynomial graph gauges](automatic-polynomial-irregular-gauges.md)
  recover nonconstant exact Riccati graph gauges for two-dimensional
  polynomial matrix systems. The certificate checks the transformed
  system and encloses the connection on compatible decay rays.

The Windows Release build passed all 683 selected CTest cases in 73.38
seconds, including the four new program and worksheet pairs above. Studio
passed the offscreen startup check.

### Removable contacts, compound pole fields and primitive gauges

On 23 November 2026, the local Windows Release build passed all 689 selected
CTest cases in 63.21 seconds. All seven new programs passed static checking,
all seven worksheets matched their program code, and both forms executed
successfully. Studio passed the offscreen startup check.

- [Implicit state charts with removable contact factors](analytic-dae-lifting.md#implicit-state-charts-with-removable-contact-factors)
  verify moving branches through a singular rate pivot when the state is
  defined implicitly and the contact factors cancel exactly. The solver
  can separately certify a stationary alternative at the same jet.
- [Higher-order factors at algebraic poles](FUCHSIAN_ALGEBRAIC_EXTERIOR_FACTORIZATION.md)
  extend the exact residue-field search to compound indicial polynomials.
  Studio checks the resulting rational exterior vectors and verifies
  ordered recomposition of every returned right factor.
- [Primitive polynomial normalization](primitive-polynomial-irregular-gauges.md)
  reconstructs unimodular gauges even when both components of the
  invariant vector are nonconstant. The exact identity `AT-T'=TB` is
  checked against the original system before certifying sector transport.

### Stage D validated dynamics and certificates

On 23 November 2026, the local Windows Release build passed all 719 selected
CTest cases in 65.10 seconds. All 15 new programs passed static checking and
matched the code in their worksheets. Both forms executed successfully.
Studio passed the offscreen startup check.

| Item | Implemented workflow and evidence |
| --- | --- |
| D1 | [Validated variational flows](validated-variational-flow.md) enclose initial-state sensitivities for real autonomous or clocked IVPs, including supported elementary analytic fields. [Poincaré derivatives](validated-return-map-derivatives.md) correct the flow derivative by the crossing-time differential on provably transverse returns. |
| D2 | [Weighted improper quadrature](certified-weighted-improper-quadrature.md) handles algebraic endpoint weights on finite intervals and half-lines. Exact pole and divergence checks precede outward-rounded quadrature. [Exponential tails](certified-exponential-improper-quadrature.md) combine verified finite quadrature with exact rational tail bounds. |
| D3 | [Automatic state and period windows](automatic-regional-spatial-orbits.md) use a pilot trajectory to propose boxes and a period interval from a seed and horizon. The rigorous scan validates the result independently. |
| D4 | [Planar and spatial return certificates](validated-return-map-derivatives.md) handle two to six states, validated containment, least-period checks, and bounded return-map contraction when certified. [Strict SOS decay](exact-dynamics-sos-search.md) also gives global or sublevel periodic exclusion. |
| D5 | [Nonlinear boundary conditions and pseudo-arclength](multiprecision-boundary-arclength.md) handle endpoint and interior knot conditions, integral accumulators and numerical branch traversal through a fold. |
| D6 | [MPFR boundary-value solving](multiprecision-boundary-values.md) integrates multiple shooting segments and their derivatives in multiprecision and checks continuity and boundary residuals by independent tighter reintegration. |
| D7 | [Connecting-orbit discovery](automatic-polynomial-connections.md) derives curved polynomial heteroclinic graphs and natural Hamiltonian homoclinic separatrices from field coefficients. |
| D8 | [Exact radial generalized Hopf and cycle switching](certified-generalized-hopf.md) includes Hurwitz transverse blocks. [Nonradial planar focus equations](exact-planar-focus-bifurcation.md) verify the quintic focus value and unfolding on the Hopf line. [Double-Hopf modal certificates](exact-double-hopf-modal-tori.md) give one-mode transition parameters and a quasiperiodic torus. |
| D9 | [Directional invariant boxes](certified-directional-escape.md) bound physical time to a finite target or to infinity for trajectories with varying slopes, including verified weighted charts. |
| D10 | [Solver-driven rational SDP and SOS](exact-conic-certificate-search.md) reconstructs numerical proposals, then checks primal or dual cone constraints and polynomial identities exactly. [Dynamics SOS search](exact-dynamics-sos-search.md) jointly synthesizes a Lyapunov function and its global or local trapping witness. |

The bounded orbit pilot gives neither global coverage nor an exclusion
outside the tested state and period boxes. Multiprecision BVP continuation
gives numerically checked solutions. General bifurcations, path discovery,
boundary functionals and certificate searches remain subject to their
documented hypotheses and work limits.

### Earlier differential, stability and scaling workflows

- [Shared physical scale uncertainty](shared-dimension-scale-uncertainty.md)
  preserves coupled monomial factors while computing exact interval bounds.

- [Coordinate slice sampling](coordinate-slice-posterior.md) uses native
  density callbacks, support-aware brackets, independent predictive streams,
  and rank-normalized split diagnostics.

- [Exact connecting paths](exact-connecting-orbits.md) certify a supplied
  homoclinic or heteroclinic solution over all real time.
- [Exact affine-linear orbit classification](exact-affine-linear-periodic-orbits.md)
  covers all initial states and positive periods for rational affine flows
  with up to eight states. It gives exact least periods for each resonant support.
  [Program and worksheet](../examples/validated-dynamics/exact-affine-linear-orbits)

- [Exact global radial orbit classification](exact-global-radial-orbits.md)
  verifies the complete periodic orbit set, including continuous families,
  for radial polynomial fields with dense hyperbolic lifts and their verified global polynomial conjugates.
- [Automatic regional spatial orbit search](automatic-regional-spatial-orbits.md)
  derives coordinate sections from an exact region partition and combines
  validated return searches with local periodic exclusion. It tracks
  regional containment and deduplicates verified crossing pairs.

- [Whole-box periodic exclusion](certified-box-periodic-exclusion.md)
  checks spatial drift or planar Dulac divergence on a complete box cover.

- [Exact series recurrences](series-recurrence-reconstruction.md) fit a
  rational series prefix and check withheld coefficients, or derive the
  formal recurrence and starting constraints from a known operator.
- [Physical dimensions of an algebra basis](algebra-basis-dimensions.md)
  give the exact SI exponents required by each ordered structure constant.

- <code>symadvanced("fuchsian_monodromy",path,poles)</code> certifies
  scalar Fuchsian continuation around exact closed polygonal paths.
  It reports winding numbers, the exact residue sum and a reduced
  root-of-unity phase. A pole contact leaves continuation unresolved.
  [Specification and examples](fuchsian-closed-path-monodromy.md)
- <code>symadvanced("fuchsian_matrix_monodromy",path,poles,residues)</code>
  reuses exact path windings for commuting rational residue matrices.
  It certifies the normalized continuation when the winding sum is nilpotent.
  [Matrix continuation contract](fuchsian-matrix-monodromy.md)

- <code>sympoly("match_rational_ansatz",A,X,options(target=T))</code>
  synthesizes exact coefficients for an ordered rational dictionary.
  It checks a particular solution and free directions by independent
  substitution, with optional polynomial auxiliary relations and
  retained nonzero guards.
  [Specification and examples](exact-rational-ansatz-matching.md)

- <code>sympoly("integrating_factors",F,[x;y],options(degree=d))</code>
  and <code>sympoly("inverse_jacobi_multipliers",F,[x;y],options(degree=d))</code>
  certify complete polynomial bases through the requested degree.
  Each reciprocal retains its own nonzero domain. When weighted
  components are polynomial, the kernel constructs and independently
  verifies their first integrals.
  [Specification and examples](planar-integrating-factors.md)
- <code>sympoly("verify_lie_symmetry",F,X,options(...))</code> checks a
  supplied exact time-dependent point generator using its prolongation
  residual and the independent evolutionary characteristic identity.
  [Contract and examples](time-dependent-lie-symmetry.md)
- <code>sympoly("restrict_affine_flow",F,X,options(...))</code> derives a
  proper affine restriction. It verifies the chart's left inverse and
  tangency exactly and retains parameter-only domain conditions.
  [Contract and examples](invariant-affine-flow-reduction.md)

- <code>sympoly("search_spatial_orbits",F,X,options(...))</code> covers the
  supplied affine-section and positive period box. It records certified
  transverse return pairs, proved exclusions and unresolved cells. The
  optional least-period proof excludes a return to the initial state up to
  half the upper period bound.
  [Contract](../specs/spatial_orbit_search_v0_2.txt)
  [Program and worksheet](../examples/validated-dynamics/bounded-spatial-orbit-search)

- <code>sympoly("operator_adjoint",A,x)</code> moves powers of the negative
  derivative across the exact polynomial coefficients and verifies the
  resulting formal adjoint. The self-adjoint check concerns the differential
  expression. Function-space domains and boundary conditions are separate.
  [Program and worksheet](../examples/symbolic-calculus-and-series/exact-formal-adjoints)

- <code>sympoly("discover_spatial_orbit",F,X,options(...))</code> starts
  from an affine section and a period estimate. Validated multiple shooting
  tests for a unique periodic orbit in the supplied local search box.
  [Contract](../specs/validated_spatial_orbit_discovery_v0_2.txt)
  [Program and worksheet](../examples/validated-dynamics/validated-spatial-orbit-discovery)

- <code>sympoly("operator_transform",A,x,options(operation=...))</code>
  certifies operators for derivatives, antiderivatives or a polynomial
  reparametrization of the solution. Each certificate records the
  regularity exclusions inherited from the source operator.
  [Contract and examples](exact-holonomic-closure.md)

- <code>sympoly("curve_geometry",[X;Y;Z],t)</code> computes velocity,
  acceleration, squared speed, the curvature vector and squared curvature
  exactly for rational parametrizations. The calculation verifies the
  curvature norm and orthogonality to the velocity. Conditions retain
  the curve's poles and exclude zero speed.
  [Program and worksheet](../examples/geometry-and-physical-models/exact-rational-curve-geometry)

- <code>sympoly("discover_periodic_orbit",F,[x;y],options(...))</code>
  certifies an orbit starting in a supplied section radius bracket.
  Opposite return-displacement signs and a continuous validated return
  map prove a fixed point. Interval quadrature encloses its period, and a
  return derivative bound can verify uniqueness and stability.
  [Contract](../specs/validated_periodic_orbit_discovery_v0_2.txt)
  [Program and worksheet](../examples/validated-dynamics/validated-periodic-orbit-discovery)

- <code>sympoly("operator_closure",A,x,options(right=B,operation=...))</code>
  constructs a polynomial differential operator for sums or products
  of solutions. Its exact verification retains the regularity conditions
  of both inputs.
  [Contract and examples](exact-holonomic-closure.md)

- <code>sympoly("variational_jets",L,J,options(...))</code> derives
  Euler–Lagrange equations from exact first- or second-order polynomial
  Lagrangians and checks their boundary momenta and energy balance.
  An optional supplied vertical generator and boundary term give a
  Noether charge when the exact infinitesimal defect vanishes. First-order
  holonomic constraints add a guarded acceleration and reaction system,
  checked energy balance, and a tangency test for constrained Noether charges.
  [Contract and examples](exact-variational-jets.md)
  [Constrained program and worksheet](../examples/symbolic-calculus-and-series/exact-holonomic-variations)

- <code>sympoly("certify_periodic_curve",F,X,options(graph=G))</code> checks
  a supplied invariant curve embedded in three to six states with exact
  polynomial tangency and Arb bounds for its minimal period. A separate
  check verifies transverse contraction in forward or reversed time when
  the matrix measure has the required sign.
  [Contract](../specs/certified_periodic_curve_v0_2.txt)
  [Program and worksheet](../examples/validated-dynamics/certified-embedded-periodic-curve)

- <code>sympoly("poisson_synthesize",F,X,options(hamiltonian=H))</code>
  solves for all constant skew solutions in its supported dimensions.
  With a supplied Casimir it can recover a nonconstant polynomial
  multiplier in three dimensions.
  [Contract and examples](poisson-tensor-synthesis.md)

- <code>sympoly("surface_geometry",r,[u;v])</code> derives exact
  fundamental forms and curvature for rational charts in Euclidean
  three-space. The report retains source and immersion conditions.
  [Contract and examples](exact-rational-surface-geometry.md)

- <code>sympoly("operator_compose",A,x,options(right=B))</code> represents
  the result of applying B and then A using polynomial coefficients in
  increasing derivative order. <code>operator_apply</code> evaluates
  such an operator on an exact rational polynomial.
  [Contract](differential-operator-composition.md)
  [Program and worksheet](../examples/symbolic-calculus-and-series/differential-operator-composition)

- <code>sympoly("certify_periodic_orbit",F,[x;y],options(...))</code>
  verifies the domain, angular speed and normal boundary signs throughout
  a planar annulus. A successful proof bounds the period. A separate
  divergence check can establish uniqueness and transverse hyperbolicity.
  [Contract](../specs/certified_periodic_orbit_v0_2.txt)
  [Program and worksheet](../examples/validated-dynamics/certified-periodic-orbit)

- <code>sympoly("certify_trapping_region",F,X,options(lower=L,upper=U))</code>
  verifies the ODE's source domain throughout a closed rectangle and
  encloses the signed inward speed on each face. An outward witness and
  an unresolved face return distinct outcomes.
  [Contract](../specs/certified_trapping_region_v0_2.txt)
  [Program and worksheet](../examples/validated-dynamics/certified-trapping-region)

- <code>sympoly("differential_decompose",F,X,options(constraint=C))</code>
  factors a polynomial constraint, retains source poles and inequations,
  and checks localized differential closure of candidate prime branches.
  Read `complete` before treating the reported components as exhaustive.
  [Contract](differential-ideal-decomposition.md)
  [Program and worksheet](../examples/symbolic-calculus-and-series/exact-differential-prime-decomposition)
  [Nonlinear contraction, multigenerator and explicit-clock examples](../examples/symbolic-calculus-and-series/differential-primary-closure)
  Optional `control_fields` computes joint differential prime
  constraints for arbitrary inputs to a rational control-affine system.
  [Control-affine program and worksheet](../examples/symbolic-calculus-and-series/controlled-differential-decomposition)

- <code>sympoly("dae_decompose",F,X,options(velocities=V))</code>
  verifies exact regular first jets and hidden constraints for supported
  polynomial DAEs. Repeated tangency and velocity elimination certify
  higher-index smooth polynomial jet graphs, including underdetermined
  and overdetermined residual systems. Guarded affine velocity blocks
  can expose independent smooth controls when exact substitution proves
  every residual and the state tangencies. Non-graph singular jets can
  remain unresolved.
  [Contract](exact-dae-decomposition.md)
  [Regular program and worksheet](../examples/differential-algebraic-equations/exact-dae-decomposition)
  [Higher-index program and worksheet](../examples/differential-algebraic-equations/high-index-dae-jet-closure)
  [Free-control program and worksheet](../examples/differential-algebraic-equations/controlled-affine-dae-velocity-graph)

- <code>sympoly("differential_jet_fiber",[F;H],X,options(...))</code>
  checks all real states and parameters in a supported finite exact
  observation-jet fiber. It preserves source exclusions and distinguishes
  finite-data ambiguity from all-order recovery.
  [Scope](measured-differential-jet-fibers.md)
- <code>sympoly("differential_identifiability",[F;H],X,options(...))</code>
  verifies generic local identifiability for rational systems with an
  optional clock and independent known input jets. It computes exact rank
  in the unknown states and parameters and checks closure at all orders
  when available. It separates finite-jet limits, individual parameter
  recovery, identifiable combinations and domain and regularity guards.
  [Scope and result format](differential-identifiability.md)
  [Autonomous example](../examples/inference-and-experiment-design/exact-differential-identifiability)
  [Driven example](../examples/inference-and-experiment-design/driven-differential-identifiability)

- <code>sympoly("differential_eliminate", [F;H], X, options(jets=J))</code>
  eliminates hidden states from finite derivative jets of exact models
  and observations. It keeps supported input derivatives and parameters
  and verifies each returned relation by substituting the original jets.
  [Scope and result format](differential-elimination.md)
- Exact finite jet elimination can retain an explicit clock and check
  proposed rationally derived output equations after substituting their
  original jets. Moving polynomial branches use the full time
  derivative. [Program and worksheet](../examples/symbolic-calculus-and-series/time-dependent-jet-elimination)

- <code>sympoly("poisson_structure",P,X,options(...))</code> checks
  skew symmetry and the Jacobi identity for a supplied rational Poisson
  tensor. It can verify a Hamiltonian field or Casimir and recover
  polynomial candidates through degree three.
  [Scope and result format](exact-poisson-structures.md)
  [Example](../examples/geometry-and-physical-models/exact-poisson-euler-top)

- <code>sympoly("ode_taylor",F,X,options(initial=...,degree=...))</code>
  generates and verifies exact rational Taylor coefficients of small
  polynomial IVPs. For nonautonomous ODEs, put time last in X and
  supply <code>non_autonomous=1</code> and an optional exact <code>t0</code>.
  [Example](../examples/ordinary-differential-equations/exact-polynomial-ode-taylor)
  Supply `constraints` with one to four exact polynomial equalities
  written as expressions equal to zero. The kernel substitutes the
  computed formal series and returns each residual coefficient in
  ascending order. The earliest nonzero order proves incompatibility
  for the supplied initial data. A zero prefix establishes compatibility
  through the requested degree. The unconstrained ODE coefficients
  remain available under either verdict.
  [Constraint compatibility program and worksheet](../examples/ordinary-differential-equations/exact-ivp-constraint-series)
- <code>sympoly("certify_nonlinear_flow",F,X,options(initial=...,time=...))</code>
  verifies a Picard inclusion and a strict contraction on each real
  rational time slab. Interval integral and Taylor bounds enclose the
  endpoint. If the solver stops early, the certificate covers the
  completed prefix and reports the stopping reason.
  [Example](../examples/validated-dynamics/certified-nonlinear-flow)
- <code>sympoly("verify_regional_lyapunov",F,X,options(...))</code> checks
  rational polynomial Lyapunov witnesses on a closed real box in up to five
  states. Use <code>candidate</code>, <code>equilibrium</code>, <code>lower</code>,
  <code>upper</code>, <code>level</code>, <code>positive_margin</code> and
  <code>decrease_margin</code>. Optional <code>positive_squares</code> and
  <code>decrease_squares</code> contain rows
  <code>[weight, box_coordinate_index, polynomial]</code>. Each term is
  its positive rational weight times the polynomial squared, times 1
  for index 0 or the declared quadratic box generator for index i.
  The kernel reconstructs the identities for positivity and strict decrease,
  checks equilibrium and normalization, and requires the requested level
  to be strictly below an exact lower bound on the box boundary. A verified
  sublevel is forward invariant, and its trajectories converge to the
  equilibrium. A rejected witness leaves stability unresolved.
  [Example](../examples/validated-dynamics/exact-regional-lyapunov-certificate)
- <code>sympoly("search_diagonal_lyapunov",F,X,options(weights=...,...))</code>
  searches 1–32 supplied weight rows in order for real rational fields in up
  to five states. A row defines V as the weighted sum of squared distances
  from the equilibrium in the individual coordinates. The search uses the
  same equilibrium, box, level and margin options as the regional verifier.
  The centered decrease residual can use nonnegative even monomials.
  A negative even monomial can also be paired greedily with an available
  lower-degree term and a centered symmetric box generator. Every
  constructed identity is checked by the regional verifier. The result
  includes a one-based selected candidate, counts, and JSON strings for the
  attempt log and the verified certificate options. An exhausted search
  leaves stability unresolved outside this finite family and certificate
  template.
  [Example](../examples/validated-dynamics/diagonal-regional-lyapunov-search)
- <code>symadvanced("certify_linear_flow",A,options(initial=X,time=t))</code>
  encloses the real affine solution for exact rational square A of
  order 1–8. Supply an exact elapsed time or an interval of elapsed
  times measured from the initial-data time origin. Initial values may
  be interval bounds. A constant <code>forcing</code> column supplies
  the affine term.
  [Example](../examples/validated-dynamics/certified-affine-linear-flow)
- <code>bayes_design(prior,likelihoods,outcomes)</code> compares finite
  designs by expected information gain in nats. Each hypothesis row
  has one block of normalized outcome probabilities per design.
  [Example](../examples/inference-and-experiment-design/finite-bayesian-experiment-design)

- <code>sympoly("observable_ode",[F;h],X,options(max_order=m))</code> uses
  Lie derivatives to find and verify the lowest-order constant-coefficient
  relation for the observation h within the search bound. The reusable
  column lists the constant term and coefficients of y and its derivatives.
  [Example](../examples/inference-and-experiment-design/polynomial-observable-equation)
- <code>symadvanced("gauss_series",a,b,c,options(order=N))</code> verifies
  the exact Gauss power-series recurrence at z=0 with rational parameters.
  It separates regular local series, termination, compatible resonance
  and obstruction to the normalized series.
  [Example](../examples/symbolic-calculus-and-series/gauss-taylor-and-resonance)
- <code>symadvanced("hypergeometric_series",upper,lower[,options(order=N)])</code>
  computes exact generalized hypergeometric coefficients for up to six
  rational parameters in each list, through order 128. The native kernel
  verifies the Euler-operator residual, accounts for all lower-parameter
  resonances and identifies terminating, convergent or formal divergent series.
  [Example](../examples/symbolic-calculus-and-series/generalized-hypergeometric-series)
- <code>sympoly("certify_integral",f,x,options(lower=...,upper=...,panels=...,tolerance=...))</code>
  certifies a real proper integral on a finite interval with optional FLINT
  Arb. The bounds combine panel ranges with verified midpoint remainders
  when differentiable. The result distinguishes a missed width target
  from an unresolved domain.
  [Example](../examples/symbolic-calculus-and-series/validated-definite-integrals)
- <code>sympoly("certify_root",f,x,options(lower=...,upper=...))</code>
  uses optional FLINT Arb and reports uniqueness, exclusion or unresolved
  evidence separately.
  [Example](../examples/optimization-and-control/certified-scalar-root-brackets)
- <code>symadvanced("linear_lyapunov",A[,options(weight=Q)])</code> solves
  the rational symmetric equation AᵀP+PA=−Q. It verifies the equation
  and the exact definiteness test for small matrices of order 1–4.
  [Example](../examples/validated-dynamics/exact-linear-lyapunov-certificate)
- <code>symadvanced("sylvester",A,B,C)</code> verifies exact rational
  solutions and affine families of the rectangular Sylvester equation,
  or returns an exact incompatibility witness.
  <code>symadvanced("verify_continuous_riccati",A,B,options(...))</code>
  checks a supplied Riccati candidate and certifies or excludes Hurwitz
  stability of its feedback closed loop when the residual is zero.
  [Contract and examples](exact-sylvester-and-riccati.md)
- <code>symadvanced("strict_convex_qp",Q,c[,options(...)])</code>
  solves small rational positive-definite quadratic programs by
  bounded working-set enumeration and independent exact KKT checks.
  [Contract and examples](exact-strict-convex-qp.md)
- <code>symadvanced("verify_affine_sdp",stack,c,options(...))</code>
  verifies supplied rational primal and dual witnesses for a small
  affine SDP. Principal minors, affine residuals and the exact gap
  distinguish valid bounds from a zero-gap optimum.
  [Contract and examples](exact-affine-sdp-witnesses.md)
- <code>symadvanced("linear_state_space",A,B,C[,options(...)])</code>
  verifies exact controllability and observability ranks, stable
  infinite-horizon Gramians and a selected complex frequency response.
  [Contract and examples](exact-linear-state-space.md)
- <code>sympoly("nondimensional_ode",F,X,options(state_scales=...,time_scale=...))</code>
  applies supplied positive rational scales in up to five states.
  Optional initial states and observations use the same coordinate map.
  The kernel verifies the inverse on every exact formula and transforms
  symbolic conditions to the scaled coordinates.
  The initial-domain status reports whether the supplied initial
  coordinates satisfy the checkable conditions. Optional exact polynomial
  two-point boundary residuals use both endpoint state scales and optional
  time scales with a separate verified inverse.
  [Initial-value example](../examples/geometry-and-physical-models/exact-ode-nondimensionalization)
  [Boundary-value example](../examples/geometry-and-physical-models/exact-boundary-nondimensionalization)
- <code>symform("interior",A,X,options(degree=k,vector=V))</code> contracts
  an exact real form with a coordinate vector field.
  <code>symform("lie",...)</code> computes the Lie derivative by Cartan's
  formula and retains the original degree.
  [Example](../examples/geometry-and-physical-models/cartan-form-contraction)
- <code>sympoly("metric_geometry",G,X)</code> computes an exact
  Levi-Civita connection, Riemann and Ricci curvature, and scalar
  curvature for symmetric nonsingular rational-function metrics in up
  to six coordinates. The certificate retains domain and determinant
  exclusions and verifies compatibility and curvature identities.
  [Example](../examples/geometry-and-physical-models/exact-metric-curvature)
- <code>bayes_discrete(prior,log_likelihood[,candidates][,options(...)])</code>
  updates finite-support prior weights with a stable likelihood
  normalization. It reports the posterior and evidence and can compute
  weighted summaries of candidate coordinates.
  [Example](../examples/inference-and-experiment-design/finite-bayesian-posterior)

- <code>symadvanced("dimension_scales",D,options(anchors=...,anchor_scales=...))</code>
  derives positive rational scales for all quantities from exact independent
  dimension anchors. Each column of D describes one quantity. Supply exact
  one-based indices and positive rational characteristic values for the
  anchors. The kernel checks the exponent reconstruction of D, all scale
  powers and every reciprocal. If a required root is irrational, the report
  retains the exact dimensional exponents and the root certificate.
  [Example](../examples/geometry-and-physical-models/exact-physical-scale-selection)

- [Uncertain physical scales](certified-uncertain-physical-scales.md) derive
  certified scale and reciprocal ranges from a positive box of anchor scales.
  Exact exponent signs locate the extrema, and exact integer power checks
  enclose irrational endpoint roots outward.

- <code>unitcheck(model,units[,scale_options])</code> checks coherent SI
  dimensions with exact reduced rational exponents, including roots and
  literal fractional powers where available. For ODEs it can report
  characteristic derivative scales and tolerance crossover targets.
  [Contract](../specs/equation_units_v0_2.txt)
  [Program and worksheet](../examples/geometry-and-physical-models/rational-equation-units)

- <code>symadvanced("dimensionless_groups",D,options(lattice=1))</code>
  clears each dimension row's rational denominators and verifies Smith
  transforms to find the full lattice of integer exponents. The returned
  basis satisfies the original rational dimension equations.
  [Example](../examples/geometry-and-physical-models/saturated-dimensionless-groups)
- <code>symadvanced("reduce_dimensionless_search",D,C)</code> groups supplied
  positive rational candidate rows by exact dimensionless monomials.
  The representatives apply to objectives invariant under the declared
  physical rescalings.
  [Contract and examples](dimensionless-search-reduction.md)

- <code>bvpsolve(model,initial,options(...))</code> addresses coupled
  endpoint and selected multipoint constraints by multiple shooting.
  Native CVODES sensitivities drive the Newton solve and tighter
  integrations check numerical residuals. [Scope](multiple-shooting-boundary-values.md)
- <code>bvpsolve(...,options(method="collocation",...))</code> also supports
  adaptive cubic Hermite–Simpson collocation for the same linear endpoint
  and selected multipoint constraints. The native analytic Jacobian solves
  the discrete equations. Numerical off-site defects select intervals to
  bisect. With a mesh or refinement limit, the report retains the final
  candidate and its unresolved sampled defects.
  [Contract](multiple-shooting-boundary-values.md#adaptive-collocation)
  [Program and worksheet](../examples/ordinary-differential-equations/adaptive-boundary-collocation)
- <code>sympoly("certify_improper_integral",f,x,options(lower=a))</code>
  checks exact rational convergence and uses validated quadrature after
  compactifying the full positive half-line. [Scope](certified-improper-rational-integrals.md)
- <code>symadvanced("common_linear_lyapunov",vertices[,options(...)])</code>
  verifies a common quadratic metric and optional decay rate at every
  supplied rational vertex. The exact result extends to their convex
  hull. [Example](../examples/validated-dynamics/common-quadratic-lyapunov-certificate)
- <code>bayes_linear_gaussian(mean,covariance,H,observations,noise)</code>
  and <code>bayes_gaussian_design</code> compute posterior and predictive
  summaries for continuous linear Gaussian models with dense observation
  covariance and rank finite candidate experiments. [Scope](continuous-gaussian-inference.md)

- [Adaptive Bayesian design](adaptive-bayesian-experiment-design.md)
  evaluates all eligible experiments at each reachable observation through
  a finite horizon and returns a policy tree and expected entropy.
- <code>bayes_metropolis(@log_density,starts,options(...))</code> samples a
  supplied nonconjugate log posterior with reproducible multiple chains,
  mixing diagnostics and optional predictive draws.
  [Contract](nonconjugate-bayesian-metropolis.md)
  [Program and worksheet](../examples/inference-and-experiment-design/nonconjugate-bayesian-metropolis)

- [Exact Gaussian polynomial Shapley effects](exact-gaussian-polynomial-shapley.md)
  handle continuous dependent Gaussian inputs with rational means and
  covariances and polynomial responses through degree four.
- [Exact polynomial Gaussian Shapley effects](exact-gaussian-polynomial-shapley.md)
  evaluate all subsets for up to five correlated Gaussian inputs and
  exact rational response polynomials through degree four.
- [Certified uncertain physical scales](certified-uncertain-physical-scales.md)
  give scale and reciprocal bounds over independent positive anchor intervals.
- [Exact Student t Shapley effects](exact-student-t-shapley.md)
  attribute quadratic response variance under dependent multivariate
  Student t inputs, including dependence through the common scale.
  [Program and worksheet](../examples/statistics-and-signal-processing/exact-student-t-shapley)
- [Quadratic Gaussian Shapley effects](quadratic-gaussian-shapley.md)
  allocate variance for noncentral jointly Gaussian inputs and a specified
  quadratic response, including interactions and correlated proxies.

- <code>shapley_gaussian(beta,covariance)</code> computes variance
  contributions for a linear Gaussian response by enumerating every
  input subset, including when inputs are correlated.
  [Contract](gaussian-shapley-effects.md)
  [Program and worksheet](../examples/statistics-and-signal-processing/correlated-gaussian-shapley-effects)

- <code>bayes_gaussian_schedule(prior_covariance,H,noise,observation_count)</code>
  ranks every subset of a fixed size within its candidate and work bounds.
  Each comparison retains the selected observations' noise correlations.
  [Contract and examples](gaussian-observation-schedule.md)

- [Hierarchical Gaussian experiments](hierarchical-gaussian-experiments.md)
  combine shared coefficients and independent experiment-local Gaussian
  effects. They return joint posterior dependence and distinguish repeats
  from predictions with a fresh local effect.

## Stage E geometry, inference and physical modelling

| Item | Implemented | Bounds |
| --- | --- | --- |
| E1 · Symbolic geometry | Six-dimensional exact rational metrics, four-dimensional geodesic equations, two-way rational chart verification and automatic triangular fractional-linear inversion. Parallel transport uses an exact moving-metric identity. MPFR evaluates chart and transport coefficients at exact rational points. [Metric transport](exact-metric-transport.md) | Verified identities on nondegenerate domains with retained coordinate restrictions. General inverse discovery and closed-form transport remain outside this class. |
| E2 · Variational models | Exact variational equations through third-order rational actions and polynomial actions with moving holonomic constraints. The solver verifies prolongations, KKT solve residuals, and reaction-work and energy identities. Rational anchors distinguish regular analytic charts from inconsistent or singular jets. [Variational jets](exact-variational-jets.md) | Rational actions are unconstrained. Polynomial holonomic charts use the documented jet and constraint budgets. |
| E3 · Physical scales | Exact dimension equations with shared positive rational scale maps, dyadic positivity and pole checks, preserved correlated cancellation and outward root and reciprocal bounds. [Rational dimension scales](certified-rational-dimension-scales.md) | Up to four shared real uncertainty coordinates and four independent anchor maps over bounded rational boxes. |
| E4 · Dependent sensitivity | Exact Shapley effects or certified rational intervals for nonlinear polynomial responses under dependent continuous polynomial densities. [Dependent polynomial density](dependent-polynomial-density-shapley.md) | Up to four inputs on a rational box. The calculation requires a verified density and sufficient marginal bounds or exact quotient reduction. |
| E5 · Experimental design | Local Gaussian information scores for candidate initial conditions, time-dependent input protocols and heterogeneous observation schedules. Native derivatives follow a discrete transition or fixed-grid RK4 integration. Correlated observation noise enters the score in schedule order. [Trajectory design](trajectory-experiment-design.md) | Finite candidate comparison at a supplied nominal parameter vector. Continuous ranking uses numerical integration. |
| E6 · Bayesian inference | Native Hamiltonian Monte Carlo with automatic target gradients, seeded chains, warmup step-size adaptation and split diagnostics. A hierarchical model learns group shrinkage and observation-dependent Gaussian scales with supplied residual correlation. [Hamiltonian inference](hamiltonian-bayesian-inference.md) | Smooth finite-dimensional posteriors in bounded work and model classes. Draw-based inference retains Monte Carlo uncertainty. |

## F. Model reduction, delay and volume FEM

### Stage F extensions

| Item | Implemented | Scope |
| --- | --- | --- |
| F1 · Retarded delays | Certified method-of-steps propagation with guarded rational and elementary feedback, including state-dependent lags and piecewise continuous histories with corners. [Extended delay certificates](certified-retarded-and-neutral-delay.md) | Every accepted slab requires positive lags, causal history and an outward inclusion check. |
| F2 · Degenerate events | Exact contact jets with strictly signed higher derivatives distinguish grazing from degenerate crossings. The solver proves each available side independently. [Factor-free contacts](certified-retarded-and-neutral-delay.md#factor-free-contacts-from-exact-derivatives) | Orders two through six at exact candidate times. State-dependent candidates need exact zero-jet evidence and a suitable smooth local history. |
| F3 · Neutral delays | Guarded elementary history denominators, verified whole-piece pole exclusion, exact compatibility, and a larger causal ledger. [Neutral bounds](certified-retarded-and-neutral-delay.md#neutral-history-and-system-size) | Up to 16 states, 12 lags, 32 history pieces and 256 certified slabs within the work budget. |
| F4 · Stochastic integration | Coupled vector and algebra-valued Euler–Maruyama and Milstein, refinement statistics, affine threshold crossings and a continuous-time Gaussian bridge estimate for constant coefficients. [Itô systems](multivariate-ito-refinement.md) | General callback noise supports Euler. Multi-driver Milstein assumes commuting diffusion fields. |
| F5 · 3D finite elements | Conforming cubic tetrahedra, Raviart–Thomas flux reconstruction, a mixed RT0/P0 Darcy solver and conforming tetrahedral conversion of convex hexahedra, prisms and pyramids. [Cubic FEM](certified-cubic-reaction-fem.md) · [Mixed Darcy](mixed-tetrahedral-darcy.md) · [Volume-cell conversion](convex-volume-cell-conversion.md) | Straight-sided meshes. The numerical Darcy solve is bounded to 64 affine tetrahedra. |
| F6 · Adaptive certification | Exact residual integration and outward adaptive energy bounds for positive affine reaction with anisotropic diffusion, essential and natural data, and positive Robin trace terms. [Affine-reaction certification](certified-cubic-reaction-fem.md) · [Robin certificates](certified-robin-tetrahedra.md) | Uses an independent polynomial source and a verified flux witness. Robin faces must be exactly axis-aligned. |
| F7 · PDE lowering and reduction | Exact univariate polynomial coefficient lowering to conservative nonuniform finite volumes. Sparse Krylov congruence preserves discrete dissipation, collocated ports and an optional Neumann constant mode. [Symbolic diffusion and sparse reduction](sparse-pde-krylov.md) | One-dimensional diffusion models with up to 32,768 cells and reduced rank 32 within the work and output budgets. |

- [Certified nonlinear neutral delay bounds](certified-neutral-delay-bounds.md)
  enclose states and physical derivatives for exact polynomial models.
  The interval method verifies each causal slab against the history and
  previously proved slabs and retains a certified prefix when needed.
  Even-factor event proofs certify selected grazing contacts, with exact
  invariant reduction for plain state thresholds.
  [Grazing program and worksheet](../examples/delay-and-fractional-equations/neutral-delay-invariant-grazing)

- [Nonlinear neutral equations](nonlinear-neutral-delays.md) accept delayed
  values and derivatives in a checked native callback, including nonlinear
  dependence on delayed slopes. The numerical method checks history
  compatibility, causal lag bounds and a sampled derivative-gain limit.

- [Certified delay crossings during prescribed history](certified-history-delay-events.md)
  use validated integration after substituting the history into a one-lag
  state-dependent DDE. They can certify crossings with equal signs at the
  endpoints of the requested interval and retain unresolved slabs.

- [Certified polynomial trajectory delay events](certified-polynomial-delay-events.md)
  verify a supplied exact continuation against both branches of a one-lag DDE,
  then isolate all requested events, including those referring to post-zero history.

- <code>sympoly("certified_delay_events",lags,t,options(...))</code> uses
  exact polynomial lag maps along a supplied trajectory. It counts and
  isolates all events for the given source times on a bounded interval,
  reports multiplicity and distinguishes crossings, grazing and continuous
  contacts.
  [Contract and examples](certified-delay-events.md)

- <code>ddesolve_state(@rhs,lags,history,options(...))</code> integrates
  up to eight retarded lags depending on time and the current state.
  Each Runge–Kutta stage checks every lag's own positive bounds and
  accesses only completed steps or the history. The lag callback tuple
  fixes the order of delayed state arguments and the output lag columns.
  With `align_events=1`, numerical steps land on bracketed crossings of
  history knots and propagated events and retain an event ledger.
  [Contract and examples](state-dependent-delay.md)
  [Stationary contacts and hidden crossing pairs](../examples/delay-and-fractional-equations/unbracketed-delay-events)

- <code>ddesolve_variable(@rhs,history,options(...))</code> uses a positive
  prescribed piecewise-linear delay. The delayed time must increase
  strictly. <code>ddesolve_neutral(A,B,C,history,history_derivatives,options(...))</code>
  uses a constant positive delay and a constant linear derivative coupling
  with infinity norm below one.
  [Contracts and examples](extended-delay-systems.md)

- <code>femsolve3_certified(vertices,tetrahedra,options(...))</code> uses
  conforming P2 elements and an equilibrated polynomial flux to bound the
  global energy error rigorously and drive mesh refinement. This covers
  constant scalar or polynomial positive-definite tensor diffusion and
  constant nonnegative reaction on a valid non-overlapping affine
  tetrahedral partition. With quadratic diffusion, the exact Bernstein
  controls of each cell certify positivity throughout the tetrahedron.
  Boundary data can use a global quadratic Dirichlet lift, mixed groupwise
  constants, or compatible pure Neumann data modulo component constants.
  Positive reaction adds the exact squared state defect to the
  diffusion-weighted flux defect. A degree-five physical flux can be used
  directly, with a coefficient-by-coefficient check of an independently
  specified quartic load. For affine and quadratic tensors the direct-flux
  bound uses the corresponding Bernstein interpolation of exact inverses.
  [Contract](../specs/certified_tetra_fem_v0_2.txt)
  [Poisson program and worksheet](../examples/pdes-and-finite-elements/certified-p2-tetrahedral-fem)
  [Screened program and worksheet](../examples/pdes-and-finite-elements/certified-screened-tetrahedral-fem)
  [Quadratic trace program and worksheet](../examples/pdes-and-finite-elements/certified-polynomial-trace-fem)
  [Mixed boundary program and worksheet](../examples/pdes-and-finite-elements/certified-mixed-trace-fem)
  [Affine tensor program and worksheet](../examples/pdes-and-finite-elements/certified-affine-diffusion-fem)
  [Pure Neumann program and worksheet](../examples/pdes-and-finite-elements/certified-neumann-gauge-fem)
  [Quartic forcing program and worksheet](../examples/pdes-and-finite-elements/certified-physical-flux-fem)
  [Quadratic diffusion program and worksheet](../examples/pdes-and-finite-elements/certified-quadratic-diffusion-fem)

- <code>femsolve3(n,@forcing,options(...))</code> solves a scalar
  elliptic equation on a rectangular three-dimensional domain with
  MFEM hexahedral H1 elements of order 1–3. The solver uses constant
  positive diffusion and optional nonnegative reaction. Dirichlet
  data apply to all faces by default. For mixed boundary conditions,
  use six flags in `dirichlet_faces` and six constant outward fluxes in
  `neumann_flux`, in the order x-min, x-max, y-min, y-max, z-min, z-max.
  A flux is the diffusion coefficient times the outward normal derivative.
  Its entries on Dirichlet faces must be zero. An all-Neumann solve needs
  a positive reaction coefficient. The result contains the full volume
  connectivity, all nodal coordinates and values, independently
  recomputed residuals and an optional quadrature L2 error. The
  manufactured cube example checks both uniform refinement and
  reproduction by quadratic elements. Its Q1 L2 error falls from
  0.00198074 to 0.00048436 when refining from two to four cells per axis.
  The Q2 benchmark and the affine mixed-boundary benchmark have L2 errors
  below 4e-13 and 4e-12, respectively.
  [Example](../examples/pdes-and-finite-elements/three-dimensional-poisson-convergence)
- <code>femsolve3(vertices,tetrahedra,@forcing,options(...))</code> solves
  the same equation on a conforming tetrahedral mesh supplied as
  coordinates and connectivity. Exterior triangles are derived from
  cell incidence and can be assigned groups for essential data and
  constant outward flux. Orders one through three share the native MFEM
  assembly and solver with the hexahedral route.
  [Contract and example](unstructured-volume-fem.md)
  [MFEM 4.10 volume mesh API](https://docs.mfem.org/4.10/classmfem_1_1Mesh.html)

- [Metric-weighted constrained Galerkin reduction](constrained-galerkin-reduction.md)
  projects supplied affine linear models with physical state scales and
  compatible boundary or conservation constraints. It returns a reduced
  energy metric, physical lift and independent structural residuals.

- <code>pod(X,rank[,options(center=0|1)])</code> treats columns as real
  snapshots. It reuses the native thin SVD and returns the POD basis,
  reduced coordinates, mean, reconstructed snapshots and numerical error
  and energy diagnostics.
  [Example](../examples/pdes-and-finite-elements/snapshot-pod-reduction)
- <code>balanced_truncation(A,B,C,rank)</code> uses square-root balancing
  for stable minimal real continuous-time systems of order 1–8. The result
  includes reduced A, B and C, the lift and projection, Hankel singular
  values, independently checked numerical residuals and the classical
  tail-bound estimate from computed singular values.
  [Example](../examples/linear-algebra-and-tensors/balanced-linear-system-reduction)
- <code>ddesolve_linear(A,B,history,options(...))</code> advances
  x′(t)=Ax(t)+Bx(t−delay) from supplied uniformly sampled history.
  The breakpoints include the initial time and later delay multiples.
  [Example](../examples/delay-and-fractional-equations/constant-delay-history)
- <code>ddesolve(@rhs,history,options(delay=...,steps=...))</code> uses a
  checked cached native callback with real time, a present scalar state
  and a delayed state of the same declared domain. The fixed-grid solver
  retains multiplication grouping for algebra elements and uses uniformly
  sampled history rows or a compiled history function sampled on that
  grid. It reports aligned breakpoints, callback evaluations, and cache
  provenance. The result uses one column per real state coordinate.
  [Example](../examples/delay-and-fractional-equations/nonlinear-constant-delay-feedback)
- <code>sympoly("ito_transform",drift,states,options(diffusion=B,map=Phi))</code>
  applies exact polynomial Itô coordinate rules. It computes the Hessian
  drift correction and independently verifies covariance transport on the
  original state coordinates.
  [Contract and examples](exact-ito-coordinate-transform.md)

- [Coupled scalar stochastic refinement](coupled-ito-refinement.md) uses
  three nested grids for Euler or Milstein with scalar polynomial coefficients.
  It accepts Itô and Stratonovich input, records the converted drift, and
  reports paired terminal errors and replayable parallel path streams.

- <code>sdesolve_geometric(rate,volatility,initial,options(...))</code>
  samples exact scalar multiplicative Itô transitions and reports separate
  sample and analytical population moments. The terminal Brownian samples
  allow a direct check of the logarithmic solution formula.
  [Contract](geometric-ito.md)
  [Example](../examples/stochastic-equations/geometric-brownian-motion)

- <code>sde_passage(time,paths,threshold[,options(...)])</code> reports
  the first sampled threshold hit or final censoring time per path. Its
  Wilson interval assumes independent replicates and concerns observation
  on the supplied grid.
  [Contract and examples](sampled-sde-threshold-passage.md)

- <code>sdesolve_linear(rate,offset,diffusion,initial,options(...))</code>
  advances a scalar affine real Itô SDE with additive noise. It returns
  seeded coupled Euler–Maruyama terminal paths and reports empirical
  moments alongside analytical moments of this model.
  [Example](../examples/stochastic-equations/coupled-linear-ito-steps)

MPFR and MPC are optional for point operations. FLINT is optional for its
enclosure and multivariate polynomial operations. Exact identities,
certified interval results and numerical diagnostics retain distinct
evidence fields. The [Hopf archive and replay example](../examples/research-tools-and-studio/hopf-proof-archive)
checks a representative report, its input graph and a typed assumption
after restoration. Independent proof-assistant checking and broader
proof-evidence propagation remain open.

## Windows verification

On 23 November 2026, the local Windows Release build passed all 611 selected
CTest cases in 53.71 seconds. The eight new Release B program and
worksheet pairs passed execution and code comparison, and their programs
passed static checking. Studio passed the offscreen startup check.

The Release B run verifies reduced bases and Bézout certificates over
extension fields, primary decomposition and translated regular chains,
quantified real regions, full rational basis-change certificates and
automorphisms, and exact one-parameter multiplication-family loci.

### Earlier Release A verification

On 23 November 2026, the local Windows Release build passed all 595 selected
CTest cases in 56.93 seconds. The ten new program and worksheet pairs
passed execution and exact source comparison. Their scripts passed static
checking and Studio passed the offscreen startup check.

Release A verification includes exact algebraic tensor contractions and
reductions, directed-rounding weighted means, precision ODEs with
clock-dependent mass, matrix-free and sparse Krylov solvers, certified
three-variable feasibility, verified field composita, algebraic rank over
open intervals and extension-field points, mixed third matrix derivatives,
and an exact order-132 differential in three representations.

### Earlier verification on 23 November

On 23 November 2026, the local Windows Release build passed all 562 selected
CTest cases in 49.44 seconds plus 13 additional exact algebra and runtime
regressions. All six new program and worksheet pairs
passed execution and source comparison. The new programs passed static checking
and Studio passed its offscreen startup check.

Release A regressions include exact Gaussian arithmetic, Hermitian covariance,
radial moments and workspace reload, complex sparse and matrix-free Krylov
residuals, stiff complex branch and pole checks, exact bivariate and independent
block feasibility, certified algebraic rank and compatibility cases, complex
matrix exponentials and Fréchet derivatives, and order-64 selected partials.

### Previous Windows verification

On 23 November 2026, the local Windows Release build passed all 550 selected
CTest cases in 47.11 seconds. All eight new program and worksheet pairs
passed execution and their sources matched. The new programs passed static
checking and Studio passed its offscreen startup check.

Release A regressions cover exact tensor promotion and quantiles, MPFR
directed rounding, complex radial moments, stiff seventh-order Radau steps
and sensitivities, sparse and matrix-free GMRES, algebraic graph feasibility and
exceptional rank branches, a degree-16 field and verified embedding, singular
matrix functions and ordered derivatives, and selected order-16 differential
coefficients with fixed direction weights.

### Previous Windows verification

On 23 November 2026, the local Windows Release build passed all 534 selected
CTest cases serially in 46.10 seconds, including all six new program and
worksheet pairs. The six new programs passed static checking and their
worksheet code matched. The build passed the offscreen Studio startup check.
The new regression cases include prime-field embedded components, free DAE
velocities with exact tangencies, affine oscillator resonances and least periods,
holonomic energy and constraint work, a large-scale mixed MPFR derivative, and
a single grazing contact on two adjacent delay slabs.

### Previous Windows verification

On 23 November 2026, the local Windows Release build passed all 522
selected CTest cases serially in 48.63 seconds. All seven new
program and worksheet pairs passed execution and source comparison.
Each program passed static checking. The regression selection covered
native symbolic and numerical modules, archives, worksheet execution
and figure lifecycle. Studio passed its offscreen startup check.

The new tests cover oversized generic fibres, rational and coupled
DAE jet graphs, six-state least periods and regional exclusion,
elementary analytic neutral delay histories and hidden crossings,
the matrix exponential derivative, and exact Student t Shapley effects.

The added checks cover entire MP matrix functions, shared physical-scale
uncertainty, native coordinate slice sampling, sparse finite primary
decomposition, controlled differential constraints, energy-based periodic
orbit exclusion, independent polynomial FEM loads/fluxes, and quadratic
tensor diffusion. They include exact certificate reconstruction and
counterexamples, precision refinement, independent distribution moments,
domain guards, cancellation and resource failures.

### Earlier verification

Earlier local Windows release builds passed 508, 492, 474, 460, 440, 418, 407, 389, 335, 291, 263, 248, 237, 224, 202, 124 and 96 selected
CTest cases. A separate workspace round trip retained the stored MPFR
point and its directed-rounding metadata.

The worksheet figure regression verifies the arrow cursor in preview and
interactive views. The hidden-dock regression exports both populated
subplots to PNG and SVG. Both ordered chart study files separately
produced a 756×472 PNG.

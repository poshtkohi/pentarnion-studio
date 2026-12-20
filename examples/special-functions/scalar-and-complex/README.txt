REAL AND COMPLEX SPECIAL FUNCTIONS

Open project.pprj in Studio, then run either script from the Project panel.
real-and-complex.p evaluates several families with real inputs and checks
Gamma's recurrence on a complex input. It requires complex special-function
evaluation from the native FLINT provider. elliptic-and-polynomial.p checks
elliptic identities and low-degree orthogonal polynomial values.
native-derivatives.p uses the ordinary native compiler with FLINT-enabled
function evaluation to verify scalar and Pentarnion argument Jacobians. It
requires a configured native compiler.

The direct routines produce binary64 approximations. The assertions compare
well-known values and identities within numerical tolerances. For rigorous
bounds, use the sibling certified-evaluation project.

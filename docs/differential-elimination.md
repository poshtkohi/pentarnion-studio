# Exact differential elimination

`sympoly("differential_eliminate", [F;H], X, options(jets=J))` eliminates
the declared states from a finite set of exact input-output jet equations.
Put one right-hand side per state in the column F and follow it by the
observations in H. The matrix J contains one row per observation. Its
columns name the observed value, its first derivative, and any higher
derivatives in ascending order.

Use `input_jets=U` to retain external inputs. Give each input one row
with the same derivative orders as J. The model source can use the
first column of U. The kernel introduces its higher derivatives by
the chain rule. The optional `parameters=P` column declares constants
whose values remain free. All listed symbols must be distinct.

The supported bounds are one to five states, one or two observations,
up to two external inputs, derivative orders zero through three, and
at most eight total indeterminates, including one auxiliary variable
for rational localization when required. Intermediate rational jets
and the localization polynomial have explicit degree and term limits.
Multivariate rational normalization uses optional FLINT. The polynomial
route uses the native rational polynomial kernel.

Each expression in the result's `value` column vanishes on a valid
trajectory. The `data` JSON carries the defining generators and their
membership certificates. The solver checks those certificates and
independently substitutes the original jets into every returned relation.
It also preserves the source domain and localized factors in
`domain_conditions` and `data`. Guard expressions can refer to hidden
states. The projected polynomial equalities encode algebraic closure
information for the specified finite derivative orders. Real
realizability and general differential ideal completion remain separate
problems.

## Explicit time and proposed equation checks

Supply `time=t` for a declared independent real clock. The dynamics
and observations can depend explicitly on t. The clock remains in the
projection, and total differentiation includes ∂/∂t with the state
flow and external input derivative terms. Every declared constant
parameter still has zero derivative. The clock consumes one of the
available indeterminates. Rational poles involving t stay in the
localized domain.

Supply `verify_relations=G` to check up to four exact polynomial
equalities in retained symbols. Use one expression or a column with
one left-hand side per equality, with zero as its proposed right-hand
side. The kernel independently substitutes the computed observation
derivatives and tests the resulting rational expression. It checks
vanishing in the localized branch ideal when a branch is supplied.
The report `checked_relations` records each input, residual numerator
and denominator, and status. `nonzero_algebraic_residual` indicates
that the substitution did not establish a symbolic identity. It
does not imply non-vanishing at every point or on every real
trajectory. An infeasible branch is reported without a verified
equation for any proposed relation.

For x′ = t u and y = t x, the example checks t y′ − y − t³u = 0
and y″ − 3t u − t²u′ = 0, and records the nonzero residual obtained
by omitting one copy of t u. It also checks a moving invariant equation
x = t and a pole from y = x/t.

[Time-dependent program and worksheet](../examples/symbolic-calculus-and-series/time-dependent-jet-elimination)

## Invariant algebraic branches

Supply `branch=C` in the options to restrict the computation to an
explicit algebraic branch. Each entry of the column C is an exact
rational polynomial in the states, parameters and optional clock that must vanish.
Use one to four expressions and keep their original real guards.

The solver checks invariance by differentiating each branch generator
along the model and reducing its numerator by the certified localized
branch ideal. It then verifies the jet projection by substituting
the original derivatives and reducing the residual in the same ideal.
Model poles remain excluded even if a branch equation would formally
cancel them. A unit ideal after localization yields
`no_admissible_branch` and an empty result. Otherwise, the
`branch_conditions` field gives the additional zero conditions and
`branch_status` records that invariance was verified. The data includes
the localized branch ideal basis and its membership witnesses.

The computation verifies supplied invariant branches. It leaves
automatic branch discovery and real realizability open.

[Singular branch example](../examples/symbolic-calculus-and-series/exact-singular-jet-branches)

[Finite jet elimination example](../examples/symbolic-calculus-and-series/exact-differential-elimination)

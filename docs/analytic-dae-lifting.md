# Analytic lifts of singular DAE jets

`sympoly("dae_analytic_lift", R, J, options(...))` checks real-analytic local existence through an exact jet of a rational polynomial DAE. Each row of `J` lists one state followed by its derivative symbols. The residual column `R` can use any declared jet order. A finite consistent jet alone does not prove a trajectory exists.

## Automatic scalar lifting

```p
syms x v real;
record lifted=sympoly("dae_analytic_lift",v^2-x,[x,v],
    options(initial_jet=symexact([0,0])));
```

The source at this anchor has zero derivative rank. Studio recognizes the graph $x=v^2$, calculates $v'=v/(2v)$ and checks exact cancellation to obtain $v'=1/2$. It verifies the rate and reconstructed trajectory on a neighborhood that includes the singular jet. Both the curve $x=t^2/4$ and the stationary lift $x=0$ pass through that same first jet. The reported uniqueness is for the chosen chart, chart dynamics and anchor.

Automatic search applies to scalar autonomous first-order DAEs. It tests rational state and velocity graphs extracted from the residual generators and, when the native FLINT backend is present, their bounded factors. A stationary trajectory is a fallback when its exact constant jet satisfies the source residuals. `no_supported_chart_found` reports exhausted search in this chart family.

For coupled or higher-order systems, the automatic contact search can retry
after [verified finite-jet prolongation](hidden-constraints-and-free-rates.md).
An exact contradiction with the supplied initial jet returns
`initial_jet_mismatch` and identifies the failed derivative in
`chart_certificate.contact_prolongation`.

## Automatic implicit rate chart

If the rational chart search fails, Studio can use the source equations
themselves to define implicit rates at the exact supplied jet. It determines
each state's highest active derivative, selects a square submatrix of the rate
Jacobian with nonzero determinant at the anchor, and builds the contact chain
from each lower derivative to its successor. This allows coupled polynomial
rates that are locally analytic, even when there is no rational expression for
those rates in the state coordinates.

The kernel verifies exact chart tangency, all supplied jet values, and every
source residual, including equations outside the selected submatrix. Its
`chart_method` is `automatic_implicit_rate_chart`. The certificate records
the selected equation indices, highest derivative orders, and implicit rate
coordinates. The determinant and guard describe the local branch and no
radius of validity is computed.

A rank-deficient highest-derivative block can leave some highest jets as
independent chart coordinates. For those coordinates Studio selects the
constant derivative given by the next supplied jet value, or zero if that jet
was not declared. A successful `automatic_free_implicit_rate_chart` certifies
the resulting local trajectory and its selected rates. Uniqueness applies to
that chart ODE with the selected rate laws. Singular anchors where no nonzero
rate minor exists and extra constraints that cannot be verified may remain
unresolved. The fallback uses the existing eight-symbol bounds and tests up
to sixteen nonsingular candidate minors.

[Implicit-rate program and worksheet](../examples/differential-algebraic-equations/implicit-algebraic-dae-rates)

## Singular rate components

An implicit graph may become usable after removing multiplicities or separating
factor components. With FLINT enabled, Studio factors rational source
polynomials and verifies the exact product and multiplicities. When a direct
factorization gives no chart, the search can use a checked reduced Gröbner
basis to expose nonreduced combinations of the source equations. Only factors
vanishing at the exact initial jet are tried. For real-analytic trajectories a
finite product can vanish identically near an anchor only if at least one
factor vanishes identically there.

Every accepted chart must pass the same nonzero dependent-coordinate
Jacobian, tangency, supplied-jet, and original-residual checks as a regular
implicit chart. The main result describes one verified chart, with
`chart_method="automatic_regularized_implicit_rate_chart"` when the original
contact searches needed this fallback. The `regularized_branch_count` and
`chart_certificate.singular_rate_regularization` describe the factored
assignments with verified charts. At an intersection several assignments can
pass for a position and velocity, while a supplied acceleration may select
only one. When every branch is ruled out by an exact full-rank rate chart,
Studio reports `initial_jet_mismatch` with the generated jet for each branch.
The count is of verified factor assignments. The original
`source_jet_rank` is retained.

This search tries up to sixteen factor assignments for each set of source or
basis generators and uses the existing rational polynomial and analytic chart
bounds. An irreducible singular rate equation or an unrecognized branch can
remain unresolved.

[Singular-rate program and worksheet](../examples/differential-algebraic-equations/singular-algebraic-dae-rates)

## Implicit state charts with removable contact factors

A singular highest-derivative block can sometimes be bypassed by using a
velocity as a local coordinate and a state as an algebraically dependent
coordinate. For example, $x^2+x=v^2$ at $x=v=0$ defines $x$ implicitly
as a real-analytic function of $v$. The differentiated constraint is
$(2x+1)v-2v v'=0$. Exact cancellation gives the regular law
$v'=(2x+1)/2$, which yields a moving trajectory through the singular jet.
The original equations also admit a stationary trajectory at this anchor.

With FLINT enabled, the kernel tries a square first-order subsystem, solves its ambient
acceleration equations, and checks exact cross-product identities for the
reduced fractions. All reduced denominators must be nonzero at the initial
point. It then selects a nonsingular dependent-coordinate block that includes
a nonlinear state variable. The chart verifier checks tangency, each
original source equation, and every supplied derivative. The certificate for
`automatic_implicit_state_graph_with_removable_contact` records the raw
velocity determinant, reduced denominators, and exact accelerations. A separate
verified stationary trajectory is recorded when available. The
`stationary_alternative_verified` field indicates that proof.

The search is bounded by the declared jet ring and tries up to 24 square
first-order subsystems. A contact singularity whose pole cannot be removed
by exact fraction reduction requires another chart or a different method.

[Implicit-state contact program and worksheet](../examples/differential-algebraic-equations/implicit-state-contact)

## Supplied implicit chart

Pass `chart=[q;w]`, `initial=P`, `rates=F` and `embedding=E`. List the independent chart coordinates first and dependent coordinates last. Give one exact rational rate per independent coordinate and one exact rational embedding per DAE state. Give one `constraints` polynomial for each dependent chart coordinate. The optional `time` declares a shared clock of rate one, with `time_initial` defaulting to zero. `initial_jet` optionally checks that all generated derivatives agree with a specific exact jet. Use `symexact` for integral matrices or `symexactmatrix` for rational matrices written as strings.

At the anchor Studio verifies the chart equations exactly and proves the Jacobian with respect to the dependent coordinates is nonsingular. The analytic implicit-function theorem supplies a local graph. Studio computes the dependent rates from that Jacobian and checks chart tangency. It applies the chart vector field successively to the embedding to obtain all requested derivative orders, and checks every source residual using exact polynomial identities in the chart ideal. If plain ideal membership is insufficient, Studio adds a localization variable on the nonzero chart determinant and source denominators and retains the corresponding certificates. Because the guard is nonzero at the exact anchor, the analytic ODE existence and uniqueness theorem applies in the chart. There is no computed radius of validity. The optional FLINT backend enables multivariate rational reductions.

The `value` matrix gives the verified chart jet formulas and `initial_jet` gives their exact anchor values. `chart_rates`, `chart_determinant`, `determinant_at_anchor`, `source_jet_rank`, `source_jet_singular`, `unique_in_chart`, and `chart_certificate` give the evidence. Ranks use the highest active derivative of each state, with a minimum of order one. The native bounds are eight source symbols, eight chart symbols, one to four implicit coordinates and up to twelve residuals. A localization variable also counts toward the chart limit, and the exact polynomial work allowance applies. Failed premise checks and unresolved local membership have no certified value. General chart discovery and uniqueness over all singular DAE branches are outside this operation.

[Paired program and worksheet](../examples/differential-algebraic-equations/analytic-singular-dae-lifts)

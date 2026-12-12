# Exact first-jet decomposition and prolongation of polynomial DAEs

Use `sympoly("dae_decompose",F,X,options(velocities=V))`. Set each
polynomial residual in the column `F` equal to zero. Give up to twelve
residuals in any equation order. Regular first-jet analysis uses one
residual per state. The state symbols in `X` and the
corresponding first derivatives in `V` must be distinct. An optional
`time=t` gives the explicit clock derivative one. Optional `parameters=P`
declares constant real symbols. Optional `nonzero=G` restricts the
domain to points where each listed polynomial is nonzero.

For instance, `[u-x;z^2-1]` with states `[x;z]` and velocities
`[u;w]` gives two regular components with `u=x` and `w=0`.
Adding the restriction `nonzero=z+1` retains the positive sheet.
See the [program and worksheet](../examples/differential-algebraic-equations/exact-dae-decomposition).

## Regular first jets

Verified exact square-free normalization removes repeated factors
before forming jets when a checked factorization is available. The
normalization preserves the polynomial zero sets and is recorded in
`data`.

Studio forms the tangent residual column by keeping every residual
that contains a velocity symbol and differentiating every velocity-free
residual once. It computes the exact velocity Jacobian of that column.
On the domain where its determinant is nonzero, the accelerated flow
keeps the tangent residuals constant. One direct certificate verifies
that the Jacobian times the Cramer numerator vector plus the determinant
times the horizontal time derivative is zero as a polynomial identity.
The derivative of each velocity-free original residual is its tangent
equation, so the regular flow also preserves the original constraints.

The regular first-jet ideal is saturated by the determinant and all
declared nonzero restrictions. Studio uses its verified ordinary
primary decomposition on the saturation and checks differential
invariance of each retained minimal prime. A regular real first jet
on this domain gives a local smooth solution of the original
constraint equations. Its coordinates and the domain conditions
still need to be supplied for a specific numerical initial value.

## Singular first jets

Studio separately studies the determinant-zero part with the original
equations, the tangent equations and the declared restrictions. When
the internal ring has room for one acceleration symbol per state, it
also adds the differentiated tangent equations with those new symbols
left unspecified. When these extra symbols exceed the ring budget, it instead adds the necessary Cramer-minor equations for a solvable singular system. A verified unit ideal excludes singular smooth jets.
For `u^2-t=0`, a singular jet forces `u=t=0` and the acceleration
equation becomes `0=1`. This excludes twice continuously
differentiable trajectories through that jet.

A nonunit singular candidate locus is refined by verified ordinary
primary decomposition. Its radical components cover the zeros of the
necessary projected equations. On each component Studio checks one of
two local smooth realization certificates.

- If a candidate radical contains a regular prime, it attempts to
  divide the Cramer numerators by the determinant modulo that prime.
  The exact membership identities must yield polynomial accelerations.
  It verifies that the resulting first-jet vector field is tangent to
  the entire prime and records the derivative of the determinant on
  the candidate. A nonzero constant remainder proves transverse passage
  at every jet of that component. For `u^2-x=0`, `u'=1/2` explicitly
  extends the regular vector field through `x=u=0`.
- Otherwise it looks for a persistent polynomial jet graph. Each
  additional graph equation must also vanish on the original candidate
  component, verified by exact ideal membership. A smaller or empty
  persistent graph may miss genuine rank-changing trajectories. In that
  case the corresponding candidate remains unresolved.

The original nonzero guards continue to apply. An exact candidate on
which a guard vanishes identically is outside the declared domain.
The result certifies existence of a local smooth trajectory through each
covered admissible real jet. A crossing certificate gives a particular
continuation, and the report does not classify all continuations
through the same singular jet.

[Mixed-rank program and worksheet](../examples/differential-algebraic-equations/mixed-rank-dae-strata)

## Hidden constraints and polynomial jet graphs

An identically zero original tangent determinant or a rectangular
residual column can lead to higher-index constraints. The jet-graph
route orders velocity variables before state variables in a lexicographic
Gröbner basis. The velocity-free part gives every polynomial consequence
in state, clock and parameter coordinates. State constraints must
persist, so Studio adjoins their total derivatives after exact
reduction. A relation in clock and fixed parameters alone must hold
throughout a time interval. Studio adjoins all of its polynomial
clock coefficients. Every added equation has a reduction identity
showing which consequence it represents. If tangency stops making
progress, a verified square-free normalization of an inferred equation
can expose a hidden constraint such as `z=0` from `z^2=0`.

A unit ideal excludes any smooth trajectory. At a fixed point with
a triangular polynomial graph, each pivot variable has a polynomial
formula in free variables. Studio checks that parameter constraints
are independent of advancing time and that the declared clock is free.
All velocity-free rows satisfy the exact tangency identities modulo
the first-jet ideal. For any real admissible first jet, choose smooth
free velocity controls passing through the specified initial values.
Substitute the graph formulas into the free-state equations and solve
the resulting local smooth ODE. The tangent identities ensure that
the dependent states have the required velocities. This proves local
realization of any point on the reported graph satisfying the nonzero
restrictions. A guard vanishing on the whole graph gives an empty
admissible result.

Read `jet_graph_verified`, `prolongation_rounds` and
`free_velocity_count`. The prolongation count is the number of
effective rounds on the first-jet ideal, rather than a generic DAE
differentiation index. The `data` field contains the ordered
indeterminates, each Gröbner basis, membership certificates and
tangency identities, and the free velocity symbols. A successful
singular chart uses `singular_status="resolved_by_jet_closure"`.

The graph route allows up to eight effective rounds within the
standard exact polynomial and certificate work limits. At a
nongraph fixed point the necessary equations can remain insufficient
for smooth realization. The regular route also handles square systems
whose tangent determinant has a nonempty regular domain and separates
their singular consistency checks.

The reduction uses the same local principle as geometric DAE
regularization. It supplies an explicit ODE on a verified constraint
manifold when the graph checks succeed. [Rabier and Rheinboldt](https://citeseerx.ist.psu.edu/document?doi=faa7d47be4e540d45369e0ee6c2493d76b3a396c&repid=rep1&type=pdf)

[Higher-index program and worksheet](../examples/differential-algebraic-equations/high-index-dae-jet-closure)

## Rational jet graphs on declared domains

Each prolongation first restricts to the declared nonzero set using an
auxiliary inverse equation. Exact elimination retains the consequences in
the first-jet coordinates. An admissible smooth solution stays in this open
domain near the initial jet, so the retained state constraints can be
differentiated there.

When the stabilized basis is triangular and affine in each of its pivots,
Studio can read it as a rational graph. Each row is reconstructed as
`denominator*pivot - numerator`. The numerator and denominator only
depend on later variables in the lexicographic order. A proof shows that
each denominator is nonzero everywhere on the admissible graph. It may
use a constant, a strict sign bound from even monomials, divisibility of
the declared nonzero guard, or a unit-ideal identity for a vanishing pivot
on the allowed domain. Failed proofs leave the unresolved jets visible.

The rational formulas are smooth around each covered real jet. Evaluate
pivots in reverse order, prescribe smooth free velocity controls through
their initial values, and integrate the free-state ODE locally. The
verified tangency equations determine the derivatives of the dependent
states in the same reverse order. This certifies local realization on the
guarded graph. It does not classify a possible trajectory through a point
at which a required denominator vanishes.

Read `jet_graph_kind` to distinguish rational and polynomial graphs.
The exact formulas and nonvanishing evidence are in
`data` under `jet_closure_certificate.rational_pivot_formulas`.
For mixed-rank candidates the same evidence is recorded in the
corresponding persistent graph certificate.

[Rational higher-index DAE program and worksheet](../examples/differential-algebraic-equations/rational-dae-jet-graph)

A first jet can have an invertible velocity system even if the reduced
basis does not separate by velocity. Studio can select a full square
affine velocity block, verify its coefficient identity and prove its
determinant is nonzero on the declared first-jet domain. Cramer's rule
supplies the velocity numerators. Exact localization checks both that the
solved velocity equations follow from the stabilized basis and that every
basis row follows back from the solved chart. Any state equations must
still have a checked triangular graph and the prolongations must have
verified state tangency. The certificate keeps the coefficient matrix,
determinant proof and both ideal membership directions.

For example, the equations `xu+yv=1` and `yu−xv=0` give velocities
`(u,v)=(x,y)/(x²+y²)` on `x²+y²≠0`. The same block can be certified
together with a constrained state `z=x²` whose derivative is recovered by
prolongation. The `coupled_velocity_block` in
`data.jet_closure_certificate` records the rational velocity formulas.

[Coupled DAE velocity program and worksheet](../examples/differential-algebraic-equations/coupled-dae-velocity-graph)

A guarded affine block can also have fewer pivots than velocity
coordinates. Studio searches for a nonvanishing square minor, leaves the
remaining velocities as smooth controls, and repeats the equivalence
checks for the resulting chart. The extra equations must hold for these
free controls on the stated domain. An unresolved nonlinear constraint
on a control prevents the chart from certifying the whole first jet.
The `pivot_velocity_symbols`, `free_velocity_symbols` and
`velocity_numerators` in the block certificate specify the solved
coordinates, the controls and the numerator for each pivot in order.
The right-hand column includes the terms moved to the right for free
controls.

[Controlled affine DAE program and worksheet](../examples/differential-algebraic-equations/controlled-affine-dae-velocity-graph)

## Reading the result

- `value` lists each retained regular prime or verified graph generator beside its
  one-based component number. `components` encodes the same grouping.
- `velocity_jacobian_determinant` is the common denominator for the
  column `acceleration_numerators`. `regular_domain_factor` combines
  the determinant with the declared nonzero restrictions.
- `regular_complete=1` certifies the regular decomposition.
  `singular_status="excluded"` records an empty admissible singular locus.
  `singular_status="resolved_by_stratification"` gives a complete
  singular cover on the declared domain. The fields
  `regular_component_count` and `singular_component_count` count the
  certified components. Unresolved candidates retain partial status
  even when other components are verified. The singular realization
  proofs appear under `singular_certificate.realization_cover` in `data`.
- `data` includes the exact tangent equations, regular closure and
  prime evidence, and the separate singular consistency proof.
  `singular_acceleration_checked` records whether acceleration
  symbols fitted within the exact polynomial ring.

The current route accepts up to seven state, velocity, clock and
parameter symbols in total and up to four nonzero polynomials. Exact
jet polynomials are bounded by degree 24 and 256 terms. Ordinary
primary-decomposition and certificate work limits also apply. These
certificates are algebraic over the rationals. Real point counting,
nongraph singular branches without a polynomial continuation, and
higher-index systems outside the verified strategies require
additional analysis.

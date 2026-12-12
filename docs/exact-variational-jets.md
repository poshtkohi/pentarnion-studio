# Exact variational jets

Use `sympoly("variational_jets",L,J)` for an exact real polynomial
Lagrangian. Each row of `J` contains independent symbols for a
coordinate and its successive time derivatives. Three columns
describe a first-order Lagrangian and retain derivatives through
order two. Five or seven columns describe a second- or third-order
Lagrangian and retain derivatives through orders four or six. The
eight-symbol limit allows two first-order coordinates or one higher-order
coordinate, with
any remaining symbols available for time or parameters.

Optional `options(time=t,parameters=P)` declares explicit time and
constant parameters. The Lagrangian can involve only its input
orders and declared time or parameters.

`value` is the Euler–Lagrange residual with sign convention
`partial(L,q) - D partial(L,q') + D² partial(L,q'')` at order two.
`momenta` holds the boundary momenta, with one row per coordinate and
one column per boundary variation order. The kernel independently
checks the equations by differentiating those momenta and forming
the alternating sum. `highest_derivative_hessian` gives the exact
Hessian with respect to the highest derivatives in the Lagrangian.

`energy` is the sum of the boundary momenta times the next derivatives,
minus `L`. The kernel verifies `D(energy) + partial(L,t) + value·q' = 0`
identically. `time_translation_invariant=1` means `partial(L,t)=0`,
so the energy is conserved along smooth solutions of the equations.
The operation derives equations without assuming that they can be
solved for the highest derivatives.

[Program and worksheet](../examples/geometry-and-physical-models/exact-variational-jets)

## Rational actions

For an unconstrained real rational Lagrangian, use `options(rational_action=1)`
with the same first-, second- or third-order jet layout. With the native FLINT
backend, Studio differentiates using the exact quotient rule and independently
compares the boundary-momentum recurrence with the alternating Euler–Lagrange
sum. It verifies the energy identity in the same rational field.

`lagrangian_denominator` gives the normalized denominator of the action.
`denominator_guards` lists exact nonzero conditions that also retain original
source exclusions after cancellation. The derived equations, energy and
momenta apply on this domain. Polynomial constraints and Noether generators
use the polynomial action route.

[Rational action program and worksheet](../examples/geometry-and-physical-models/rational-variational-actions)

## Exact holonomic constraints

For any supported Lagrangian order, add `constraints=G` and optionally
`time=t`. For a first-order action the formulas reduce to the acceleration
system below. Each row of `G` is set equal to zero and may use positions,
time and parameters. Given positions and velocities satisfying
`constraint_values=0` and `constraint_tangent=0`, the acceleration and
multipliers are determined on the chart where
`constraint_determinant` is nonzero. This determinant is an explicit
domain condition. A symbolic regular chart does not prove that its
domain contains a real initial point.

The constraint sign convention comes from the augmented density
`L+λᵀG`. Write `E=F−Ma` for the unconstrained Euler–Lagrange residual,
`J=∂G/∂q`, and `D²G=Ja+β`. The reported KKT matrix and right-hand
side encode `Ma−Jᵀλ=F` and `Ja=−β`. The acceleration, multiplier and
reaction columns are returned as polynomial numerators over the
shared determinant. The kernel checks the linear solve, all constrained
Euler–Lagrange equations and second tangency independently. An
identically singular block keeps its equations and has no solution
numerators.

With `Δ=constraint_determinant`, the two exact work identities are

    Δ D(energy) = −Δ ∂L/∂t + Δ v·reaction
    Δ v·reaction = −(Δ λ)ᵀ ∂G/∂t + (Δ λ)ᵀ DG

The report supplies the numerator of each rate, including the moving
constraint power. The second term on the right of the second identity
vanishes on tangent states. A stationary constraint therefore does no
work along an admissible motion. The existing time_translation_invariant flag describes L alone. The moving-constraint power can be nonzero even when that flag is 1.

When a Noether generator is supplied
as well, the charge requires exact tangency to the holonomic constraint
ideal. Inconclusive tangency leaves the charge unavailable.

For a Lagrangian of order $m$, the highest solved jet is $q^{(2m)}$.
The KKT block uses the signed Hessian $(-1)^{m+1}\partial^2 L/\partial(q^{(m)})^2$
and the constraint Jacobian. `constraint_prolongations` displays
$G,DG,\ldots,D^{2m}G$ in column order. `constraint_highest_jet_numerators`
holds the common-denominator solution for the highest jets. The solver
verifies the substituted Euler–Lagrange, top tangency, work and energy
identities. The original acceleration numerator field applies to order one.

Supply `constraint_anchor=A` to test a column of exact rational values.
For each coordinate row, supply orders zero through $2m-1$ in order. Then
supply explicit time and the declared parameters, if present. The kernel
evaluates every lower constraint prolongation and the chart determinant at
that point. A zero residual column and nonzero determinant give
`constraint_anchor_status="analytic_local_flow_verified"`. The rational
companion system is analytic near the anchor, and the verified top
tangency preserves the compatible lower constraints. The result contains
the highest jets and multipliers there. It certifies local existence and
uniqueness on this regular constrained chart, with no radius of validity.
An incompatible lower jet or a vanishing determinant gives its own anchor
status. A symbolic singular KKT block remains unresolved.

[First-order holonomic constraint program and worksheet](../examples/symbolic-calculus-and-series/exact-holonomic-variations)
[Fourth- and sixth-order constraint program and worksheet](../examples/symbolic-calculus-and-series/higher-order-holonomic-actions)
[Constrained variational principle (Marsden and West)](https://www.cds.caltech.edu/~marsden/bib/2001/09-MaWe2001/MaWe2001.pdf)

## Algebra-valued densities with an explicit real linear functional

Let `L_A(q,q',...)` take values in a declared finite-dimensional real
algebra A. Fix an ordered basis and a real linear functional λ. For
variations with compact support, or with the usual fixed endpoint jets,
define stationarity of the chosen action by

    S_λ[q] = ∫ λ(L_A(q,q',...)) dt,
    δS_λ[q] = 0.

Only the projected real density enters the variation. This defines a
stationary problem for the chosen λ. Other functionals can give different
equations, and there is no minimization of the unordered algebra output.

Use `symcomponents(L_A)` to obtain the ordered coefficient column. Specify
λ as an exact rational row with `symexactmatrix`, multiply row by column,
then index the single scalar entry. Pass that scalar to
`sympoly("variational_jets",...)` when it is an exact rational polynomial
within the supported jet layout. The chosen bracketed products are
evaluated with the declared multiplication table before applying λ.
If the basis changes with matrix T whose columns are the new basis
vectors in the old coordinates, the same functional uses the row
`λ*T` on the new coefficient column.

The example projects one quaternion density onto its scalar and i
coordinates and verifies the two different Euler–Lagrange equations
and energy identities. An octonion example projects onto its e7
coordinate and verifies how regrouping the inputs changes the sign
of the scalar residual.

[Scalarized actions program and worksheet](../examples/geometry-and-physical-models/algebra-valued-variational-scalarization)


## Noether charges

Supply `generator=Q` with one polynomial component per coordinate. A
vertical point generator varies the position and fixes the time coordinate.
Its components may depend on declared time, positions and constant
parameters. An optional scalar `boundary=B` may use jets through one order
below the Lagrangian order. The default boundary term is zero.

The operation computes the exact defect `pr_Q(L)−D(B)` and independently
verifies `D(J)+Σ Q_a E_a = pr_Q(L)−D(B)`, with
`J=Σ p_(a,k) D^k(Q_a)−B`. The charge is available only when the defect
vanishes as a polynomial. Then `noether_verified` is 1 and `noether_charge`
is conserved along smooth Euler–Lagrange solutions. A nonzero defect
gives `noether_status="disproved"` for the supplied generator and
boundary, with the defect returned as a symbolic scalar. The routine
checks supplied symmetries without searching for arbitrary generators.

[Conserved-charge program and worksheet](../examples/geometry-and-physical-models/exact-noether-charges)
[Noether's identity and conservation laws (Olver)](https://www-users.cse.umn.edu/~olver/ln_/cvc.pdf)

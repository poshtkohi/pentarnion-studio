# Exhaustive spatial orbit classification for radial polynomial fields

Use `sympoly("classify_radial_orbits",F,X)` with unconditional exact real
rational polynomial field and state columns. The first two states
are rotation coordinates. The remaining states form a linear system
forced by polynomials in the rotation coordinates.

~~~text
s = x² + y²
x' = x h(s) − omega(s) y
y' = y h(s) + omega(s) x
z' = A(s) z + P(x,y)
~~~

The kernel checks the entire field. It accepts three to eight states,
radial polynomials of degree at most 32 and forcing of total degree at
most eight. It requires a proof that $A(s)$ has no eigenvalue on the
imaginary axis for every $s\geq0$. All input coefficients are rational.

## Exact polynomial charts

Use `sympoly("classify_radial_orbits",F,X,options(chart=C,inverse=I))`
when the equations are written in different coordinates. Both maps
are exact polynomial columns in the same ordered symbols as `X`.
In the chart those symbols stand for original coordinates. In the
inverse they stand for the new coordinates. For example, the global
shear `chart=[x+z^2;y;z]` has inverse `[x-z^2;y;z]`.

Studio checks both polynomial composition identities and constructs
the pushed-forward field $[(D C) F]\circ I$. This global bijection
preserves the complete periodic set and least periods because the
maps leave physical time unchanged.

## Radial and transverse certificates

The radial equation is $s'=2s h(s)$. Every periodic solution of this
scalar equation has constant $s$. When $h$ is nonzero, an exact
Sturm count and root isolation give all positive roots of $h$.
Studio checks at each isolated root whether `omega` also vanishes
using the common polynomial factor. A zero angular rate leaves a
circle of base equilibria. The axis is stationary as well. When
$h=0$ identically and `omega` is nonzero, every positive squared
radius outside its isolated angular zeros rotates. In either case the
base least period is exactly $2\pi/|\omega(s)|$. For an isolated
rotating radius, exact rational interval evaluation and Sturm
refinement give a positive lower and upper bound on this period.

For a constant lift matrix, Studio checks the characteristic polynomial
by the exact Faddeev–LeVerrier recurrence and Cayley–Hamilton identity.
A polynomial $E(\lambda^2)+\lambda O(\lambda^2)$ has a
nonzero imaginary root exactly when $E$ and $O$ have a common
strictly negative real root. Exact Sturm variations check that
condition, and the constant term excludes a zero eigenvalue.
[Faddeev–LeVerrier recurrence](https://doi.org/10.1016/0024-3795(93)90214-9)

For a variable $A(s)$, the kernel proves one of the following cases.

- For a triangular matrix, every diagonal polynomial is nonzero on
  the nonnegative real axis.
- A common radial multiplier is nonvanishing on the nonnegative real
  axis and the constant matrix it multiplies is hyperbolic.
- For a dense matrix, exact polynomial margins give strict row
  diagonal dominance throughout the nonnegative real axis. The margins
  bound off-diagonal magnitudes by summing absolute monomials. A
  hypothetical imaginary eigenvalue violates its eigenvector equation
  in the largest-magnitude component.

On a rotating circle with period $T$, the transverse equation is
forced by a $T$-periodic function and its homogeneous solution
operator is $e^{T A(s)}$. Hyperbolicity makes $1$ absent from the
spectrum of that operator, so the time-$T$ map has one fixed point.
The same conclusion for periods $k T$ excludes additional lifts
with longer return times. At a stationary base point the only
periodic lift is an equilibrium. The rotating plane therefore fixes
the least period of each spatial orbit.

Studio can also construct a rational orbit embedding. At a fixed
radius, rotation and the lift matrix preserve homogeneous forcing
degree. The kernel solves each coefficient system over `Q(s)`,
checks its cross-multiplied equations, and verifies the reported
denominators have no nonnegative roots. It substitutes $s=x^2+y^2$
and composes with the inverse chart if supplied.

## Results

- `coverage_complete=1` certifies exhaustion.
  `orbit_count` counts distinct orbits, with `-1` for a continuum and
  `-2` for unresolved coverage. `chart_verified=1` confirms the
  supplied composition identities.
- `radius_squared_intervals` gives isolated periodic squared radii,
  each as `[left,right,multiplicity]`.
  `stationary_radius_squared_intervals` gives the positive stopped
  radii. `stationary_continuum=1` identifies an identically stationary
  base.
- `angular_polynomial` and `radius_squared_variable` describe the
  exact rate. `least_period_over_pi_formula` gives the exact period
  divided by π on the admitted radii. `period_over_pi` holds a common
  rational multiplier when the angular rate is constant.
- `period_over_pi_intervals` has one row `[lower,upper]` for each
  isolated periodic radius, aligned with its radius row.
- `orbit_embedding_materialized=1` means that `value` contains the
  lift graph and `orbit_embedding` contains its original coordinates.
  If constructing the graph reaches the symbolic budget, the verified
  orbit count and period results remain usable. `data` includes the
  Sturm, sign, transverse and available graph-denominator evidence.

Failed chart identities, unsupported lift structures and resource
limits can leave coverage unresolved. `scan_spatial_orbits` covers
other supported fields in a bounded region and positive-period window.

[Direct radial example](../examples/validated-dynamics/exact-global-radial-orbits) ·
[Nonlinear chart and dense lift example](../examples/validated-dynamics/conjugated-spatial-orbits) ·
[Variable-rate example](../examples/validated-dynamics/variable-rate-spatial-orbits)

# Mixed special-function derivatives and automatic Newton branches

## Mixed analytic derivatives

Supply `derivatives=symexact([dz;dp1;...])` to
`symadvanced("special_function_enclosure", Z, options(...))`. The first
entry is the argument order and subsequent entries match the parameter
rows. The total order is at most eight. Omit `order` and `parameter`
when supplying the multi-index. The output reports `derivative_multi_index`,
total `derivative_order`, and `derivative_parameter=-1` for a mixed partial.

Hypergeometric functions and Tricomi U use rigorous univariate directional
jets. Exact integer combinations extract the required multivariate Taylor
coefficient. The combinations have no finite-difference step size. The
existing principal-cut tests remain in force. In particular, mixed Gauss
parameter differentiation requires the whole argument rectangle to satisfy
`|z| < 7/8`. The backend can remain inconclusive when a Tricomi jet crosses a
removable parameter singularity it cannot enclose.

Hurwitz mixed partials use the shift-derivative identity and analytically
deflate its removable pole. Bessel derivatives use the first argument
recurrence for each family and analytic order jets. In particular, Bessel Y
and K remove the exact zero of the sine denominator at an exact integer
order. A box that contains an integer in its interior can remain inconclusive
for these two families. The enclosure now also supports argument jets of
`erf`, `erfc`, `sinpi`, `cospi`, `sincpi`, and `dilog`.

See [FLINT's complex hypergeometric series](https://flintlib.org/doc/acb_hypgeom/index.html)
and [FLINT's complex power series](https://flintlib.org/doc/acb_poly/index.html).

## Nonalgebraic asymptotic enclosure

Use `function="erfcx_asymptotic"` with a positive real argument interval,
zero imaginary interval and optional `terms=1..64` (default 12). This encloses
the scaled complementary error function `exp(x^2)*erfc(x)` without separately
computing the two ill-scaled factors. It integrates the signed Taylor remainder
of `exp(-t^2/(4*x^2))` against the standard exponential weight on the positive
axis. The exact function lies between the two consecutive asymptotic
truncations. At small arguments the bound can be wide.

[Program and worksheet](../examples/symbolic-calculus-and-series/mixed-special-function-jets)

## Automatic real Newton branches

```p
syms x y g real;
record r=sympoly("ramified_series",(y-x)^2-2*x^3*(1+x),[x;y],
    options(auto_refine=1,leading=1,generator=g,branch=2,terms=5));
```

With `auto_refine=1`, Studio constructs the Newton polygon edges and exactly
factors their leading polynomials. The optional rational `leading` filters
the first edge. A multiple rational root is shifted and refined recursively.
An exact zero remainder branch is retained, including the identically zero
branch. A real algebraic *simple terminal root* is represented by its
irreducible `field_polynomial` and an exact Sturm `field_isolator`.
The coefficients in `value` are power-basis polynomials in the supplied
fresh symbol `generator`. Studio verifies the residual modulo this
irreducible polynomial. As with manual mode, use the reported `valuation`
and `ramification` to interpret the coefficient grid.

`branch_count` and `branches` describe the verified leaves, and
`branch` selects a one-based leaf. Leaves are discovered in increasing
valuation at each stage, in deterministic factor order and then increasing
real root order within each factor. `unresolved_count` reports unsupported
or resource-bounded branches. A returned leaf remains verified if another
leaf is unresolved. `exact_branch=1` means the finite polynomial on
the reported grid is an exact identity and has zero residual.

The mode uses the optional FLINT backend. Limits include total input degree 24,
ramification 16, final field degree eight, 32 selected-series terms, 32
reported leaves and 128 search nodes. Set `max_depth=0..8` to bound successive
rational shifts. The operation follows the positive real approach and also
works at positive infinity with `at="infinity"`. Newton refinement past
a multiple algebraic intermediate root and complex branches remain open.

[Program and worksheet](../examples/symbolic-calculus-and-series/automatic-newton-branches)

# Exact series recurrences

Use `sympoly("reconstruct_recurrence",samples,n,options(...))` to search
for a polynomial recurrence for a supplied rational power-series prefix.
The samples are ordinary coefficients of powers starting at degree zero.
Provide 6–128 exact rational entries as a vector using `symexactmatrix`.

The result `value` contains `[P0; ...; Pr]`, the polynomials in
`Σ Pk(n) a[n+k] = 0`. Set `max_order` from 1 to 4 and `max_degree`
from 0 to 4. The defaults are 4 and 2. `holdout` (default 3) reserves
the last coefficients from the fit. The engine searches increasing
order and then increasing polynomial degree. It requires enough
training equations and a one-dimensional exact kernel for the selected
model, up to a scalar. It checks those equations a second way and then
substitutes the withheld coefficients. If the first uniquely fitted
candidate fails, the report identifies the first failing index; a
later candidate does not get chosen based on those withheld data.

A verified fit is evidence about the given prefix. It does not establish
the recurrence for the full series or select a unique extrapolation
at indices where the leading recurrence coefficient vanishes.

Use `sympoly("operator_series_recurrence",A,[x;n])` when the polynomial
differential operator is known. The coefficient column `A` is ordered
by derivative from order zero upwards, through order 8. Its entries may
use `x` through degree 16. `equation_offset` is the coefficient-power
shift used to express the recurrence with nonnegative coefficient
indices. Each earlier equation is a row of `initial_constraints`,
acting on `[a[0],a[1],...]`. The recurrence is verified by applying the
operator directly to monomials. Together with the initial constraints
it gives the formal power-series equations at the origin.

[Program and worksheet](../examples/symbolic-calculus-and-series/exact-series-recurrences)
[Guessing with Little Data](https://arxiv.org/abs/2202.07966)
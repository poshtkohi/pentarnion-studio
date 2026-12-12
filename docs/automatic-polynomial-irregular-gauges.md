# Automatic polynomial graph gauges at irregular poles

Use `symadvanced("irregular_riccati_connection", A, options(rays=R))`
for two-dimensional systems \(Y'=A(u)Y\) in the reciprocal coordinate
\(u=1/z\). Give four exact real rational coefficient rows for
\(A_{11},A_{12},A_{21},A_{22}\), in that order. Each row starts at degree
zero and has at most eight coefficients. Give \(\Re u,\Im u\) as the two
columns of the two nonzero ray rows. Optional `bridge`, `bits`, and
`max_steps` have the meaning used in
[polynomial sector connections](irregular-polynomial-connections.md).

Use [primitive polynomial gauges](primitive-polynomial-irregular-gauges.md)
with `rational_graph=1` for invariant vectors with both components nonconstant.

## Discovering and checking the gauge

Write \(A=\left(\begin{smallmatrix}a&b\\c&d\end{smallmatrix}\right)\)
and \(h=d-a\). A line of the form \((1,f(u))^T\) is invariant exactly
when \(f'=c+hf-bf^2\). The kernel searches for a rational polynomial \(f\)
in both coordinate charts. If \(b=0\), the linear equation either gives
an antiderivative or a descending coefficient recurrence.

For \(b\ne0\), set \(s=bf-h/2\). The equation becomes
\[
 s^2+s'-\frac{b'}{b}s
 =bc+\frac{h^2}{4}+\frac{b'h}{2b}-\frac{h'}{2}.
\]
If the polynomial part of the right side is zero, a polynomial \(s\)
must be zero. Otherwise \(s^2\) fixes its leading degree and its two
possible leading coefficients. At orders at least \(\deg(s)\), neither
\(s'\) nor \(b's/b\) can contribute. Matching those orders determines
the remaining coefficients of \(s\) by exact rational arithmetic.
Exact division recovers \(f=(s+h/2)/b\) and substitution checks the
whole Riccati equation. Thus an absence report excludes both polynomial
graph charts on the stated domain.

With \(T=\left(\begin{smallmatrix}1&0\\ f&1\end{smallmatrix}\right)\)
in the selected coordinate order, the code verifies
\(AT-T'=TB\), where \(B\) is upper triangular with diagonal
\(a+bf,\ d-bf\) and upper entry \(b\). Integration of the exact diagonal
polynomials gives the two exponential modes. If \(b\ne0\), the solver
uses exact comparison to require leading exponential decay on both rays.
It then uses validated Taylor transport and tail bounds to enclose the
connection \(Y_B=Y_A C\). The same exact single-valued gauge acts on both
frames, so \(C\) is also the connection in the returned normalization
of the original system.

The matrix `gauge_coordinates` is one row of exact coefficients of
\(f\) in ascending powers of \(u\). `basis_swapped=1` means the two input
coordinates were exchanged before constructing \(T\).
`normalization_verified=1` certifies the exact gauge even if the
enclosure reaches a transport limit. Check `outcome == "enclosed"`
before using `value` as interval bounds. The graph-search guarantee is
specific to rational polynomial graphs in either of the two coordinate
charts.

The [script and worksheet](../examples/symbolic-calculus-and-series/polynomial-irregular-gauges)
recover the nonconstant gauge \(f=u\) from a coefficient family with no
common constant eigenline and enclose an independently known Gaussian
connection. They also check that neither polynomial graph chart exists
for an Airy system.

For background on invariant subspaces of differential systems, see
[Cormier, Singer, Trager and Ulmer, Linear Differential Operators for Polynomial Equations](https://singer.math.ncsu.edu/papers/LDOPE.pdf).

# Automatic constant bases at irregular poles

Use `symadvanced("irregular_auto_connection", blocks, options(rays=R))`
with the coefficient matrices of
\[
Y'=\sum_{m=m_0}^{m_1} A_m u^mY,\qquad u=1/z.
\]
Stack the exact real blocks vertically in ascending power order. Each
block is a square matrix of order 2 through 8, and there can be 1 to 16
blocks. `min_power` is \(m_0\) and defaults to zero. The
optional `imaginary_blocks` matrix supplies the imaginary parts with
the same shape. `rays` has two exact rows \([\Re u,\Im u]\). Omit it to request just the
verified constant triangular basis.
The `bridge`, `bits` and `max_steps` settings agree with the
[strict-upper sector operation](strict-upper-polynomial-connections.md).

The kernel searches for a common invariant line over \(\mathbb Q(i)\).
For \(A=X+iY\), the rational block realification
\(\begin{psmallmatrix}X&-Y\\Y&X\end{psmallmatrix}\) has characteristic
polynomial \(\chi_A\overline{\chi_A}\).
Exact factorization supplies real rational roots and nonreal
Gaussian-rational root pairs. Intersections of the exact eigenspaces
find all possible common eigenspace choices. After choosing a line,
the procedure repeats in the quotient. If the family originally has
a complete invariant flag, its images give a complete flag in the
quotient by any common invariant line. Thus the choice of line does
not obstruct the search. The determinant is nonzero because the
procedure constructs a basis with exact pivot operations.

When a basis \(S\) is found, the kernel verifies \(A_m S=S T_m\)
and the upper-triangular form of every \(T_m\). The exact rational
matrices `gauge_real` and `gauge_imaginary` give \(S\), and
`normal_form_real` and `normal_form_imaginary` give the stacked
\(T_m\). Each diagonal entry is integrated with zero constant to
form an exponential mode. If those primitives are polynomials of
degree at most eight, both supplied rays are strictly decaying for
every active coupling, and the contour fits the integration budget,
`outcome == "enclosed"` gives the connection matrix \(Y_B=Y_A C\)
in the discovered normalized sector frames. The \(k\)-th local
fundamental frame in the input coordinates is \(S E W_k\), with the
same \(C\). The `value` rows give the matrix entries in row-major
order and four interval bounds per entry.

`normal_form_outcome == "verified_constant_flag"` can be present
even when there is no connection enclosure. A diagonal logarithm
or another unsupported diagonal primitive, an invalid decay ray,
and exhausted numerical budgets are examples.
`no_common_flag_over_Qi` certifies absence of a complete flag in
this coefficient field. Variable basis transformations and frames
requiring algebraic extensions of \(\mathbb Q(i)\) are beyond this
constant-basis operation.

See the [script](../examples/symbolic-calculus-and-series/automatic-irregular-normal-forms/discover-constant-sector-basis.p)
and [worksheet](../examples/symbolic-calculus-and-series/automatic-irregular-normal-forms/discover-constant-sector-basis.pw)
for a reversed-coordinate Gaussian system and an incompatible pair
of individually split coefficient matrices.

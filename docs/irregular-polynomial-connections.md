# Certified sector connections for polynomial exponential modes

Use `symadvanced("irregular_polynomial_connection", modes, coupling, options(...))`
to connect two triangular fundamental frames near an irregular pole. The
coordinate is `u = 1/z`. The system in that coordinate is

\[
\frac{dY}{du}=
 \left(\operatorname{diag}(P_1'(u),\ldots,P_n'(u))+G(u)\right)Y,
\qquad
G(u)=\begin{pmatrix}0&G_{12}(u)\\0&0\end{pmatrix}.
\]

For coefficient blocks in the original basis, use [automatic constant basis discovery](automatic-constant-irregular-normal-forms.md). For a two-state system with a nonconstant polynomial graph gauge, use [automatic Riccati normalization](automatic-polynomial-irregular-gauges.md).

Enter the real coefficients of the exact polynomials \(P_i\) in the rows
of `modes`, starting at degree one and ending at degree at most eight.
Enter the exact Laurent coefficients of each upper-right entry in a
row of `coupling`, in row-major order within that block. The options
are:

- `split` gives the size of the first block. The total order is 2–8.
- `rays` gives \([a_{\rm re},a_{\rm im}]\) and
  \([b_{\rm re},b_{\rm im}]\) as the rows of an exact 2-by-2 matrix. Both
  directions are nonzero and must give strict leading exponential decay
  for every nonzero coupling.
- `min_power` is the first Laurent exponent, from −8 to 8, with default
  0. Up to 16 consecutive coefficients can follow.
- `imaginary_modes` and `imaginary_coupling` supply optional imaginary
  coefficient matrices of the corresponding shapes.
- `bridge` gives up to 12 exact \([\Re u,\Im u]\) vertices traversed
  from ray B to ray A. With a Laurent pole, choose vertices so that the
  finite segments avoid \(u=0\). Paths with different windings can give
  different connection matrices.
- `bits` specifies the target quadrature accuracy from 32 to 512.
  The default is 128.

Write each frame as \(\operatorname{diag}(e^{P_i})(I+V_\theta)\),
with \((V_\theta)_{ij}'=G_{ij}e^{P_j-P_i}\) and
\((V_\theta)_{ij}\to0\) on ray \(\theta\). The report gives
\(Y_B=Y_A C\), with \(C_{ij}\) equal to the integral of
\(G_{ij}e^{P_j-P_i}\) from infinity on B to infinity on A.
Check `outcome == "enclosed"` before using `value`.
The rows of `value` are the matrix entries in row-major order,
with columns for lower and upper real and imaginary endpoints.

For a ray \(u=\rho t\), the kernel checks the real part of the leading
coefficient of \(P_j(\rho t)-P_i(\rho t)\) in exact rational
arithmetic. It chooses a dyadic cutoff \(R\) and \(c>0\) such that
that real part is at most \(-ct^d\) for all \(t\ge R\). From
\(|\rho G_{ij}(\rho t)|\le Kt^M\), convexity of \(t^d\) and
concavity of \(\log t\) give the tail bound
\[
\frac{K R^M e^{-c R^d}}{cdR^{d-1}-M/R}.
\]
The cutoff must make the denominator positive. The kernel adds rigorous
bounds for both tails to FLINT's complex interval quadrature on the
finite polygon. `tail_certificates` records the two cutoffs and phase
degree for every integrated entry, along with the base-two exponent of
the certified error budget for each tail.

`common_pullback_degree` detects the greatest power-map degree dividing
every nonzero exponent of \(P_i\) and every \(m+1\) for a nonzero
coefficient of \(u^m\) in \(G\). In particular, if this degree is \(r\),
the system is the pullback through \(w=u^r\) of an exact polynomial-mode
Laurent system. The kernel checks and integrates the supplied paths in
\(u\), so the path geometry and any winding around the Laurent pole are
preserved.

See [the script](../examples/symbolic-calculus-and-series/irregular-polynomial-connections/certify-polynomial-sector-connection.p)
and [the worksheet](../examples/symbolic-calculus-and-series/irregular-polynomial-connections/certify-polynomial-sector-connection.pw)
for a shifted Gaussian connection and its quartic pullback. Use
[strict-upper sector connections](strict-upper-polynomial-connections.md)
for interacting triangular couplings. Equal exponential modes on a
nonzero coupling and connections across non-decay rays require other
normalization or continuation methods.

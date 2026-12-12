# Coupled irregular Stokes connections

Use `symadvanced("coupled_stokes_connection",modes,coupling,options(direction=ray))`
for triangular systems in which two off-diagonal couplings can interact.
The exact `modes` matrix has one `[real,imaginary]` row per
exponential mode. Put one row in `coupling` for each strict upper-triangular
position \((1,2),(1,3),\ldots,(n-1,n)\). A row contains coefficients of the
positive powers of \(w=z^r\) in that order. The options `imaginary_coupling`,
`pole_rank=r`, `bits` and `orientation` follow the
[block-triangular Stokes operation](irregular-stokes-connections.md).

The normalized equation is
\(z^{r+1}Y'=r(\operatorname{diag}(\lambda)+Q(z^r))Y\).
Each nonzero coefficient row creates an edge in the strict upper
triangle. Paths of up to two edges support both simple poles and logarithms.
Longer paths are supported when their internal poles cancel. Two or more
edges may produce a nonzero connection entry with zero direct coupling.
The operation accepts matrix orders 2–8, pole ranks 1–8, coupling degrees
of at most 16 and precision from 32 to 1024 bits.

## Certificate

Write \(Y=F(w)\exp(-\operatorname{diag}(\lambda)/w)\) with formal \(F(0)=I\).
For a direct coupling define \(N_{ij}=\mathcal B(Q_{ij})\) using the transform
\(w^m\mapsto \xi^{m-1}/(m-1)!\). Set \(b_{ij}=\lambda_i-\lambda_j\).
Then
\[
 (\xi-b_{ij})\mathcal B(F_{ij})
    =N_{ij}+\sum_{i<k<j}N_{ik}*\mathcal B(F_{kj}),
\]
where the star denotes Borel convolution. On an edge of a two-edge path,
exact division gives \(\mathcal B(F_{ik})=H_{ik}+R_{ik}/(\xi-b_{ik})\).
The solver verifies the division by reconstructing \(N_{ik}\). For the
path through \(k\) with \(c=b_{kj}\) and \(a=b_{ik}\), the numerator
contribution is
\[
 (N_{ik}*H_{kj})(\xi)-R_{kj}\int_0^\xi H_{ik}(t)\,dt
       + R_{ik}R_{kj}\log(1-\xi/c).
\]
This follows by subtracting \(N_{ik}(\xi-c)\) inside the convolution
with \(R_{kj}/(t-c)\). The first two terms are computed exactly.
The last term uses the logarithm continued from zero.

If \(c\) lies on the selected ray, the jump across its cut translates to
the upper Borel sum of \(F_{ik}\) multiplied by the \(k,j\) Stokes entry.
After subtracting this contribution in \(Y_-=Y_+S\), the \(i,j\) entry
of \(S-I\) is \(2\pi i\) times the remaining numerator evaluated at
\(b_{ij}\) with the clockwise trace. This residue contributes only
when \(b_{ij}\) lies on the selected ray. If \(b_{ij}\) lies beyond
\(c\) on that ray, \(\log(1-b_{ij}/c)\) has imaginary part \(+\pi\)
on the clockwise trace. The exact pole comparison uses the ray raised
to the pole rank \(r\).

The report field `borel_certificate` contains the exact rational part
and logarithm arguments and coefficients for the forward connection.
The field `value` gives real lower, real upper, imaginary lower and
imaginary upper bounds for each matrix entry in row-major order.
Native ACB arithmetic encloses the logarithms and the final matrix.
For the reverse orientation the solver inverts the unit upper-triangular
connection by substitution, retaining products of the off-diagonal jumps.

For modes \((2,1,0)\) and couplings \(Q_{12}=Q_{23}=w,\ Q_{13}=0\), the
\(1,3\) entry is \(2\pi i\log(-1)=-2\pi^2\) on the positive ray.
For longer coupling paths, the solver propagates the full Borel
numerators column by column. A cancelled pole leaves an exact polynomial
kernel, so incoming edges use only polynomial convolution. The solver
checks each division and encloses the final residues. A surviving internal
pole on a longer path requires higher iterated Borel integrals. Repeated
modes are supported when the pole at the Borel origin is removable.

[Program and worksheet](../examples/symbolic-calculus-and-series/coupled-irregular-connections)

For the Borel–Laplace transform, convolution and lateral convention, see
[David Sauzin, Introduction to 1-summability and resurgence](https://arxiv.org/abs/1405.0356).

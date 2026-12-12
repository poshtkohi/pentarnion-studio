# Connections between regular singular endpoints

The [Jordan endpoint operation](jordan-frobenius-connections.md) verifies
a supplied generalized basis in this interface. For the supported irregular
class, see [certified Stokes connections](irregular-stokes-connections.md).

`symadvanced("fuchsian_singular_connection", path, poles, residue_blocks, options(...))`
encloses the connection matrix between two normalized Frobenius fundamental
matrices of a complex system with rational Fuchsian coefficients

$F'(z) = \left(\sum_j A_j/(z-s_j)\right)F(z)$.

Use `[real, imaginary]` rows for poles and path vertices. The real residue
matrix consists of vertically stacked square blocks. Use `imaginary_residues`
for imaginary blocks if needed. The path connects two regular anchor points
near the selected poles. Its segments must avoid every declared pole.

Supply exact eigenbases with `left_basis` and `right_basis`. Optional
`left_basis_imaginary` and `right_basis_imaginary` give their imaginary parts.
For each vector in these bases use one row of the matching `left_exponents`
or `right_exponents` matrix. A row can be a real scalar or a real–imaginary
pair. `left_index` and `right_index` select the endpoint poles, defaulting to
the first and last poles. Each endpoint basis is checked against its residue
by exact Gaussian-rational arithmetic. Invertibility is certified by
outward-rounded ball inversion.

## Normalization and certificate

For pole $s$ with supplied eigenbasis $S$ and diagonal exponent matrix $D$,
the normalized frame is $S H(t) (z-s)^D$, where $t=(z-s)/\eta$ and $\eta$
is the displacement from the pole to its anchor. The factor $H$ is analytic
and $H(0)=I$. A nonzero integer exponent difference is supported when
every residue commutes exactly with the endpoint residue. In that case
the eigenspaces decouple and Studio sets the between-eigenspace entries
of the analytic factor to zero. Read `left_commuting_resonance` and
`right_commuting_resonance` to see where this certificate applies.
When the anchor displacement is on the negative real axis, its logarithm
uses the upper trace by default. Set `left_cut_side=-1` or `right_cut_side=-1`
for the corresponding lower trace. The principal logarithm is used away
from this ray.

The endpoint recurrence in the eigenbasis is
$(nI-\operatorname{ad}D)H_n=[BH]_{n-1}$, where $B$ is the analytic
part of the scaled coefficient. The matching anchor must satisfy
$|\eta/(s-s_j)|\le 1/8$ for every other pole as certified by the
implementation's exact coordinate-norm test. The resulting bound
$\lVert B_k\rVert_\infty\le K/8^{k+1}$ and the checked nonresonant
divisors prove an inductive coefficient bound $\lVert H_n\rVert_\infty\le M/2^n$.
The local Taylor sum at $t=1$ includes its rigorous tail.

Studio transports the left frame along the polygonal path by certified
path-ordered Taylor multiplication and composes it with the inverse right
frame. Thus the connection maps a column of coefficients in the left
basis to coefficients in the right basis. Each row of `value` encloses
one row-major entry as `[real lower, real upper, imaginary lower, imaginary upper]`.
Check `outcome` and `evidence` before using the resulting intervals.

For noncommuting integer exponent gaps the pole frame uses
$S H(t) u^D \exp(N\log u)$, where $u=z-s$ and $t=u/\eta$.
For each positive integer gap $m$, the resonant entries of $H_m$ are
set to zero. The forcing at these entries defines a matrix $R_m$.
The scalar convolution bound is enlarged by
$\sum_m 2^m\lVert R_m\rVert_\infty$. The exponent matrix
$N=\sum_mR_m\eta^{-m}$ strictly increases the real exponent of each
nonzero entry. Its exponential is an exact finite polynomial in
$\log u$, enclosed by ball arithmetic. The same logarithm trace is
used for the diagonal powers and this polynomial. The fields
`left_logarithmic_normal_form` and `right_logarithmic_normal_form`
identify endpoints using this normalization.

The solver uses FLINT/ACB and supports two to sixteen poles, matrix order
one to eight and 32 to 512 requested tail bits. The verification bounds
the series work, transformed residue norms and logarithmic coupling.
Endpoint residues require a complete supplied Gaussian-rational basis
for the diagonal or [Jordan normal form](jordan-frobenius-connections.md).
Irregular singularities and Stokes matrices are outside this operation's scope.

The [program and worksheet example](../examples/symbolic-calculus-and-series/fuchsian-singular-connections)
uses noncommuting residues and recovers the connection phase $-i$ on the
upper trace and $i$ on the lower trace.

Background on regular singularities and the Frobenius method is available
in the [NIST Digital Library of Mathematical Functions](https://dlmf.nist.gov/2.7.i).
The native interval matrix routines are documented in the
[FLINT complex ball matrix reference](https://flintlib.org/doc/acb_mat/index.html).

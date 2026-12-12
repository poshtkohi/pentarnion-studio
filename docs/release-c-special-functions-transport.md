# Complex special-function enclosures and Fuchsian transport

Both native operations use the optional FLINT module. Run them in scripts, in
worksheet code groups, or in the Command Window. The result record reports
interval-certified evidence only when all returned endpoints were enclosed by
complex ball arithmetic. Check `outcome` before reusing `value`.

## Values and analytic derivatives

Use `symadvanced("special_function_enclosure", Z, options(...))`. The two
rows of the exact rational `Z` matrix are real and imaginary endpoint pairs.
Each optional `parameters` row is
`[real lower, real upper, imaginary lower, imaginary upper]`.

| Function option | Parameter rows | Derivatives |
| --- | --- | --- |
| `gamma`, `rgamma`, `loggamma`, `digamma`, `zeta` | None | Argument |
| `hurwitz_zeta` | Shift `a` for ζ(s,a) | Argument or `a` |
| `erfi`, `fresnel_s`, `fresnel_c` | None | Argument |
| `airy_ai`, `airy_bi` | None | Argument |
| `bessel_j`, `bessel_i` | Order ν | Argument or ν |
| `bessel_y`, `bessel_k` | Order ν | Argument |
| `hypergeometric_0f1` | `b` | Argument or `b` |
| `hypergeometric_1f1` | `a, b` | Argument or one parameter |
| `hypergeometric_2f1` | `a, b, c` | Argument or one parameter |
| `tricomi_u` | `a, b` | Argument, or one parameter when the provider returns a finite series enclosure |
| `dilog` | None | Value |

Use `order=0` for a value or `order=1..8` for a pure derivative.
`parameter=0` (the default) differentiates the main argument.
Use a positive `parameter` to differentiate the corresponding parameter row
while holding the others fixed. Use `derivatives` for the supported [mixed partial derivatives](mixed-special-functions-and-newton-branches.md).
For hypergeometric functions, `regularized=1` divides by Gamma of the lower
parameter and allows evaluation across removable lower-parameter singularities.
The optional `bits` is 32–2048 (default 128). All input rectangle coordinates
must lie strictly between −64 and 64.

The code uses analytic derivative identities or rigorous coefficient enclosures
of formal Taylor series, restoring the order factorial where needed. Gauss
parameter derivatives use direct summation with the whole box inside |z| < 7/8.
For other Gauss evaluations the provider can use its principal-branch
transforms and continuation. The Hurwitz shift derivative removes the pole
in the shifted-zeta identity by separating the unit residue. Fresnel S and C
integrate sin(πt²/2) and cos(πt²/2), respectively.

Branch-sensitive functions require rectangles away from their principal cuts.
The cut is the real ray from 1 to +∞ for Gauss and dilogarithm. It is the
nonpositive real ray for Tricomi U, log Gamma, and non-entire Bessel evaluation.
The Hurwitz shift avoids the nonpositive real ray. A fixed integer-order Bessel
J or I and its argument derivatives are entire in the argument. A pole,
uncertifiable rectangle, or unavailable provider gives a status instead of
fabricated endpoints. Half-plane restrictions are recorded through the branch
and diagnostic fields. See the [FLINT complex special-function
documentation](https://flintlib.org/doc/acb_hypgeom/index.html) and the
[DLMF Gauss branch definition](https://dlmf.nist.gov/15.2).

In a successful result, `value` is an exact 2×2 endpoint matrix in the same
layout as `Z`. Decimal display is provided by `text`.

## Path-ordered Fuchsian systems

Use `symadvanced("fuchsian_matrix_transport", path, poles, residues[, options(...)])`
for a complex linear system with finite simple poles,

\[
\frac{dF}{dz}=\left(\sum_{j=1}^{m}\frac{A_j}{z-s_j}\right) F.
\]

Use exact rational `[real, imaginary]` coordinates for every polygon vertex
and every pole. Stack the square real parts of the residues in pole order.
The optional `imaginary_residues` has the same shape and supplies their
imaginary parts. The limits are 1–8 for matrix order, 1–16 distinct poles,
2–257 vertices, and a summed infinity norm of the residues at most 256.
The `bits` target is 32–512, default 128. `max_steps` is 1–4096, default
1024. The symbolic module work allowance also applies.

`value` has one row per matrix entry in row-major order. Its four columns
are real lower, real upper, imaginary lower, imaginary upper. The matrix
maps initial columns at the initial vertex to their continued values at the
last vertex, with the identity as the normalizing fundamental matrix at the
initial vertex. `path_kind` is `connection` for distinct endpoints and
`monodromy` for closed paths. A segment containing a declared pole reports
one-based `bad_edge` and `bad_pole`. Exact endpoint matrices can be used in
subsequent symbolic range comparisons.

The method checks segment–pole intersections exactly. Subdivision constructs
a normalized local variable t such that |step/(centre − pole)| ≤ 1/8.
For |t| ≤ 4, the coefficient matrix has norm at most one quarter of the
summed residue norms. The local fundamental matrix is bounded by the
exponential of that sum. The tail beyond Taylor order N at t = 1 is at
most 2 exp(sum of residue norms) 4^(−N−1).
The kernel accumulates the local enclosure by left-multiplying in path order,
including outward rounding at each step. The requested bit count controls the
local tail target. Final widths also reflect cancellation and matrix
multiplication. A path reaching its work limits can return a partial result.

This operation certifies regular-endpoint connection matrices and closed-path
monodromy with noncommuting residues. Connection constants between
singular-point-normalized Frobenius bases, irregular singularities, and Stokes
matrices are outside its scope. Use [Frobenius endpoint connections](fuchsian-singular-connections.md)
for the certified regular singular cases.

## Worked projects

- `examples/symbolic-calculus-and-series/special-function-parameter-derivatives` tests a Gauss parameter
  derivative equal to log(2), a Bessel derivative at zero, the Hurwitz removable
  limit, and a rejected branch-cut crossing.
- `examples/symbolic-calculus-and-series/noncommuting-fuchsian-continuation` encloses a real connection
  matrix and a pair of complex monodromies whose (1,3) entries differ by
  −4π² when the circuit order changes.

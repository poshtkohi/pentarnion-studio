# Native mathematical foundations for the pre-ML catalogue

Studio uses the same checked execution paths for `.p`, `.pw`, the Command
Window and headless execution. The operations below run in the optional
native symbolic workflow module. `certify_range` additionally requires
the FLINT build option and a compatible local SDK.

| Catalogue | Operation | Supported scope |
| --- | --- | --- |
| F01 | `ratapprox(value, maximum_denominator)` | Exact rational text, real binary64 values and stored real MPFR points that fit the exact fraction budget. It returns the nearest rational with denominator at most the supplied integer from 1 to 1,000,000,000. Ties prefer the smaller denominator and then the fraction nearer zero. The typed error is exact for the supplied value. |
| F02 | `assume`, `symassume`, `symsubs`, `symcompose` | Native sign and zero conditions, contradiction checks for rationally scaled identical expressions and single-variable rational affine bounds. The real principal square root follows applicable signs. Replacement and original guards retain their own domains in substitutions. |
| F03 | `symadvanced("exact_matrix",...)`, `sympoly("quadratic_matrix",...)` | Rectangular matrices of 1–16 rows and columns, over Q or one explicitly embedded quadratic field. RREF, rank, row/column bases, left/right kernels and optional single-RHS solution or incompatibility witness. Each rational coefficient component is bounded to 4096 bits. |
| F01/F06 | `symstructure("basis_change", A, T)` | Rational, invertible basis changes in dimensions 1–8. The columns of `T` are new basis vectors in old coordinates. The returned table is checked on every ordered basis product. Unit, metric and conjugation are transformed when present. |
| F06 | `symstructure("generated_subalgebra", A, S)` and generated left, right and two-sided ideals | Rational tables in dimensions 1–8 and up to 16 seed columns. Nonassociative multiplication order is preserved. The report retains a generation witness, checks seed inclusion and verifies closure for the declared class. |
| F11 | `sympoly("certify_range",...)` | Rigorous natural interval extension on exact rational boxes in up to four real coordinates. Supports rational constants, pi, addition, multiplication, integer powers from −32 to 32, abs, sqrt, log, exp, sin, cos and atan. Working precision is 32–4096 bits with a shared 2,048-node bound for the expression and guards. |
| F18 | `symadvanced("dimensionless_groups",D)` | For an exact rational dimension matrix, returns primitive integer exponent columns spanning the nullspace over Q. The kernel checks every column satisfies `D*B=0`. With `options(lattice=1)`, it returns a basis for the full integer kernel of the declared dimension matrix. Verified Smith transforms establish that every integer dimensionless exponent vector is an integer combination of the returned columns. |
| F19/F20 | Typed symbolic outputs and proof reports | Result values remain reusable in calculations. Proof reports retain source settings, mathematical coverage and evidence. The native module uses Studio’s existing work-budget and cancellation interfaces. |

`ratapprox` returns `input_value`, `value`, and `absolute_error` as exact
symbolic fractions. An exact candidate for a measured input does not establish
the source of the measurement. Existing `vpa` supplies a stored point for a
closed irrational expression.

`certify_range` returns an exact 2-by-1 vector of outward-rounded dyadic
endpoints. Its data preserves the original guards and the exact box. A box
for which a condition or finite range cannot be proven reports `partial`
and carries no endpoint value. The enclosure can be wider than the true
range. The method uses [FLINT Arb arithmetic](https://flintlib.org/doc/arb/index.html).

## Certified scalar roots

Use `sympoly("certify_root", f, x, options(lower=0,upper=1))` to verify
root existence or exclusion on a closed exact rational interval. The
optional FLINT Arb backend supports the same real scalar expressions as
`certify_range`. Both the function and its domain conditions must hold
on the whole interval before the engine uses the intermediate value
theorem. A derivative enclosure with strict sign proves uniqueness,
or exclusion when both certified endpoint signs agree. An image
enclosure that excludes zero also proves exclusion.

The report distinguishes certified uniqueness, certified existence
without uniqueness, two distinct exact endpoint roots, exclusion, and
an inconclusive result. Existence reports expose a 2-by-1 exact rational
bracket. The `root_count` field is 0 for verified exclusion and 1 for
verified uniqueness. The value −1 indicates that the method did not
determine the exact count. The proof metadata retains the original
interval, domain conditions, endpoint signs and available derivative
enclosure. An exact rational bisection refines sign-change brackets
when uniqueness has been proved.

The working range is 32–2048 bits, with 160 as the default. The
bisection count is bounded to 0–128, with 48 as the default. Pass integer
endpoints, exact rational text, or exact symbolic scalars. Unresolved
guards, unsupported differentiations and a derivative range that
contains zero may limit the certificate. This method covers a single
closed interval.

## Paired examples


- [Bounded rational approximation](../examples/symbolic-calculus-and-series/rational-approximation)
- [Consistent symbolic assumptions](../examples/symbolic-calculus-and-series/consistent-symbolic-assumptions)
- [Exact matrix spaces and solutions](../examples/linear-algebra-and-tensors/exact-matrix-spaces)
- [Nonorthogonal rational basis changes](../examples/algebra-and-identities/exact-rational-basis-change)
- [Generated algebra spaces](../examples/algebra-and-identities/exact-generated-algebra-spaces)
- [Certified symbolic ranges](../examples/symbolic-calculus-and-series/validated-symbolic-ranges)
- [Dimensionless groups](../examples/geometry-and-physical-models/dimensionless-groups)

- [Certified scalar root brackets](../examples/optimization-and-control/certified-scalar-root-brackets)

## Release A continuation

The next native operations and their coverage are documented in
[Release A exact and multiprecision work](pre-ml-release-a.md).

## Catalogue items still open

The [A–F implementation status](pre-ml-catalogue-implementation.md) lists
the added scopes and remaining catalogue work. See also
[Precision and advanced research in Studio](precision-and-advanced-research.md)
for the existing research operations and their supported backends.

## Windows verification

The local Windows release built successfully. Twenty-three selected CTest
suites passed, including the new symbolic kernels and offscreen Studio
regressions. All fourteen program and worksheet example files completed
headlessly. The Studio offscreen startup smoke test also passed.

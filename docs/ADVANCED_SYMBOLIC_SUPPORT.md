# Advanced symbolic computation

Use the same symbolic language in scripts and worksheets. Declare the scalar
domain and choose the multiplication table explicitly for algebra elements.
The existing symbolic language and legacy `cas*` calls remain available.
Worksheet controls and the symbolic module are independently selectable
through `PENTA_BUILD_WORKSHEETS` and `PENTA_BUILD_SYMBOLIC_WORKFLOW`.

### Exact residuals with trigonometric functions and radicals

Build the analytical expression directly, differentiate it in Studio, and pass
the residual to `symzero`. For an algebra-valued residual, use `symcomponents`
and check every coordinate separately. Preserve the multiplication order when
forming the residual.

For exact real rational expressions, the zero test can lower matching sine and
cosine calls to coordinates on the same unit circle. It relates each principal
square root to its radicand and checks exact positive rational scalings and
products of roots. The native polynomial engine reduces the numerator under
these relations. This API reports `proved` only for an exact zero on the
expression’s admissible domain. For example,

```pentarnion
syms t real;
symbolic f = ((1+cos(t))*(1-cos(t)))/(sin(t)^2)-1;
assert(symzero(f)=="proved");
```

Here `sin(t)` must be nonzero. The expression retains its original exclusions
even after a zero proof. If a model claims an identity over an entire interval,
establish that its denominator and square-root conditions hold there. The prover
uses at most eight polynomial indeterminates. Unrelated trigonometric arguments
have separate circle constraints, and a residual outside the supported algebraic
relations can return `unknown`.

```pentarnion
use_algebra("A_gamma", gamma=1);
syms t s x y z w real;
pentarnion p = s+x*i+y*j+z*k+w*ell;
F = (p*i)*p-p*(i*p);
display(symoriginal(F));
mathdisplay(symode(F,[s;x;y;z;w],t));
```

## Native symbolic computation

The [research operation capability matrix](research-operation-capabilities.md)
compares coefficient domains, algebra classes, input shapes, backends and
mathematical evidence.

| Command | Supported use |
| --- | --- |
| `sympoly(operation, expression, variables[, options])` | Exact rational polynomial arithmetic, ideal reduction, Gröbner bases, real root isolation, and selected invariant certificates. Variable order is explicit. Rational cancellation retains excluded denominator zeros. |
| `symstructure(operation, algebra[, operand])` | Selected exact structure spaces and equations for rational multiplication tables. Derivations, nuclei, kernels, commutants, centres, annihilators, idempotent and automorphism equations are relative to the supplied table. Equations may describe a locus without enumerating it. |
| `symfrechet(F, variables, direction)` | Coordinate directional derivative of a typed expression. Supply up to three fixed directions or `options(order=1, 2, or 3)` for the exact coordinate differential tensor. |
| `symeulerlagrange(L, q, velocity, acceleration, time)` | Constructs Euler–Lagrange residuals after differentiating the supplied Lagrangian. |
| `symform(operation, ...)` | Bounded alternating-form operations, including wedge and exterior differentiation. |
| `jacobisn(u,m)`, `jacobicn(u,m)`, `jacobidn(u,m)` | Native real evaluation for the Jacobi parameter `0 <= m <= 1` and exact symbolic `u` derivatives for fixed parameters. Boost.Math receives modulus `sqrt(m)`. |
| `symadvanced("flint_determinant", A)`, `symadvanced("flint_sqrt_ball", x, options(bits=128))` | Optional native FLINT. Exact rational determinant and a rigorous real Arb square-root enclosure. |

The worksheet command `factor` removes common rational content and monomial
factors. `symlinsolve` reports a generic elimination with guards. Use
`sympoly("linear_cases",...)` and `sympoly("quadratic_cases",...)` for
the documented bounded parameter-branch operations.

### Root counts across real parameter cells

Use <code>sympoly("quadratic_root_partition", [a;b;c], t)</code> when the
coefficients of <code>a*x^2+b*x+c</code> are exact rational functions of one
real parameter. The operation isolates every real zero of the combined
square-free numerator, denominator, discriminant and guard factors. Exact
signs classify open parameter intervals and their isolated boundaries.
Leading-coefficient drops, merged roots, identically zero polynomials and
excluded parameter points have explicit cases.

The typed <code>value</code> matrix has columns for degree, number of distinct
real roots, number of distinct complex roots (including real roots),
maximum multiplicity, and domain admission. An identity uses −1 for the
first four columns. An excluded cell uses −2. The detailed
<code>data</code> report lists exact isolating intervals for parameter roots,
ordered boundary indices and source guards. Each row of
<code>rational_samples</code> gives a case row number and an exact rational
sample for its interval. Supply a sample as <code>options(rhs=sample)</code>
to evaluate and check its classification directly. The exact projection
polynomial is limited to degree 32.

See [Quadratic roots across parameter cells](../examples/symbolic-polynomials-and-ideals/symbolic-quadratic-root-partition).

`symsolve` lowers a symbolic model to the checked native ODE path. Its
`guard_monitoring` field is `root_events_and_samples` when supported conditions
can use native terminal root events, `selected_root_events_and_samples` when only some qualify, `sampled_only`
when sampling is the available check, and `unrestricted` for a model without restrictions. No more than
sixteen lowerable conditions are monitored by native events. Caller-supplied
events retain their semantics. Root and sample checks can miss tangencies,
multiple crossings or other unobserved excursions.

## Exact Gauss hypergeometric series

`symadvanced("gauss_series", a, b, c, options(order=N))` computes the
normalized Taylor series at zero for the Gauss equation
(z(1-z)y''+[c-(a+b+1)z]y'-aby=0) with (y(0)=1).
Use exact rational parameters and orders 0–128. The default order is
16. The engine independently checks the coefficient residual of the
differential equation. A fully returned terminating polynomial is
checked as an exact solution.

When `c=-m` for an integer `m` from 0 through 127, the coefficient of
`u[m+1]` in the recurrence vanishes. A nonzero compatibility residual
proves the normalization is obstructed. If it vanishes, the two output
columns give a particular solution and a free direction whose first
nonzero coefficient is at order `m+1`. The singular step is checked
even if the requested output order is smaller. The report includes the
resonance index, free-series starting order, verification extent and
available polynomial degrees. This operation supplies formal Taylor
coefficients and exact polynomial solutions. Analytic continuation and
error-controlled numerical series evaluation are separate operations.

See the [Gauss Taylor and resonance examples](../examples/symbolic-calculus-and-series/gauss-taylor-and-resonance).

## Reading a result

Inspect `execution` for completion, partial or unsupported results and
provider availability. `coverage` reports whether the operation handled the
whole stated domain or a generic case. `verification` describes the actual
evidence, such as an exact residual, an exact algebraic certificate or an
unchecked result. `conditions` remain part of the result even when its
expression simplifies to zero. `input_graph` keeps structured input, and
`value` is usable as a typed Studio value when `has_value` is 1.

`symresidual(model, candidate)` verifies the candidate it receives on the
retained time-domain restrictions. An exact zero residual with conditions is
a conditional identity. This assertion does not establish general solutions or
physical conservation laws. Approximate provenance persists through algebraic
cancellations. High-precision numerical points and FLINT enclosures carry
different evidence. Formal proof-assistant checking requires a separate actual
proof run.

`symoriginal` reports the ordered tree when retained and within the source
limit. Component expansion uses the declared algebra and preserves left/right
products. After a transformation that cannot reconstruct the original tree,
copy and display use a checked component representation. Long worksheet
formulas use a separate typesetting budget. Wide typeset rows can scroll while
keeping the full LaTeX, Studio source and text available.

The **Matrices and vectors** palette provides 5×1 and 5×5 templates. To
change shape, right-click a matrix entry and insert or remove a row or
column. The graphical editor supports one to eight rows or columns, at most
36 entries per grid, 128 nodes per expression, seven levels below the root,
and 512 bytes per text field. Use an ordinary code group for larger objects.
Existing 2×2 and 3×1 templates retain their shapes when reopened.

Save the worksheet after a successful calculation to keep bounded text,
typeset results and the recorded preview of the active figure. The preview
is an inert 480×320 PNG. Opening a worksheet does not run its code or repeat
exports. Earlier source edits, import changes and algebra-context changes
can make a recorded result stale. Run All explicitly to reconstruct the
working state. Large outputs or figure layouts may exceed the cache budget.

## Local build

Build from the existing Windows toolchain using the repository's CMake build
procedure. Leave `PENTA_BUILD_SYMBOLIC_WORKFLOW=ON` to build the lazy native
module. Set `PENTA_FLINT_ROOT` to a compatible local FLINT SDK root to enable
the FLINT operations. The pinned Windows SDK acquisition helper is
`tools/Fetch-FlintSymbolicSdk.ps1`.

Calls to operations without a native implementation return
`unavailable_provider` and keep the structured input in `input_graph`.
This includes general antiderivatives, integral transforms, formal series,
and general symbolic differential-equation solving. The native FLINT
operations continue to use `symadvanced`.

See the [polynomial examples](../examples/symbolic-polynomials-and-ideals/advanced-exact-polynomials),
[calculus examples](../examples/symbolic-calculus-and-series/advanced-symbolic-calculus),
[structure examples](../examples/algebra-and-identities/symbolic-algebra-structure), and the
[ordered chart study](../examples/geometry-and-physical-models/symbolic-ordered-chart-study).

- Jacobi function definitions and derivatives.
  [Boost.Math Jacobi elliptic functions](https://www.boost.org/doc/libs/latest/libs/math/doc/html/math_toolkit/jacobi/jacobi_elliptic.html)
  [NIST DLMF §22.13](https://dlmf.nist.gov/22.13)
- Rational matrix routines and the optional Windows SDK.
  [FLINT fmpq_mat documentation](https://flintlib.org/doc/fmpq_mat/index.html)
  [MSYS2 FLINT package and licence](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-flint)

# Release A exact and multiprecision work

The local symbolic workflow module provides the same operations in scripts,
worksheets, the Command Window, and `penta-run`.

| Workstream | Operation | Tested scope |
| --- | --- | --- |
| F01 | `symexactmatrix(source[, "real" or "complex"])` | Closed exact scalar source, 1–64 rows and columns and 256 KiB of input, with commas between columns and semicolons between rows. Entries never pass through an ordinary floating-point matrix. Ordinary integers such as `9007199254740993` and decimal fractions retain every digit within the symbolic budget. |
| F01/F03 | Complex symbolic matrices and `vpa` | Exact complex matrix construction and, with GNU MPC configured, point evaluation at 2–1000 decimal digits. Indexing preserves the complex scalar domain. Apostrophe conjugates and transposes, while dot-apostrophe transposes. Use scalar indexing for binary64 conversion of complex matrix entries. |
| F01/F03 | `symoperator(p,"left")`, `symoperator(p,"right")` | Exact coordinate matrices for `p*x` and `x*p`, including the radical coefficients of the Pentarnion table. Real symbolic algebra elements up to dimension 64. Source conditions and exactness are retained. Pass a rational operator to `exact_matrix` for verified solves and nullspaces. |
| F02 | `sympredicate`, `symtruth`, `sympiecewise`, `symselect` | Exact real comparisons and Boolean combinations with three-valued logic. At most 128 condition nodes, depth 16, and 16 ordered scalar branches. Undefined predicates produce `unknown`. A selected branch is checked under its own domain conditions. |
| F03 | `mpqr(A,digits)` | Optional MPFR for closed real matrices of 1–16 rows and columns and 2–1000 working digits. Returns economy Householder factors with column pivoting and the one-based column permutation. Guard-precision checks report reconstruction and orthogonality defects against the original input. Rank is numerical and tied to a reported threshold. |
| F03 | `symadvanced("hermite_form",A)` | Row Hermite form for exact integer matrices of 1–16 rows and columns. A 4,096-bit bound applies to form coefficients and row-reduction intermediates. Returns the exact unimodular row transform. The kernel verifies `U*A=H`, the determinant and the canonical pivot conditions. |

Exact symbolic matrices and multiplication operators reuse the existing
workspace value format. Multiprecision matrix entries retain their point
digits and complex domain on save and reload. Computed factors returned by
`mpqr` can be stored and reused by accessing fields such as `fit.q`.
Complex matrix point arithmetic can be evaluated explicitly with `vpa`.
For example, `vpa(A*B,180)` evaluates the ordered matrix product at the
requested precision.

`symtruth` returns `true`, `false`, or `unknown`. `symselect` chooses the
first proven match and reports its one-based branch index. If an earlier
guard remains unresolved, later branches and the default stay unevaluated.
Bindings accept exact scalar text. A numeric binding uses the exact value
of its stored binary representation.

The modular matrix operation reuses the verified exact row-reduction kernel.
Given a prime from 2 to 2,147,483,647 and a 1–16 by 1–16 exact integer
matrix, `symadvanced("modular_matrix", A, options(prime=p))` returns RREF,
rank, a right nullspace, and the row transformation and its inverse.
Entries are canonical integer residues. All reported identities are checked
modulo the declared prime.

## Coefficient fields

Use <code>sympoly("algebraic_field", E, a, options(modulus=f))</code>
for exact arithmetic in Q(a). The modulus column lists coefficients from
the constant term to the leading coefficient. FLINT checks irreducibility
over Q for degrees 2 through 32. The result has one row per input entry,
with coefficients of 1, a, and successive powers. Supply exact rational
<code>lower</code> and <code>upper</code> together to select one isolated
real root. Supply `complex_box` to isolate a chosen nonreal root or leave
both selectors out for formal arithmetic. The modulus coefficients, exact
arithmetic and root refinement are bounded.

<code>sympoly("algebraic_matrix", A, a, options(modulus=f,rhs=b))</code>
uses the same field for exact RREF, rank, row and column bases, nullspaces
and an optional solve. The kernel checks the row operations, bases and
any solution or inconsistency witness over the field. Matrices are
bounded to 16 rows and columns.

### Parametric rank over exact algebraic coefficients

With a selected real embedding, the native kernel classifies exact rational
functions in up to four parameters over the declared irreducible number field.
Real one-parameter cases are decided by Sturm sequences with field-exact signs.
General multiparameter cases keep exact conditional charts and identify any
unresolved chart feasibility.
[Algebraic rank cases and examples](algebraic-parameter-rank-loci.md)

### Field invariants and transport

Use `sympoly("algebraic_invariants",E,a,options(modulus=f))` for up to 32
elements of the declared number field. The `value` columns are the rational
trace, rational norm and minimal-polynomial degree of each element.
`minimal_polynomials` and `characteristic_polynomials` give the monic
polynomials in ascending degree order with exactly one row per element,
zero-padded to degree equal to the field degree. The characteristic
polynomial is that of multiplication by the element over the rationals.
Studio verifies that the minimal polynomial annihilates the element, that
its power reconstructs the characteristic polynomial, and that the trace
and determinant match the appropriate characteristic coefficients.

To map elements from `Q(a)` into `Q(b)`, call
`sympoly("algebraic_embed",E,a,options(modulus=f,target=options(generator=b,modulus=g,image=p)))`.
The exact scalar `p` may use the target generator and must have no
conditional denominators. Studio validates both irreducible rational
moduli and checks `f(p)=0` in the target field. The nonzero field map
therefore preserves all arithmetic and is injective. `generator_image`
is its target power-basis row and `value` has one transported coefficient
row per source expression. A source degree that does not divide the
target degree gives a proved `degree_obstruction`.

Supply a real interval or complex rectangle separately for each field to
require agreement with the selected roots. `image` may then be omitted.
The bounded native search uses FLINT's integer-relation algorithm, followed
by exact modulus and root-equality checks. A missed relation gives
`execution="partial"` and `embedding_status="unresolved"` with no value.
The field degree, coefficient and output bounds still apply.

[Program and worksheet](../examples/precision-arithmetic/exact-number-field-transport) ·
[FLINT exact relation search](https://flintlib.org/doc/qqbar/qqbar_express_in_field.html)

Use <code>sympoly("rational_field", E, [x;y;...])</code> for exact
rational functions in up to four independent real parameters. The
normalized denominator is monic in the selected polynomial order. Original
denominators remain excluded after cancellation. The native univariate
route uses exact Euclidean polynomial arithmetic. Two to four parameters
use optional FLINT for the multivariate GCD. Reported fractions are
checked by exact cross multiplication.

<code>sympoly("rational_matrix", A, [x;y;...], options(rhs=b))</code>
uses those same rational functions in an exact matrix analysis of up to
8 rows and columns. The typed RREF, bases and particular solution carry
the original denominator and generic pivot conditions. An inconsistent
generic solve also carries the witness condition. If a specialization
violates a condition, substitute into the original system and recompute.
The generic analysis reports a sufficient validity domain for its
certificates. Complete stratification of exceptional parameters is outside
this route.

## Exact quadratic basis changes

<code>symstructure("quadratic_basis_change", A, T,
options(radicand=2,embedding="positive_real",generator=a))</code>
changes the basis of a dimension 1–8 algebra with exact rational structure
constants. Columns of <code>T</code> give the new basis in original coordinates.
Use rational entries, radicals in the declared real quadratic field, or
the declared real generator <code>a</code>. The generator option is optional
when the change of basis is entered as closed expressions. Select
<code>negative_real</code> for the negative embedding.

Both inverse products and every ordered basis product are checked exactly.
The result contains the product coefficients in row order <code>i*n+j</code>
for zero-based basis indices. Each row lists the new output coordinates.
The <code>basis_matrix</code>, <code>inverse_basis</code>, and available
<code>unit</code>, <code>conjugation</code>, and <code>metric</code> fields
contain closed radical entries. Result metadata retains exact rational
coefficient pairs in the selected field. This is a symbolic change-of-basis
result. Creating a new runtime algebra definition over a radical field
remains outside this operation.

## Complex rectangular enclosures

Use <code>symadvanced("complex_enclosure", B, options(function=f,bits=n))</code>
for an outward-rounded rectangular enclosure in the complex plane. Give
an exact real 2 by 2 matrix with the real lower and upper endpoints in the
first row and the imaginary endpoints in the second row. This optional FLINT
route supports <code>exp</code>, <code>log</code>, <code>sqrt</code>,
<code>sin</code>, <code>cos</code>, <code>sinh</code>, <code>cosh</code>
and <code>conj</code>. Use an additional <code>rhs=C</code> box for
<code>add</code>, <code>sub</code>, <code>mul</code> or <code>div</code>.
Working precision is 32–2048 bits, with a default of 128 bits.

Logarithm and square root select the principal branch. A strictly negative
real interval uses the upper-side principal value, including
<code>sqrt(-1)=i</code>. A box crossing the negative axis is inconclusive.
Division and logarithm also need a certified exclusion of zero. Only
<code>interval_certified</code> reports provide reusable <code>value</code>
endpoint matrices. Endpoints are exact dyadic bounds for the image
rectangle. Replaying the report input retains the original rational box,
working precision, operation and optional right operand.

## Ordered rewrite rules

<code>symrule("($x*$y)*$z", "$x*($y*$z)", options(name="regroup"))</code>
creates a rule with typed operand placeholders. <code>symrewrite(E, rule)</code>
applies it to the retained tree of a real exact symbolic algebra element.
Grouping, operand order and the algebra identity are preserved in the
matching and reconstruction. Earlier rules take priority. Guard options
can require an algebra property or carry an exact predicate.
An unresolved guard on a matching rule stops the rewrite and records the
blocked rule. Use <code>options(max_steps=...,bindings=options(...))</code>
to bound rewriting or supply exact predicate bindings. The report records
the original and resulting source, applied rules and guard evidence.
A user-defined transformation has unchecked equality evidence.

## Multiprecision spectral methods

<code>mpsvd(A,digits)</code> uses scaled one-sided Jacobi SVD. It returns
economy factors U and V, a column of singular values ordered from largest
to smallest, the estimated numerical rank and threshold, and a reciprocal
condition estimate. Guard precision independently checks reconstruction
and orthogonality in both factors.

<code>mpeigsym(A,digits)</code> uses scaled cyclic Jacobi rotations on a real
symmetric matrix. It returns eigenvalues in ascending order and the
corresponding orthonormal columns. Guard precision checks the eigenpair
equation and orthogonality. Symmetry is checked using exact scalar
differences where decidable and guard-precision comparisons.

Both operations use optional MPFR, accept closed real matrices with
1–16 rows and columns and use 2–1000 working decimal digits. Repeat from
exact input at higher precision to investigate clustered eigenvalues or a
precision-sensitive rank. The results are numerical point approximations.
Read the outcome and verification fields to check whether the reported
residuals meet the working tolerance.

## Mixed ordinary precision

Create a stored point with <code>vpa</code>. Closed ordinary arithmetic
with a stored point evaluates at the largest precision of its operands.
It uses the rounding policy of the highest-precision operand. If equally
precise operands disagree on the policy, the operation uses
<code>nearest_even</code>. A new explicit <code>vpa</code> call controls
working precision and rounding for the expression it receives.

Integers are lifted exactly. A decimal literal in a symbolic expression
keeps its source digits. An ordinary real or complex variable contributes
its stored binary64 coordinates. This also applies to mixed symbolic
and ordinary real matrices. Algebra-valued products retain their
grouping and require exact active structure constants for automatic
point evaluation. Point matrices retain their precision when indexed,
and archived point values carry their precision and rounding policy.
Use <code>evalf</code> to convert a point to ordinary binary64.

An expression with unbound symbols remains available for symbolic
manipulation. Substitute the variables and use <code>vpa</code> to select
the working precision explicitly after substitution.

## Rounding and additional exact operations

Pass the optional rounding string to <code>vpa</code> after the working
digits or a bindings record. MPFR and MPC apply <code>nearest_even</code>,
<code>toward_zero</code>, <code>down</code> or <code>up</code> to each node
in the point computation. The value metadata retains the policy and
whether the inputs carried an approximation. An exact source decimal and
a promoted stored binary64 value keep their respective input precision.
Use a certified enclosure when a containment claim is required.

<code>mpexpm(A,digits)</code> computes the matrix exponential of a closed
real matrix of order 1–6 at 2–250 decimal digits. It uses a scaled Taylor
series and repeated squaring. The reported relative refinement defect
compares two guard-precision point computations.

<code>symadvanced("smith_form", A)</code> computes the exact Smith normal
form of an integer matrix of up to 16 rows and columns. It returns the two
integer unimodular transformations and checks their determinants, the
transformed matrix and the divisibility chain.

<code>symfeasible</code> checks Boolean combinations of exact rational
polynomial predicates in one free real variable. In two to eight free
real variables it checks rational affine forms and their denominator
guards by exact Fourier–Motzkin elimination. Feasible cases carry a
verified rational witness. The multivariable path limits its search to
24 forms, 256 projected rows and 512 cells. Outside the supported scope,
the result is unresolved. <code>sympredicate("defined", E)</code>
preserves explicit domain conditions. <code>sympredicate("algebra_property", A, P)</code>
retains immutable algebra identity and supported property evidence.

<code>sympoly("rational_system_cases", A, x, ...)</code> partitions one
real parameter for a rational system with up to four rows and columns.
It clears denominators per row, preserves the original exclusions and
reports exact generic and exceptional rank information in its supported
scope.

## Coefficient tables over exact number fields

<code>sympoly("algebraic_table", products, a, options(modulus=f,...))</code>
constructs and verifies ordered coefficient tables over an exact
irreducible number field of degree 2–32. It handles dimensions 1–8
and can verify an ordered basis transformation and supplied unit,
conjugation and bilinear metric data. Specify the generator and
modulus again when reducing the returned coefficient expressions
in the same field.

<code>symstructure("algebraic_basis_change", A, T, options(generator=a,modulus=f))</code>
starts from an existing exact rational algebra. It verifies the basis
and inverse and checks the transformed ordered products exactly. The
symbolic calculation transports coefficients in a power basis and
supports an optional isolated real embedding.

## Certified complex functions and spectra

The optional FLINT adapter supports rectangular bounds for arithmetic,
conjugation, elementary functions, inverse trigonometric and hyperbolic
functions, gamma, log-gamma and both error functions. For inverse
functions, a rectangle must be proved disjoint from the principal cut
and its endpoints. Gamma excludes poles at nonpositive integers. The
log-gamma operation follows the analytic branch real on the positive
axis. Gamma, log-gamma, erf and erfc currently require both coordinates
strictly between −64 and 64. A result without a verified finite
rectangle reports <code>inconclusive</code>.
[NIST inverse trigonometric functions](https://dlmf.nist.gov/4.23)
[NIST inverse hyperbolic functions](https://dlmf.nist.gov/4.37)

<code>symadvanced("complex_spectrum", A[, options(imaginary=B,bits=128,max_bits=512)])</code>
accepts a closed square matrix of exact rational coefficients of order
1–12. Optional B is the matching imaginary part. ACB attempts to
certify the eigenvalues of nonsymmetric as well as symmetric inputs.
It increases the working precision when necessary within the declared
budget of 32–2048 bits. Each output row contains the real lower and
upper bounds, imaginary lower and upper bounds, and the number of
eigenvalues in the rectangle, counted with algebraic multiplicity.
A cluster can enclose several different or coincident eigenvalues.
Set <code>vectors=1</code> to also request certified left and right
eigenvector bounds for a simple spectrum. Check <code>has_eigenvectors</code>
before using either matrix. For eigenvalue row <code>k</code>, the
right eigenvector is column <code>k</code> of R and the left eigenvector
is row <code>k</code> of L. ACB uses paired normalization, with
<code>L*R=I</code>. In <code>right_eigenvectors</code> and
<code>left_eigenvectors</code>, row <code>(i-1)*n+j</code> stores entry
<code>(i,j)</code> as real lower and upper bounds followed by imaginary
lower and upper bounds. The adapter can still report certified eigenvalues
when the vectors are unavailable.
[Example](../examples/linear-algebra-and-tensors/certified-complex-eigenvectors)
[FLINT eigenvalue certification](https://flintlib.org/doc/acb_mat/eigenvalues.html)

<code>symadvanced("rational_canonical", A)</code> accepts exact rational
square matrices of order 1–8. It returns Frobenius companion blocks,
the similarity and its inverse, the chain of monic invariant factors
and the characteristic and minimal polynomial coefficients. The
kernel verifies both inverse identities and the similarity equation
over the rationals.

## Verified algebra families and matrix functions

<code>sympredicate("algebra_property_family",T,t,property)</code> generates
exact identity conditions for rational one-parameter tables of dimension
1–5. Use <code>symfeasible</code> to partition the parameter and
<code>symtruth</code> with bindings to specialize. Supported properties
are commutativity, associativity, alternativity and flexibility.

<code>symstructure("product_tensor"|"commutator_tensor"|"associator_tensor",A)</code>
constructs a verified ordered tensor for algebra dimension 1–8. The
entries flatten the input basis indices with the last index fastest.
An options record can contract the tensor on ordered symbolic elements of A.

<code>symadvanced("complex_matrix_function",A,options(function=f,imaginary=B,bits=n))</code>
encloses exp, sin, cos, sinh, cosh and the entire phi1 function of a
real or split complex rational matrix of order 1–8. The value gives
four real and imaginary bounds per matrix entry in row-major order.
The internal block exponential has a bounded norm and uses 32–2048 bits.

## Additional exact and certified operations

- Supply <code>complex_box</code> to exact algebraic field operations to
  choose an embedding by a rectangle with rational real and imaginary
  bounds. FLINT verifies that its strict interior contains one nonreal
  root and its boundary contains none. The coefficient vector remains
  in the declared power basis. [FLINT algebraic roots](https://flintlib.org/doc/qqbar/roots.html)
- Multivariable rational rank loci describe rank, kernels and augmented
  consistency for the supported matrices and parameter counts. Their
  exact locus certificates and real feasibility evidence are separate.
  Verified polynomial graphs and Sturm signs can decide nonlinear
  exceptional rank branches at algebraic points. The same route handles
  nonlinear assumptions without a prescribed box when the necessary
  equalities define a polynomial graph.
  [Certificate and example](certified-polynomial-graph-feasibility.md)
- <code>symfrechet</code> supports exact coordinate differential tensors and
  fixed-direction contractions through order 256. Supply up to 16 individual
  directions or up to 256 direction rows with `options(directions=D)`. Add
  `repeats=R` to reuse direction rows with positive repetition counts.
  The total derivative order must be at most 256. Supply
  `options(order=k,indices=M)` for requested multi-indices, or
  `options(order=k,symmetric=1)` for all distinct mixed partials. Symmetric
  columns are enumerated by descending lexicographic derivative counts.
  Each row of M gives the counts per source coordinate and sums to k.
  Up to 4096 coefficients can be stored. Dense output keeps the rightmost
  coordinate index fastest.
  [Order-132 symmetric derivative and contraction](../examples/symbolic-calculus-and-series/symmetric-high-order-differentials)
  [Program and worksheet](../examples/symbolic-calculus-and-series/higher-differential-tensors)
- Use `function="sqrt"`, `function="invsqrt"` or `function="log"` for the
  principal square root, inverse square root or logarithm of an exact real
  symmetric positive-definite matrix of order up to eight. Wide spectral
  bounds can produce an inconclusive result within the polynomial budget.
  The inverse square root is the unique symmetric positive-definite matrix
  `X` satisfying `X*A*X=I`. For a nondiagonal input, the exact spectral
  bounds `L` and `U` give `c=(L+U)/2`, `B=I-A/c` and
  `||B||₂ <= r=(U-L)/(U+L) < 1`. The [binomial series](https://dlmf.nist.gov/4.6.E7)
  for `(I-B)^(-1/2)` has positive coefficients bounded by one. The
  degree-`m` polynomial encloses each entry after widening its Arb
  result by the geometric tail bound `r^(m+1)/(1-r)`. The final Arb
  multiplication by `1/sqrt(c)` includes the effect of normalization
  on that enclosure.

## Dedicated exact and multiprecision scalars

Use `bigint` for arbitrary-size exact integers and `rational` for exact
integer ratios. Ordinary integer literals widen on assignment when they
fit the language's existing integer type. Use a quoted exact source
expression to supply larger literals. Division of exact scalars returns
a rational. Integer powers preserve `bigint` when the exponent is a
nonnegative integer literal. Use `rational(numerator, denominator)`
with integer arguments to construct a fraction without evaluating a
binary64 division first.

```p
bigint large = bigint("2^100") + 1;
rational third = rational(1, 3);
mpreal point = mpreal("1/3", 80, "down");
mpcomplex z = mpcomplex("1+I*1e-90", 180);
```

`mpreal` and `mpcomplex` retain their working precision and rounding
policy in workspace saves. Arithmetic uses the larger operand
precision. A rounding-policy tie with different policies uses
`nearest_even`. Use quoted sources for exact decimal input. An
unquoted real expression contributes its binary64 value. Comparisons
use the values as stored. Complex values support equality and
inequality. Use `evalf` for explicit binary64 output.

The exact types use the optional native symbolic workflow module and
the existing 16384-bit coefficient limit. Point constructors take
2–1000 decimal digits and require MPFR, with GNU MPC also required for
complex values. These types support checked scalar expressions and
ordinary functions. Fixed-shape native callbacks still use their
existing numeric coordinate types.

## Dedicated precision tensors

`gaussian_rational(source)` parses closed exact complex rational source,
including the unit `I`. Alternatively supply two exact coordinates as
`gaussian_rational(real,imaginary)`. The scalar supports exact field
operations, integral powers, equality, conjugation and rational coordinate
extraction. An irrational coordinate or a pole is rejected.

`tensor<gaussian_rational,...>` stores these scalars without MPFR or MPC.
Contraction uses the supplied multiplication order. Covariance uses
conjugate(left) times right, and even radial moments return exact real rationals.
Mixed tensor arithmetic widens real exact entries to this field. Combining
Gaussian rationals with multiprecision point tensors uses MPC.
[Exact complex tensor program and worksheet](../examples/linear-algebra-and-tensors/exact-gaussian-tensors)

The declaration `tensor<bigint,2,2> T` fixes the entry type and shape.
Use `tensor(seed,[2,2])` to fill the tensor with a typed scalar, or
`tensor((a,b,c,d),[2,2],"rational")` to supply entries in
column-major order. Reshape with the same entry count, and read or
replace one entry or a slice using the ordinary tensor indexing rules.

Compatible precision tensors support addition, subtraction,
elementwise multiplication, equality, sum, and mean. Mixed precision operands promote through bigint, rational, mpreal and
mpcomplex without routing exact entries through binary64. The entrywise division
of two integer operands yields a rational tensor. They retain the
stored scalar types and each point's precision through slicing and
workspace saves. The rank is 1–8 with at most 4096 entries. Packed
binary64 tensor operations and native solver coordinates still require
a supported packed entry type.

## Axis contractions with precision tensors

Use `tensor_contract(A,B,left_axes,right_axes)` with two dedicated precision
tensors and either one-based axis numbers or two nonempty vectors of distinct
one-based axes. Paired axes must have equal extents. The result keeps each
operand's free axes in their original order, with the left operand's axes
first. A contraction with no free axes returns a tensor of shape `[1]`. The
native kernel sums in column-major order over the listed contracted axes. Integer and rational
entries stay exact. Point entries use the inherited MPFR/MPC precision and
rounding policy. The result supports up to eight dimensions, 4096 entries
and 65,536 scalar products.
[Contraction program and worksheet](../examples/linear-algebra-and-tensors/precision-tensor-axis-contraction)

`tensor_moment(T,order,axes)` computes the population central moment
of order 2–8 over each axis group. All unselected axes retain their
source order. Subtracting a group reference value before calculating
the mean helps retain small fluctuations around a large offset.
Big integer and rational cells produce exact rational moments. MPFR
cells inherit working digits and rounding and return point values.
Complex point cells can also request even radial moments, using the distance
to the complex group mean and retaining an MPFR real result.
[Central-moment program and worksheet](../examples/linear-algebra-and-tensors/precision-tensor-moments)

`tensor_symmetry(T,[a,b],mode)` exchanges two distinct one-based axes of
equal extent. Choose `"symmetric"` for half the sum of the original tensor
and its axis swap, or `"alternating"` for half their difference. The result
retains the input shape. The alternating projection is zero where the two
indices are equal, and changes sign when they are exchanged.

`bigint` and `rational` inputs give exact rational results. Point inputs
inherit working precision and rounding. The backend computes each exchanged
pair once and mirrors its value to preserve its symmetry under directed
rounding. Complex inputs use transposition without conjugation. The
operation supports one axis pair in a tensor of rank two through eight and
up to 4096 cells.
[Program and worksheet](../examples/linear-algebra-and-tensors/precision-tensor-symmetry)

`tensor_covariance(T[,mode])` measures covariance between columns of a rank-two
precision tensor. Rows are observations. The default `"sample"` mode divides
by the row count minus one. `"population"` divides by the full row count.
The implementation centers each column before taking pairwise inner products.
Big integer and rational cases remain exact. Real and Hermitian complex
results inherit the input point precision and rounding. Point results are
numerical estimates. The native calculation accepts up to 4096 input cells
and 32 variables.
[Programs and worksheets](../examples/linear-algebra-and-tensors/precision-tensor-covariance)

`tensor_reduce(T,"sum",axes)` and `tensor_reduce(T,"mean",axes)` reduce
one axis or a vector of distinct axes. Unselected axes retain their source
order. Within each output entry the sum follows the original column-major
ordering, independent of the order of axis selectors. Full reduction
returns a one-entry tensor of shape `[1]`. Integer means return rational
entries. Rational means stay exact, and point means divide the accumulated
value at the inherited point precision.
[Reduction program and worksheet](../examples/linear-algebra-and-tensors/precision-tensor-axis-reductions)

`tensor_weighted_reduce(T,W,"mean",axes)` and the `"variance"` variant
apply nonnegative exact rational or integer weights from the rank-one
tensor W. The weights are normalized by their positive sum. Their order
follows column-major indexing across the selected axes in source order.
The same weight vector applies to every remaining slice. Integer and
rational statistics stay rational. Gaussian means stay Gaussian rational
and Gaussian population variances are real rational. MPFR and MPC inputs
retain the working digit and rounding policy; complex variances use the
squared distance to the complex mean.
[Weighted tensor program and worksheet](../examples/linear-algebra-and-tensors/weighted-precision-tensor-statistics)

`tensor_reduce(T,operation,axes)` accepts `"variance"` for population variance and
`"sample_variance"` for the sample estimate. The group divisor is its
size or its size minus one. Sample groups require at least two entries.
Exact integer and rational inputs give rational outputs. Point inputs
produce MPFR real variances, including complex input whose variance is
the sum of its real and imaginary variances. The native two-pass
algorithm shifts each group by its first entry before centering.
This avoids subtracting two large raw moments.
[Variance programs and worksheets](../examples/linear-algebra-and-tensors/precision-tensor-variance)

For real precision tensors, `tensor_reduce(T,operation,axes)` also supports
`min`, `max`, `range` and `median`. For a general quantile use
`tensor_quantile(T,p,axes)` with exact rational probability p in [0,1]. The
kernel sorts each group independently and interpolates at rank (n−1)p. Exact
entries give exact rational quantiles. The point route inherits the tensor's
working precision and rounding policy. It interpolates the resulting dyadic
values exactly and rounds the result once.
[Order statistics program and worksheet](../examples/linear-algebra-and-tensors/precision-tensor-order-statistics)

## Native solvers with precision tensors

`mplinsolve`, `mplstsq`, `mpqr`, `mpsvd`, `mpeigsym` and `mpexpm` accept rank-one
or rank-two dedicated precision tensors. Rank-one input denotes a column.
Exact `bigint` and `rational` cells retain their input values until the
native solver rounds them at the requested working precision. Point inputs
contribute their stored values. Matrix dimensions keep their ordinary
mathematical orientation while tensor storage stays column-major.

A call with a tensor input can expose its matrix results as rank-two
point tensors. For example, `mplinsolve` provides `value_tensor`, `mpqr`
provides `q_tensor` and `r_tensor`, and `mpeigsym` provides `values_tensor`
and `vectors_tensor`. `mpsvd` supplies `u_tensor`, `singular_values_tensor`
and `v_tensor`. Check `has_tensor_outputs` before taking these fields.
The symbolic results remain available. Numerical quality and conditioning
retain the same status fields as the existing multiprecision routines.

Complex `mplinsolve` uses native GNU MPC coordinates and the existing
MPFR complete-pivot solver on the real block representation. It accepts
order 1–8 and up to 16 right-hand sides. Its residual and condition
diagnostics use the infinity norm of the real block. Complex input is also
supported by `mplstsq` and `mpexpm`. `mpqr`, `mpsvd` and `mpeigsym`
use real matrices. See the paired
[precision tensor solver examples](../examples/linear-algebra-and-tensors/native-precision-tensor-linear-algebra).

The [complex least-squares program and worksheet](../examples/linear-algebra-and-tensors/complex-multiprecision-least-squares)
exercise a complex precision tensor with two inconsistent right-hand sides.

The [constant mass workflow](multiprecision-constant-mass-ode.md) applies
one precision factorization to the forcing and analytic Jacobian in
nonlinear real and complex integrations. It supports exact matrices and
dedicated precision tensors and rejects an unresolved mass operator.

`mplstsq` supports tall real and complex matrices and precision tensors,
with guard-precision checks of first-order optimality.
See the [rectangular least-squares contract](mpfr-rectangular-least-squares.md).

## Entire matrix functions

The [MPFR matrix-function workflow](multiprecision-entire-matrix-functions.md)
supports sine, cosine, hyperbolic sine and cosine, and phi1 through phi3,
with Fréchet derivatives and a mixed second exponential derivative.
Singular generators are supported. Each extracted block has an independent
precision-refinement check. The real and complex entire functions include
phi1 through phi6 and first, mixed second and mixed third derivatives.
The equivalent real block must fit at most 16 rows. The exact matrix order
bound depends on the selected function and derivative order.
[Real program and worksheet](../examples/linear-algebra-and-tensors/entire-matrix-functions-and-derivatives) ·
[Complex program and worksheet](../examples/linear-algebra-and-tensors/complex-multiprecision-matrix-exponential)

## Examples

- [Dedicated exact and multiprecision scalars](../examples/precision-arithmetic/dedicated-precision-scalars)
- [Dedicated precision tensors](../examples/precision-arithmetic/dedicated-precision-tensors)
- [Ordinary precision promotion](../examples/precision-arithmetic/ordinary-precision-promotion)
- [Mixed complex and algebra point values](../examples/precision-arithmetic/complex-precision-promotion)
- [Complex number field embeddings](../examples/precision-arithmetic/complex-number-field-embeddings)
- [Multivariable rational rank loci](../examples/symbolic-polynomials-and-ideals/multivariate-rational-rank-strata)
- [Certified complex eigenvectors](../examples/linear-algebra-and-tensors/certified-complex-eigenvectors)
- [Principal square root and logarithm](../examples/linear-algebra-and-tensors/principal-spd-matrix-functions)
- [Certified principal inverse square root](../examples/linear-algebra-and-tensors/certified-spd-inverse-square-root)
- [Exact octonion associator differential](../examples/algebra-and-identities/octonion-associator-differential)
- [Bounded nonlinear rational feasibility](../examples/symbolic-polynomials-and-ideals/nonlinear-rational-box-feasibility)

- [Exact matrices and ordered algebra operators](../examples/linear-algebra-and-tensors/exact-matrix-text-and-algebra-operators)
- [Complex multiprecision matrices](../examples/precision-arithmetic/multiprecision-complex-matrices)
- [Exact conditions and piecewise selection](../examples/symbolic-polynomials-and-ideals/exact-conditional-expressions)
- [Multiprecision QR](../examples/linear-algebra-and-tensors/multiprecision-qr)
- [Integer Hermite form](../examples/linear-algebra-and-tensors/integer-hermite-form)
- [Exact prime-field matrix analysis](../examples/linear-algebra-and-tensors/prime-field-matrices)
- [Exact cubic algebraic number field](../examples/precision-arithmetic/algebraic-number-fields)
- [Exact rational-function coefficients](../examples/symbolic-polynomials-and-ideals/rational-function-coefficients)
- [Exact quadratic basis change](../examples/algebra-and-identities/quadratic-basis-change)
- [Certified complex rectangular enclosures](../examples/symbolic-calculus-and-series/complex-rectangular-enclosures)
- [Complex inverse and special function bounds](../examples/symbolic-calculus-and-series/complex-inverse-and-special-function-bounds)
- [Certified complex matrix spectrum](../examples/linear-algebra-and-tensors/certified-complex-matrix-spectrum)
- [Rational canonical form](../examples/linear-algebra-and-tensors/rational-canonical-form)
- [Cubic coefficient algebra tables](../examples/algebra-and-identities/cubic-coefficient-algebra)
- [One-parameter algebra-property predicates](../examples/algebra-and-identities/symbolic-algebra-property-family)
- [Octonion associator tensor](../examples/algebra-and-identities/octonion-associator-tensor)
- [Certified complex matrix functions](../examples/linear-algebra-and-tensors/certified-complex-matrix-functions)
- [Ordered algebra rewrites with guards](../examples/algebra-and-identities/ordered-algebra-rewrites)
- [Multiprecision SVD](../examples/linear-algebra-and-tensors/multiprecision-svd)
- [Multiprecision symmetric eigensystem](../examples/linear-algebra-and-tensors/multiprecision-symmetric-spectrum)
- [Multiprecision point rounding](../examples/precision-arithmetic/multiprecision-point-rounding)
- [Multiprecision matrix exponential](../examples/linear-algebra-and-tensors/multiprecision-matrix-exponential)
- [Integer Smith normal form](../examples/linear-algebra-and-tensors/integer-smith-normal-form)
- [Univariate and multivariate affine assumption feasibility](../examples/symbolic-polynomials-and-ideals/symbolic-assumption-feasibility)
- [Rational rank strata](../examples/symbolic-polynomials-and-ideals/univariate-rational-rank-strata)

## Release A implementation scope

| Item | Implemented capability |
| --- | --- |
| A1 · Tensors | Exact declared-number-field contractions and reductions, plus weighted means and population variance for rational, Gaussian rational and multiprecision point tensors. [Exact algebraic tensors](exact-algebraic-number-tensors.md) |
| A2 · ODEs | Up to 16 real or eight complex states and dense clock-dependent mass matrices with numerical checks at evaluations. Complex equations can use the six principal inverse trigonometric and hyperbolic functions with domain guards. [ODE contract](multiprecision-complex-coordinate-ode.md) · [Mass matrices](multiprecision-constant-mass-ode.md) |
| A3 · Precision callbacks and Krylov | Restarted GMRES and BiCGSTAB over sparse or compiled matrix-free actions, with real diagonal or complex real/imaginary block Jacobi preconditioning. The solver recomputes the original residual independently. [Krylov solvers](multiprecision-krylov-actions.md) |
| A4 · Feasibility | Certified rational bivariate decomposition through degree six, exact trivariate lifting when a common quadratic coordinate exists, and independent block decomposition. [Trivariate feasibility](certified-trivariate-feasibility.md) |
| A5 · Number fields | Exact arithmetic through degree 32 and verified composita and embeddings of selected real and complex roots within the declared field bounds. [Composita](exact-number-field-composita.md) |
| A6 · Rank and solve loci | Exact rank and consistency charts with open interval domains, axis-wise Sturm proofs, selected coupled real certificates, and specialization at exact points in a declared containing field. [Rank charts](algebraic-parameter-rank-loci.md) · [Containing-field specialization](algebraic-rank-extension-points.md) |
| A7 · Matrix functions | Real and complex matrix exponential, trigonometric and hyperbolic functions and phi1–phi6, with mixed Fréchet derivatives through order three. [Matrix kernels and bounds](multiprecision-entire-matrix-functions.md) |
| A8 · Differential tensors | Exact selected and symmetric mixed partials and grouped direction contractions through order 256. Symmetric storage omits duplicate permutations and preserves the column multi-indices. [Order-132 program and worksheet](../examples/symbolic-calculus-and-series/symmetric-high-order-differentials) |

Exact claims apply to the documented coefficient, input, dimension and work
classes. More general coupled semialgebraic decisions and rank loci can
still return unresolved. ODE integration and Krylov residual checks are
numerical. The mass matrix must remain nonsingular over the integration
interval, and its native checks occur at evaluation times.

## Windows verification

[The current catalogue verification](pre-ml-catalogue-implementation.md#windows-verification)
includes the ten new Release A program and worksheet pairs, order-132 differential and contraction, and exact rank and feasibility checks.

The Windows release build passed 263 selected CTest cases serially,
including seven new program and worksheet pairs. The new examples cover
exact and multiprecision tensor variance, generic-fibre decomposition,
certified periodic orbit discovery, event-aligned state-dependent delay
integration, exact differential closure, and variational jets. The static
checker accepted all seven programs. Studio passed its offscreen startup
check.

### Earlier verification

Previous Windows release builds passed 248, 237, 224, 202, 173, 156 and 124 selected cases.

The local Windows Studio executable and CLI were rebuilt in
<code>build/windows-release</code>. All 41 selected CTest cases passed,
including both files in each of the five new program and worksheet example
pairs. The selected regressions cover the new exact and multiprecision
kernels, prior symbolic and precision workflows, checked export, workspace
persistence, and offscreen Studio interactions. The Research Explorer
tests verify scrolling to the lower controls and preserving the Command
Window within the Studio window. The offscreen startup smoke test passed
with <code>--smoke-test --no-session</code>. This run used Windows.

The Hermite implementation was also cross-checked against FLINT in 450
deterministic cases. The modular kernel regression independently enumerates
the solutions of all 64 binary 2-by-3 matrices.

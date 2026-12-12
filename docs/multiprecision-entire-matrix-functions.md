# Entire matrix functions at arbitrary precision

Use mpmatrixfun(A,name,digits) with a closed real or complex square matrix
or a precision tensor. Choose exp, sin, cos, sinh, cosh, or phi1 through
phi6. The entire functions are matrix functions, including at singular
matrices. In particular,

$$\varphi_j(A)=\sum_{k\ge0}\frac{A^k}{(k+j)!}.$$

For example, phi1 allows an exact-in-form exponential step for the
constant-forcing equation $x'=Ax+b$, where the numerical step is
$\exp(hA)x+h\varphi_1(hA)b$.

Use mpmatrixfun(A,"frechet_cos",digits,E) for the first derivative
with direction E, mpmatrixfun(A,"second_frechet_cos",digits,E,F) for
the mixed second derivative, or mpmatrixfun(A,"third_frechet_cos",digits,E,F,G)
for the mixed third derivative. Any supported function name can follow the
derivative prefix. Supply exactly one, two, or three matching direction
matrices. Complex directions promote the operation to MPC. Direction
orderings are summed with their multiplicities, preserving
noncommutativity. At zero, for example, the third derivative of the
exponential is the sum of the six ordered products divided by $3!$.

The algorithm evaluates the exponential on an upper-block-triangular
matrix. Successive superdiagonals carry the derivative directions.
For each phi index the block appends an identity superdiagonal, producing
the entire series without division by A. Real trigonometric and hyperbolic
functions use a real block pair. The complex versions use the corresponding
two-exponential identities with exact imaginary factors. Complex matrix
blocks are represented by their real and imaginary coordinates.

Base matrices have order from 1 through 8. An equivalent real block has at
most 16 rows. Let n be the matrix order and d the derivative order. The
block has $(d+1)n$ rows for real exponential and $(d+1+j)n$ rows for real
phi-j. Double those counts for the complex version or for each
trigonometric or hyperbolic block (use j=0). This permits, for example,
a complex exponential of order eight, a complex first exponential
derivative of order four, and a complex mixed third exponential derivative
of order two. The same order-two bound applies to complex mixed third
sine and cosine derivatives. Highly scaled or dense problems can exhaust
the resource budget.

Working precision is 2–220 decimal digits. Plain real mpexpm accepts
2–250 decimal digits and real matrices through order eight. Complex
mpexpm uses the same limits as the mpmatrixfun exp route.

The report supplies value and, when an argument is a precision tensor,
value_tensor. The derivative_order field gives the number of supplied
directions. The extracted matrix is checked at the requested precision
and at 30 additional decimal digits, after summing the ordered blocks.
Take the result when outcome is "evaluated". That refinement supplies
numerical evidence. The current operations cover entire functions and
do not include arbitrary branch-dependent matrix functions.

[Complex program and worksheet](../examples/linear-algebra-and-tensors/complex-matrix-functions-and-mixed-derivatives) ·
[Real program and worksheet](../examples/linear-algebra-and-tensors/entire-matrix-functions-and-derivatives) ·
[Real mixed second derivative](../examples/precision-arithmetic/multiprecision-mixed-exponential-sensitivity)

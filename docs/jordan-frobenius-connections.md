# Jordan endpoint Frobenius connections

Use the existing `fuchsian_singular_connection` operation with
`left_jordan` or `right_jordan` for endpoints with a nilpotent residue
part. The other endpoint can use an ordinary eigenbasis. Give the real
nilpotent part as a square exact rational matrix. Optional
`left_jordan_imaginary` and `right_jordan_imaginary` specify its
imaginary part. The declared basis, exponent rows, and nilpotent part
must satisfy the exact identity $A S=S(D+J)$, where $D$ is the diagonal
exponent matrix. The solver checks that $J$ is strictly upper triangular
and only couples equal exponents. It certifies invertibility of $S$ by
complex ball inversion.

The result fields `left_jordan_index` and `right_jordan_index` give
certified upper bounds on the nilpotency indices of $J$. An index of one
identifies a zero nilpotent part. The corresponding
`*_logarithmic_normal_form` field also covers logarithms introduced by
positive integer exponent gaps.

## How the series is certified

At pole $s$, let $u=z-s$ and $t=u/\eta$ for the matching anchor
displacement $\eta$. The analytic gauge $H(t)$ with $H(0)=I$
satisfies the coefficient equations of the
Poincaré–Dulac–Levelt normal form. At order $n$, the operator on the
gauge coefficient is $nI-\operatorname{ad}(D+J)$. On each block whose
exponent difference equals $n$, the gauge coefficient is set to zero.
The corresponding forcing gives the resonant coefficient $R_n$. On
each other block the homological inverse is a finite geometric series
in $\operatorname{ad}(J)$.

For orders above the checked seed, the inverse norm is bounded by
$1/(n-D_{\max}-2\lVert J\rVert_\infty)$, where $D_{\max}$ bounds the
real exponent differences. The recurrence uses the same weighted
convolution bound as the diagonal endpoint solver and includes the
resonant coefficients. Ball arithmetic propagates every coefficient
enclosure and adds the resulting tail bound at $t=1$.

The normalized frame is
$S H(t) u^D \exp((J+\sum_m R_m\eta^{-m})\log u)$.
The matrix inside the exponential either moves toward a larger real
exponent or toward an earlier basis vector at the same exponent. It is
nilpotent, so the exponential is a finite matrix polynomial in $\log u$.
The chosen logarithm trace applies to both factors. Matrix order, pole
count, matching anchors, and precision use the
[regular singular connection limits](fuchsian-singular-connections.md).

The [paired program and worksheet](../examples/symbolic-calculus-and-series/jordan-frobenius-connections)
compare the certified connection against an independently integrated
triangular system. The left residue is $J_{12}=1$ and the right residue
is $\operatorname{diag}(0,1)$. The left second solution is
$(\log z-z,1-z)^T$ and the right second solution is
$(z-1-\log z,z-1)^T$ on the matching real interval. With the common first
solution $(1,0)^T$, the connection is $\left(\begin{smallmatrix}1&-1\\0&-1\end{smallmatrix}\right)$.

See [Ilyashenko and Yakovenko on regular singular normal forms](https://yakovenko.wordpress.com/wp-content/uploads/2008/03/sect-16-from-thebook.pdf)
for the underlying holomorphic normal form.

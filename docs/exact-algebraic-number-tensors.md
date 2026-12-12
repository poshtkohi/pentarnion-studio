# Exact tensors over algebraic number fields

Use `sympoly("algebraic_tensor",A,a,options(modulus=f,shape=S,mode=...,axes=X))`.
Give a column of exact algebraic entries in column-major order. The first
axis varies fastest. The declared symbol `a` satisfies the same irreducible
rational modulus as in `algebraic_field`. Supply exact rational coefficients
in ascending degree order. The kernel uses arithmetic in the declared
power basis and verifies input domain conditions in that field.

Use `mode="contract"` and add `right=B,right_shape=T,right_axes=Y`.
The two axis lists pair in their listed order. Their corresponding extents
must match. Retain the uncontracted left axes in their source order, followed
by the uncontracted right axes in their source order. A full contraction
returns shape `[1]`. The product is bilinear in the declared field.

Use `sum`, `mean`, `variance` or `sample_variance` as the mode for
axis reduction. A reduction retains the order of all other axes. Population
variance divides the centered sum of squares by the group size. Sample
variance divides by one less than that size and requires at least two
entries in the group. Variance requires a real root selected by `lower`
and `upper` and verifies the centered result against the raw-moment identity.

The result fields include `value`, a column of reduced expressions in the
same generator, `tensor_shape`, a column describing its axes, and
`coefficients`, a matrix with one power-basis row per entry. The kernel
checks that the emitted expressions reproduce the exact field values.
To reuse a result, pass `value` and `tensor_shape` with the same field
descriptor in another exact operation. The report's `data` retains the
field descriptor and which input conditions were verified.

The FLINT-backed route accepts up to eight axes and 256 entries per tensor,
including the output, up to 8,192 coefficient-field products per
contraction, and up to 4,096 entries in the returned coefficient matrix.
The ordinary field degree, coefficient, output and work limits also apply.

[Program and worksheet](../examples/linear-algebra-and-tensors/exact-algebraic-number-tensors)

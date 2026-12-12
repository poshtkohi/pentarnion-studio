# Exact commuting-matrix Fuchsian monodromy

`symadvanced("fuchsian_matrix_monodromy",path,poles,residue_blocks)`
computes continuation of a fundamental matrix for the logarithmic system
`Y'(z) = sum_j R_j/(z-a_j) * Y(z)` around a supplied closed polygon.
The fundamental matrix begins at the identity at the first vertex.
Give exact rational pairs for the real and imaginary parts of each
path vertex and each pole. Stack one real rational square residue
matrix vertically per pole, in the same order. The accepted matrix
orders are two to four, with up to 16 distinct poles and 257 path
vertices. Each listed residue matrix must be nonzero.

The kernel uses two oriented ray counts to verify the exact winding
number at each pole and checks every commutator `R_j R_k - R_k R_j`.
Pairwise commutation lets us integrate the coefficient first and
take its exponential. Around a closed path this gives
`exp(2*pi*I*S)`, with `S = sum_j winding(j) * R_j`. When `S`
is nilpotent the exponential terminates. The kernel verifies
nilpotence and checks the polynomial identity `E'(w)=S E(w)`
and `E(0)=Id` before evaluating the real and imaginary parts at
`w=2*pi*I`. [Local monodromy for linear systems](https://yakovenko.wordpress.com/wp-content/uploads/2008/03/sect-16-from-thebook.pdf)

`value` holds the exact real part of the resulting matrix and
`imaginary_value` holds its exact imaginary part. The report
retains `nilpotence_index` and a column of `winding_numbers`
in pole order. Partial outcomes distinguish `pole_on_path`,
`noncommuting_residues` and `nonnilpotent_weighted_sum`.

The paired example uses a 3 by 3 system to recover both the
linear imaginary term and a quadratic real term in pi. It also
checks the reversed loop and a noncommuting pair.
[Program and worksheet](../examples/symbolic-calculus-and-series/fuchsian-matrix-monodromy)

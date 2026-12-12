# Exact polynomial syzygies

Use `sympoly("ideal_syzygies",F,X)` with one to eight rational polynomial
generators and up to five declared variables. The generators may include
zero or redundant entries. The result `value` has one column per input
generator and one row per returned relation. Each row `s` satisfies
`Σ s_i F_i = 0`. Adding a polynomial combination of these rows to any
particular coefficient representation yields another representation of
the same ideal element, and every change of representation arises this way.

The calculation constructs a Gröbner basis with a verified map back to
the original generators. It reduces the original inputs against that
basis and checks all critical pairs of the final basis. Standard
critical-pair relations generate the basis syzygy module. The kernel
transfers those relations back to the original generators and adds
the relations from composing the presentation maps. Exact substitution
checks every returned row. The generating set may contain redundancies.

Input degree is limited to 24. The usual polynomial degree, coefficient,
work and cancellation limits apply. The output allows up to 256 rows.
A nonzero principal generator returns an empty matrix with one column.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/exact-polynomial-syzygies)
[Schreyer’s syzygy algorithm, Steenpass dissertation, `4.2](https://kluedo.ub.rptu.de/frontdoor/deliver/index/docId/3840/file/Dissertation_Steenpass.pdf)
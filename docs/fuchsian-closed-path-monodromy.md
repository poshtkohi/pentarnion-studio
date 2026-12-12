# Closed-path continuation of scalar Fuchsian equations

Use `symadvanced("fuchsian_monodromy",path,poles)` to continue a solution of
`dy/dz = sum_j r_j/(z-p_j) * y` along a prescribed closed polygonal path.
Each path row is `[real,imaginary]`. Use between 4 and 257 rows and repeat
the first point in the last row. Each pole row is `[real,imaginary,residue]`.
Use 1 to 16 distinct poles with nonzero, real rational residues. Provide
the coordinates and residues exactly with `symexactmatrix("...")`.

For the normalized logarithmic derivative, the contour integral divided
by 2πi is the exact rational sum τ = Σ r_j n_j. Here n_j is the signed
winding number about pole j. Therefore a continued solution changes by
the same scalar multiplier exp(2πiτ) after one traversal. The primitive
is followed continuously along the specified path, so the multiplier
does not require a choice of principal-log branch at the endpoint.
[Winding numbers and the residue theorem](https://warwick.ac.uk/fac/sci/maths/people/staff/stefan_adams/complexanalysis2020.pdf#page=74)

Studio checks pole contact using exact determinants and dot products on
each segment, including endpoints. It computes winding numbers with two
perpendicular ray directions and requires exact agreement. The ray rule
uses half-open crossings, so a vertex on a counting ray is counted
consistently. Clockwise winding is negative. Repeated traversals,
self-intersections and retraced segments are accepted.

A successful result gives an exact rational phase in `value`, normalized
to [0,1). The exact unwrapped residue sum is `total_turns`. The reduced
phase denominator is the least positive order of the multiplier and
appears in `multiplier_order`. The `winding_numbers` column follows the
input pole order. `multiplier` is a readable exact root-of-unity formula.
A pole contact gives `outcome="pole_on_path"` and one-based `bad_pole`
and `bad_edge` fields. Its continuation values are unavailable.

The certificate is for this scalar first-order class and a closed
polygonal path. It does not perform open-path continuation, complex
nonreal residues, or higher-order differential-operator connection
problems.

[Program and worksheet](../examples/symbolic-calculus-and-series/fuchsian-closed-path-monodromy)

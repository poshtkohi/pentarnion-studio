EXACT PARAMETER CASES AND VERIFIED FLOWS

Run exact-parameter-cases-and-flows.p with penta-run or open the same-named
worksheet in Studio and choose Run All. These examples use the optional
native symbolic module and run without an external symbolic provider.

linear_cases and quadratic_cases classify exact real coefficient conditions.
For nonlinear coefficient dependencies the symbolic guards remain explicit.
Pass exact parameter values in rhs to specialize a branch.

diagonal_first_integral_cases computes every viable affine rate branch for
diagonal fields with up to three states. The branch basis_rows select monomials
from the exact value matrix. Degree one and two are supported.

darboux_search solves complete bounded linear families for supplied cofactors.
The automatic call checks zero and the cofactor candidates obtained from
F_i/x_i. Its coverage is partial. commuting_fields produces a basis of
polynomial G satisfying DG*F-DF*G=0 within the declared ansatz.

verify_auxiliary_trajectory checks the given rational ansatz, auxiliary
relations, initial data and denominator conditions. It preserves the auxiliary
parameter m and its real domain. The example's Jacobi auxiliary system is
supplied explicitly. The verifier does not compute an existence interval.

verify_affine_flow verifies a supplied rational change of coordinates and a
positive time scale. The exact value column is T*G-alpha*F(T*y+b). The report
records transformation details; algebra automorphism is a separate check.

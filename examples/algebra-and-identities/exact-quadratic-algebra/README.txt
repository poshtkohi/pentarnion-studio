Exact quadratic-field algebra import

Open project.pprj and explicitly run exact-quadratic-algebra.p. Keep the
two JSON tables in the same directory as the script. Both use the production
import_algebra entry point. The example needs native algebra and symbolic
computing support in Studio and runs on a CPU.

Aster is a user name for the canonical gamma=1 table. The JSON uses
coefficient_domain="quadratic" and field={"radicand":2,"embedding":"positive_real"}.
Each pair ["a","b"] denotes a+b*sqrt(2) with rational a and b. The existing
integer and rational-string spellings stand for b=0. JSON table indices are
zero-based. Studio uses declared basis names and one-based array indexing.

Start by running the unedited tables. To see what the exact comparison does,
make a copy of the whole folder and edit the coefficient of k in i*j. This is
the row with left=1 and right=2, and the term with output index 3. Change its
pair ["0","1/2"] to ["0","1/3"]. The comparison lists the changed ordered
basis pair and coordinate. The independent reference keeps the canonical
normalization and never reads the supplied JSON.

The second table is the same bilinear multiplication after a change of
coordinates. With positions numbered 0 through 4 and y=T*x, the example uses
y1=x1+x2 and y3=x3-x4, leaving the other coordinates unchanged. Each new
basis column is mapped by the inverse before evaluating the old product.
The output is mapped by T. The native program evaluates the two written
bracketings explicitly, and it tests F_y(T*x)=T*F_x(x),
J_y(T*x)=T*J_x(x)*T^-1, and the full sampled trajectory.

The field, Jacobian and trajectory comparison uses binary64 through the
positive real embedding. CVODE BDF with analytic Jacobians uses t=[0,0.35],
sample step 0.025, relative tolerance 1e-10 and absolute tolerance 1e-12.
Agreement is checked at 1e-12 for field and Jacobian Frobenius norms and
1e-8 for the trajectory. The earlier basis and associator results are exact.


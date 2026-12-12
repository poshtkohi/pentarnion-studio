 {"PENTA-symbolic","Symbolic Computing","Studio worksheet guide",QStringLiteral(R"HELP(
Use symbolic expressions to derive exact formulas, check identities, expand algebra-valued equations into coordinates, and retain conditions when you evaluate a result. A .pw worksheet keeps each derivation with its output. The same code runs in a .p script.

# First Calculation

Open a new worksheet, paste this block into a code group, and choose Run Group. It differentiates \(x^3/3\), checks the result against \(x^2\), and evaluates the derivative at \(x=2\).

```p
syms x real;
f = symexact(1/3)*x^3;
df = diff(f,x);
mathdisplay(df);
assert(symzero(df-x^2)=="proved");
display(symnumeric(df,options(x=2)));
```

The mathematical output is \(x^2\). The numerical output is 4. The declaration makes x a formal real variable. The call to symexact keeps the coefficient \(1/3\) exact. Replacing the declaration with real x=2 would give x a numerical value before the derivative is formed.

Use mathdisplay to typeset a result, display for text, and symnumeric for numerical evaluation with named bindings. A complete symbolic expression can also echo at a newline. A semicolon suppresses that automatic echo. Both explicit display commands work with a trailing semicolon.

# Choose A Workflow

| Goal | Start Here |
| --- | --- |
| Prove a scalar identity or evaluate a formula with conditions | [Symbolic Declarations and Ordered Products](penta-help://topic/PENTA-symbolic-declarations) |
| Derive component equations and integrate initial data | [Symbolic ODEs and Jacobians](penta-help://topic/PENTA-symbolic-odes) |
| Transform a differential system into new coordinates | [Symbolic Coordinate Charts and Domains](penta-help://topic/PENTA-symbolic-charts) |
| Interpret polynomial classifications and the strength of a result | [Advanced Symbolic Computation and Evidence](penta-help://topic/PENTA-symbolic-advanced) |

# Work In A Worksheet

1. Put declarations and the algebra selection in the first code group.
2. Keep derivations, numerical evaluations, and plots in separate groups so their dependencies are visible.
3. After changing an upstream declaration, use Run All or rerun the groups in order before reading later results.

Choose + Math to enter a graphical equation. The Math Symbols panel inserts fractions, matrices, radicals, Greek symbols, and declarations. Use Tab or the arrow keys to move within an equation and Enter to evaluate it. Right-click an inline result for its available copy and explanation actions. Explanation through Copilot uses the provider you configure when you choose Send. Help and local calculations work offline.

Saving retains a bounded historical display. Opening a saved worksheet leaves its calculations and exports idle until you run it. Preserve the source and rerun the worksheet when you need live figures or fresh results.

See examples/algebra-and-identities/symbolic-algebra-and-odes/graphical-commutator.pw and specs/symbolic_workflows_v0_2.txt.
)HELP")},
 {"PENTA-symbolic-declarations","Symbolic Declarations and Ordered Products","Studio worksheet guide",QStringLiteral(R"HELP(
Declare formal variables before constructing expressions. Use syms x y real for real variables and syms z complex for a complex variable. For a formal Pentarnion, declare pentarnion p without an initializer under an explicit use_algebra selection. An initialized numerical value keeps its numerical meaning.

# Simplify and Keep The Domain

The quotient below equals \(x+1\) wherever \(x-1\) is nonzero. Studio displays a sum of fractions and retains the denominator condition. Its derivative also retains this condition and equals 1 on the same domain.

```p
syms x real;
f = simplify((x^2-1)/(x-1));
df = diff(f,x);
mathdisplay(f);
mathdisplay(df);
display(symnumeric(f,options(x=3)),symnumeric(df,options(x=3)));
```

The evaluation at x=3 returns 4 for f and 1 for its derivative. At x=1 Studio reports the violated condition. Keep the original expression or the recorded conditions when reusing a simplified formula.

| Operation | What To Check |
| --- | --- |
| expand, simplify, factor | Read retained restrictions after transformations. Factor extracts supported common factors. |
| diff, jacobian | Differentiate by the declared variable or ordered variable vector. |
| symcompose | Replace several formal variables simultaneously. Order the formal and actual lists consistently. |
| symzero | Read proved, disproved, or unknown. An unknown result leaves the identity unresolved. |
| symnumeric | Supply the free symbols by name. Evaluation checks their conditions. |

Numeric literals can remain exact inside a checked symbolic expression. Lift a closed exact expression with symexact before intermediate rounding can occur. Lifting an already computed binary64 variable marks its approximate origin.

# Expand Two Product Groupings

The expression p=x*i+y*j has a formal real coefficient on i and one on j. Compare two groupings with the same operand order.

```p
use_algebra("A_gamma",gamma=1);
syms x y real;
pentarnion p = x*i+y*j;
left = (p*j)*ell;
right = p*(j*ell);
display(symoriginal(left));
mathdisplay(symcomponents(left-right));
pentarnion gap = symnumeric(left-right,options(x=1,y=0));
assert(norm2(gap)>0);
display(gap);
```

The symbolic component column follows the ordered basis \((1,i,j,k,\ell)\). The final evaluation specializes p to i and gives a nonzero associator. Changing parentheses can change the vector field even when the symbols and their order stay the same.

For a named algebra, initialize algebra H with builtin_algebra("quaternion"), then declare element<H> q without an initializer. Its component column has four entries. An imported multiplication table defines its own basis and laws. Keep elements in their declared algebra when operating on them.

See examples/algebra-and-identities/symbolic-algebra-and-odes/scalar-and-matrix.p and examples/algebra-and-identities/exact-pentarnion-symbolics/basis-and-grouping.p.
)HELP")},
 {"PENTA-symbolic-odes","Symbolic ODEs and Jacobians","Studio worksheet guide",QStringLiteral(R"HELP(
Use symode to register an exact component vector field, symjacobian to differentiate it in a specified state order, and symsolve to integrate a numerical initial condition using the native solver.

# Check Scalar Decay Against An Exact Solution

The model is \(x'=-2x\) with \(x(0)=1\). Its exact Jacobian is the one-by-one matrix \([-2]\), and its solution is \(e^{-2t}\). Check that candidate's differential residual before comparing the numerical trajectory.

```p
syms t x real;
decay = symode(-2*x,[x],t);
mathdisplay(symjacobian(decay));
mathdisplay(symresidual(decay,[exp(-2*t)]));
record solved = symsolve(decay,[1],options(t0=0,t1=1,
    sample_step=0.25,method="bdf"));
assert(abs(solved.values(end,1)-exp(-2))<1e-5);
display(solved.t(1),solved.t(end),solved.values);
```

The residual is zero for the supplied trajectory. The numerical values start at 1 and end near 0.1353353. The rows of solved.values correspond to sample times in solved.t. Each column follows the state order passed to symode. The sampling interval sets the output grid for this adaptive solve.

# Derive A Pentarnion Commutator Flow

Use explicit components when naming states in a paper or comparing corresponding columns across simulations. This example uses \(p'=i(pp)-(pp)i\) at \(\gamma=1\).

```p
use_algebra("A_gamma",gamma=1);
syms t s x y z w real;
pentarnion p = s+x*i+y*j+z*k+w*ell;
F = i*(p*p)-(p*p)*i;
components = symcomponents(F);
assert(symzero(components(1))=="proved");
assert(symzero(components(2))=="proved");
model = symode(F,[s;x;y;z;w],t);
mathdisplay(model);
mathdisplay(symjacobian(model));
```

Studio returns five equations and a five-by-five Jacobian. Here \(s'=x'=0\), so those coordinates stay at their initial values. The other equations come from the ordered multiplication table. Use symcode to inspect the generated checked component source.

# Interpret Checks and Failures

- A zero symbolic residual verifies the supplied candidate on its retained domain. Verify initial or boundary conditions separately.
- Put one initial value per declared state. A swapped order can produce a valid solve of a different initial-value problem.
- Inspect guard_monitoring when the model has domain restrictions. Some guards can use root events. Other conditions can only be checked at samples, which can miss excursions between them.

See examples/algebra-and-identities/symbolic-algebra-and-odes/commutator.pw and specs/symbolic_workflows_v0_2.txt.
)HELP")},
 {"PENTA-symbolic-charts","Symbolic Coordinate Charts and Domains","Studio worksheet guide",QStringLiteral(R"HELP(
A chart relates original coordinates x to new coordinates q through \(x=\Phi(q,t)\). Studio applies the chain rule when it transforms a component ODE. A time-dependent chart contributes an explicit time derivative even if the original field vanishes.

\[D_q\Phi(q,t)\,\dot{q}=F(\Phi(q,t),t)-\partial_t\Phi(q,t)\]

# Follow A Stationary Point From A Moving Chart

In the original coordinates the point is stationary. The chart translates at rates 2 and −3. Its moving coordinates therefore satisfy \(u'=-2\) and \(v'=3\).

```p
syms t x y u v real;
stationary = symode(symexact([0;0]),[x;y],t);
chart = symcoords(stationary,"custom",options(
    coordinates=[u;v],forward=[u+2*t;v-3*t],
    inverse=[x-2*t;y+3*t],time=t));
moving = symtransform(stationary,chart);
mathdisplay(moving);
mathdisplay(symresidual(moving,[1-2*t;4+3*t]));
matrix point = symmap(chart,options(u=1,v=4,t=0.5));
matrix recovered = symmap(chart,options(x=2,y=2.5,t=0.5),"inverse");
assert(abs(point(1)-2)<1e-12 && abs(point(2)-2.5)<1e-12);
assert(abs(recovered(1)-1)<1e-12 && abs(recovered(2)-4)<1e-12);
display(point,recovered);
```

The forward map sends \((u,v)=(1,4)\) to \((x,y)=(2,2.5)\) at \(t=0.5\). The inverse recovers the moving coordinates, and the candidate trajectory has zero residual.

# Choose The Radius For A Five-Coordinate Chart

hyperspherical5 works with the five ordered coordinates of a Pentarnion model. For the scaling field \(p'=2p\), the coefficient radius satisfies \(r'=2r\) and the angular rates vanish on a regular chart domain.

```p
use_algebra("A_gamma",gamma=1);
pentarnion p;
real t;
scaling = symode(2*p,symcomponents(p),t);
chart = symcoords(scaling,"hyperspherical5",options(radius="coefficient"));
mathdisplay(symtransform(scaling,chart));
```

With radius="metric" the supplied Gram matrix defines the radius. The coordinate change leaves the original multiplication table in effect. symmetric returns the pullback metric. The chart exposes conditions on its coordinates and any eliminated pivots. At a singular chart point, choose another local chart or use the original component equations.

See examples/ordinary-differential-equations/symbolic-coordinate-odes/moving-affine-chart.p and examples/algebra-and-identities/symbolic-algebra-and-odes/coordinate-experiments.pw.
)HELP")},
 {"PENTA-symbolic-advanced","Advanced Symbolic Computation and Evidence","Studio worksheet guide",QStringLiteral(R"HELP(
Choose an operation by its coefficient domain and mathematical goal. sympoly provides bounded exact polynomial analysis. symstructure uses the supplied multiplication table for algebraic structure questions. symadvanced reports provider support and the evidence returned by the selected operation.

# Classify A Family At Exceptional Points

Consider \(t x^2+(t-1)/(t+1)\). Supply the coefficients of \(x^2,x,1\) as a column, and identify t as the real parameter. The analysis partitions the real line using branch boundaries and excluded points.

```p
syms t real;
symbolic_matrix family=[t;0;(t-1)/(t+1)];
record partition=sympoly("quadratic_root_partition",family,t);
assert(partition.has_value==1);
assert(partition.cell_count==7);
assert(symzero(partition.value(2,5))=="proved");
assert(symzero(partition.value(4,1))=="proved");
assert(symzero(partition.value(6,4)-2)=="proved");
display(partition.text);
```

The result contains seven cells. At t=−1 the denominator vanishes and domain admission is zero. At t=0 the degree falls to zero. At t=1 the polynomial has a double root. The example checks those three events in the typed result matrix.

Its five columns are polynomial degree, distinct real root count, distinct complex root count including real roots, maximum root multiplicity, and domain admission. The detailed report provides exact boundary and sample information. Use it to identify which case a table row represents before applying the classification.

# Read Conditions and Evidence

| Result Field | What It Tells You |
| --- | --- |
| execution | Whether the operation completed, returned partial results, or lacked a provider. |
| coverage | Which branches or portion of the requested domain were handled. |
| verification | What the engine checked, such as an exact residual or certificate. |
| conditions | Assumptions, excluded points, guards, or restrictions retained by the result. |
| has_value and value | Whether a typed result is available for subsequent calculations. |

For example, request a general antiderivative and inspect the report before reading its value. The current engine reports the operation as unavailable and retains the structured input.

```p
syms x real;
record report = symadvanced("integrate",sin(x),x);
mathdisplay(report);
```

Some exact numerical kernels need the optional FLINT provider. They handle their documented coefficient domains and array sizes. Exact residual checks, validated numerical enclosures, and formal proof checks give different kinds of evidence. Read the verification alongside the assumptions before drawing a conclusion.

See examples/symbolic-polynomials-and-ideals/symbolic-quadratic-root-partition/quadratic-roots-across-parameter-cells.pw and docs/ADVANCED_SYMBOLIC_SUPPORT.md.
)HELP")},

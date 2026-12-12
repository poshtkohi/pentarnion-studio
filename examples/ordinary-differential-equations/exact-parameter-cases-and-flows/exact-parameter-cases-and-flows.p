% Exact parameter cases and verified flows
% Run All to classify parameter branches, search for exact polynomial invariants and check supplied flow transformations. The mathematical report shows both the result and its scope.

syms x y z p s c d m a b q real;

% Parameter boundaries
% The linear system a*x=b may have one, zero or infinitely many solutions. The quadratic has an additional repeated-root boundary at b²−4*a*q=0.

record scalar_linear = sympoly("linear_cases",[a;b],[a;b]);
assert(scalar_linear.execution == "completed");
mathdisplay(scalar_linear);
record scalar_quadratic = sympoly("quadratic_cases",[a;b;q],[a;b;q]);
assert(scalar_quadratic.verification == "exact_coefficient_classification");
mathdisplay(scalar_quadratic);
record repeated_root = sympoly("quadratic_cases",[a;b;q],[a;b;q],options(rhs=symexact([1;2;1])));
assert(repeated_root.execution == "completed");
mathdisplay(repeated_root);

% A diagonal field with variable rates
% For x′=a*x and y′=b*y, the degree-two integrals change on a=0, b=0 and a+b=0. Specializing to a=1/3 and b=−1/3 selects the branch where x*y is invariant. The one-based basis_rows entries in the report refer to the displayed monomial column.

record integral_cases = sympoly("diagonal_first_integral_cases",[a;b],[x;y;a;b],options(state_count=2,degree=2));
assert(integral_cases.verification == "exact_coefficient_classification");
mathdisplay(integral_cases);
record resonant = sympoly("diagonal_first_integral_cases",[a;b],[x;y;a;b],options(state_count=2,degree=2,rhs=[symexact("1/3");symexact("-1/3")]));
assert(resonant.execution == "completed");
mathdisplay(resonant);

% Darboux polynomials and commuting fields
% For F=(x²,x*y), every linear combination of x and y has cofactor x. The ratio y/x is an integral where x is nonzero. The commuting-field matrix puts the original flow in its first column when it lies within the degree bound.

record darboux_family = sympoly("darboux_search",[x^2;x*y],[x;y],options(degree=1));
assert(darboux_family.verification == "exact_residual_verified");
assert(darboux_family.coverage == "partial");
mathdisplay(darboux_family);
record y_over_x = sympoly("verify_rational_integral",[x^2;x*y],[x;y],options(rhs=[y;x]));
assert(y_over_x.verification == "exact_residual_verified");
mathdisplay(y_over_x);
record commuting = sympoly("commuting_fields",[2*x;3*y],[x;y],options(degree=1));
assert(commuting.verification == "exact_residual_verified");
mathdisplay(commuting);

% A rational Jacobi trajectory
% The auxiliary IVP starts at (s,c,d)=(0,1,1). Its two relations are preserved by the auxiliary ODE. The fourth state p=1/(2+s) starts at 1/2. The candidate is verified where 2+s is nonzero by reducing the ODE residuals modulo the auxiliary relation ideal.

record jacobi = sympoly("verify_auxiliary_trajectory",
    [y*z;-x*z;-m*x*y;-p^2*y*z+x^2+y^2-1], [x;y;z;p;s;c;d;m],
    options(state_count=4,aux_count=3,relation_count=2,
        rhs=[c*d;-s*d;-m*s*c;s^2+c^2-1;d^2+m*s^2-1;
             s;c;d;1/(2+s);0;1;1;0;1;1;1/2]));
assert(jacobi.verification == "exact_residual_verified");
mathdisplay(jacobi);

% An exact flow comparison
% The coordinate change has a nondiagonal matrix and a nonzero translation. Physical time advances by 3/2 for each unit of the new clock. The residual of T*G − (3/2)*F(T*y+b) has two zero components.

record affine = sympoly("verify_affine_flow",
    [x;2*y;(9-3*y)/2;(6*x+9*y-15)/2], [x;y],
    options(rhs=symexact([2;1;1;1;1;-1;1.5])));
assert(affine.verification == "exact_coefficient_comparison");
mathdisplay(affine);

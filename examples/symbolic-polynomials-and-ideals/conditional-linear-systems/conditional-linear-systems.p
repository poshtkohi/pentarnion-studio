% Diagonal rank and nullspace
% For diag(a,b), the zero and nonzero combinations of a and b give four branches. The specialization (a,b)=(0,3) returns a kernel basis with the first coordinate free. The specialization (2,3) has full rank.

syms a b real;
D = [a,0;0,b];
record diagonal = sympoly("linear_system_cases",D,[a;b],options(rows=2,columns=2));
assert(diagonal.verification=="exact_determinantal_certificates");
mathdisplay(diagonal);

record diagonal_singular = sympoly("linear_system_cases",D,[a;b],options(rows=2,columns=2,rhs=symexact([0;3])));
assert(symnumeric(diagonal_singular.value(1))==1);
assert(symnumeric(diagonal_singular.value(2))==0);
mathdisplay(diagonal_singular);

record diagonal_regular = sympoly("linear_system_cases",D,[a;b],options(rows=2,columns=2,rhs=symexact([2;3])));
assert(diagonal_regular.execution=="completed");
mathdisplay(diagonal_regular);

% Coupled parameter-dependent linear system
% In the augmented matrix, the last column is the right-hand side. The second coefficient row is a times the first. Consistency requires b=a. At (2,2) the first result column is the kernel vector and the second is a particular solution. At (2,3) only the homogeneous kernel remains.

C = [a,1,1;a^2,a,b];
record coupled = sympoly("linear_system_cases",C,[a;b],options(rows=2,columns=2,augmented=1));
assert(coupled.verification=="exact_determinantal_certificates");
mathdisplay(coupled);

record on_boundary = sympoly("linear_system_cases",C,[a;b],
    options(rows=2,columns=2,augmented=1,rhs=symexact([2;2])));
assert(symnumeric(on_boundary.value(1,1))==-0.5);
assert(symnumeric(on_boundary.value(2,1))==1);
assert(symnumeric(on_boundary.value(1,2))==0.5);
assert(symnumeric(on_boundary.value(2,2))==0);
mathdisplay(on_boundary);

record off_boundary = sympoly("linear_system_cases",C,[a;b],
    options(rows=2,columns=2,augmented=1,rhs=symexact([2;3])));
assert(off_boundary.execution=="completed");
mathdisplay(off_boundary);

% Real feasibility
% The rank-zero branch of [a^2+1] is empty over the reals. The rank-zero branch of [a^2-2] occurs at its two real irrational roots. The result distinguishes these branches by exact Sturm analysis.

record positive = sympoly("linear_system_cases",a^2+1,a,options(rows=1,columns=1));
record irrational_drop = sympoly("linear_system_cases",a^2-2,a,options(rows=1,columns=1));
assert(positive.evidence=="exact_identity_checked");
assert(irrational_drop.evidence=="exact_identity_checked");
mathdisplay(positive);
mathdisplay(irrational_drop);

% Algebra multiplication with parameters
% The columns of left multiplication by a+b·eps are generated from the dual-number products. At eps, the matrix kernel agrees with the direct exact structure calculation. At the unit, the coefficient matrix has full rank.

algebra Dual = builtin_algebra("dual");
element<Dual> parameterized = a*Dual.one + b*Dual.eps;
unit_column = symcomponents(parameterized*Dual.one);
eps_column = symcomponents(parameterized*Dual.eps);
L = [unit_column(1),eps_column(1);unit_column(2),eps_column(2)];
record at_infinitesimal = sympoly("linear_system_cases",L,[a;b],options(rows=2,columns=2,rhs=symexact([0;1])));
record direct_dual_kernel = symstructure("left_kernel",Dual,Dual.eps);
assert(symnumeric(at_infinitesimal.value(1))==symnumeric(direct_dual_kernel.value(1)));
assert(symnumeric(at_infinitesimal.value(2))==symnumeric(direct_dual_kernel.value(2)));
mathdisplay(at_infinitesimal);
record at_unit = sympoly("linear_system_cases",L,[a;b],options(rows=2,columns=2,rhs=symexact([1;0])));
assert(at_unit.execution=="completed");
mathdisplay(at_unit);

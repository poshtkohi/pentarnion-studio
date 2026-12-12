% Rank-one exceptions occur at a and at x^2=a, even though the latter roots
% are not in the coefficient field. Select the positive sqrt(2) embedding.
syms a x y real;
symbolic_matrix f=symexactmatrix("[-2;0;1]");
symbolic_matrix A=[x-a,0;0,x^2-a];
symbolic_matrix b=symexactmatrix("[1;0]");
record charts=sympoly("algebraic_system_cases",A,a,
    options(modulus=f,lower="1",upper="3/2",parameters=x,rhs=b));
assert(charts.field_degree==2 && charts.generic_rank==2 && charts.case_count==3);
assert(charts.unresolved_feasibility_count==0 && charts.generator_embedding=="isolated_real");
record at_a=sympoly("algebraic_system_cases",A,a,
    options(modulus=f,lower="1",upper="3/2",parameters=x,rhs=b,point=a));
assert(at_a.specialized_rank==1 && at_a.specialized_system=="inconsistent");
record at_one=sympoly("algebraic_system_cases",A,a,
    options(modulus=f,lower="1",upper="3/2",parameters=x,rhs=b,point=1));
assert(at_one.specialized_rank==2 && at_one.specialized_system=="consistent");
record exact=sympoly("algebraic_field",at_one.value(1,1)+1+a,a,options(modulus=f));
assert(symzero(exact.value(1,1))=="proved" && symzero(exact.value(1,2))=="proved");

% The identity after cancellation does not restore the original pole.
symbolic pole=(x-a)/(x-a);
record excluded=sympoly("algebraic_system_cases",pole,a,
    options(modulus=f,lower="1",upper="3/2",parameters=x,point=a));
assert(excluded.domain_status=="excluded" && excluded.case_count==0);

% Reduction modulo a^2-2 controls the generic rank of this two-parameter matrix.
symbolic_matrix M=[(a^2-2)*x,1;0,y];
record multi=sympoly("algebraic_system_cases",M,a,
    options(modulus=f,lower="1",upper="3/2",parameters=[x;y]));
assert(multi.generic_rank==1 && multi.case_count==1);
mathdisplay(at_one.value);

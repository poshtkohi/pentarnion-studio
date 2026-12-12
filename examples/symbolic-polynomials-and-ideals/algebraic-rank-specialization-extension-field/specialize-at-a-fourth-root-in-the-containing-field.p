% The coefficient field is Q(a) with a = sqrt(2). The point is outside Q(a).
syms a b x real;
symbolic_matrix f=symexact([-2;0;1]);
symbolic_matrix g=symexact([-2;0;0;0;1]);
symbolic_matrix A=[x-a,0;0,x^2-a];
symbolic_matrix rhs=symexact([1;0]);
record containing=options(generator=b,modulus=g,lower="1",upper="5/4",image=b^2);
record at_b=sympoly("algebraic_system_cases",A,a,
    options(modulus=f,lower="1",upper="3/2",parameters=x,rhs=rhs,
        point=2/b^3,specialization_field=containing));
assert(at_b.execution=="completed" && at_b.domain_status=="in_domain");
assert(at_b.source_field_degree==2 && at_b.specialization_field_degree==4);
assert(at_b.specialization_embedding_status=="selected_roots_verified");
assert(symzero(at_b.specialization_generator_image(1,3)-1)=="proved");
assert(at_b.specialized_rank==1 && at_b.specialized_system=="consistent");
record residual=sympoly("algebraic_field",
    at_b.value(1,2)*(b-b^2)-1,b,options(modulus=g));
assert(symzero(residual.value(1,1))=="proved" && symzero(residual.value(1,2))=="proved");
assert(symzero(residual.value(1,3))=="proved" && symzero(residual.value(1,4))=="proved");
mathdisplay(at_b.value);

% A canceled denominator at the fourth root remains excluded.
symbolic pole=(x^2-a)/(x^2-a);
record excluded=sympoly("algebraic_system_cases",pole,a,
    options(modulus=f,lower="1",upper="3/2",parameters=x,point=b,specialization_field=containing));
assert(excluded.domain_status=="excluded" && excluded.case_count==0);

% Exact rational polynomials, ideal membership, real roots and first integrals.

syms x y z w v auxiliary real;

record reduced_fraction = sympoly("normalize",(x^2-1)/(x-1),x);
assert(reduced_fraction.has_value == 1);
assert(symnumeric(reduced_fraction.value,options(x=2)) == 3);
mathdisplay(reduced_fraction);

record quotient_and_remainder = sympoly("divide",x^3+1,x,options(rhs=x-1));
assert(quotient_and_remainder.verification == "algebraic_certificate_verified");
assert(symnumeric(quotient_and_remainder.value) == 2);
mathdisplay(quotient_and_remainder);

record certificate = sympoly("reduce",x^3-1,[x;y],options(rhs=[x*y-1;y^2-x]));
assert(certificate.verification == "algebraic_certificate_verified");
assert(symnumeric(certificate.value) == 0);
mathdisplay(certificate);
record projection = sympoly("groebner",x*y-1,[y;x],options(eliminate=1));
assert(projection.execution == "completed");
mathdisplay(projection);

record isolated = sympoly("isolate_real",x*(x^2-2)^2,x,options(bits=10));
assert(isolated.execution == "completed");
assert(isolated.verification == "algebraic_certificate_verified");
mathdisplay(isolated);

record invariants = sympoly("first_integrals",[-y;x;-w;z;v],[x;y;z;w;v],options(degree=2));
assert(invariants.verification == "exact_residual_verified");
mathdisplay(invariants);

record darboux = sympoly("verify_darboux",[x;-y],[x;y],options(rhs=[x*y^2;-1]));
assert(darboux.verification == "exact_residual_verified");
mathdisplay(darboux);
record ratio_integral = sympoly("verify_rational_integral",[x;y],[x;y],options(rhs=[x;y]));
assert(ratio_integral.verification == "exact_residual_verified");
mathdisplay(ratio_integral);
record singular_constraint = sympoly("verify_invariant_ideal",1,x,options(rhs=x^2));
assert(singular_constraint.verification == "unknown");
mathdisplay(singular_constraint);

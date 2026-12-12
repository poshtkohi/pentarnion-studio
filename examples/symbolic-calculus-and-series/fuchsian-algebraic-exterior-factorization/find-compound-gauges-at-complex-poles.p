% Theta=(x^2+1)D-1, L=(Theta^2-2)(Theta^2-3).
% Infinity and the roots of F are regular singular. No scalar exponent belongs to Q(i).
% A conjugate pair of scalar indicial exponents has the field-valued sum -a at F(a)=0.
syms x real;
symbolic F=x^2+1;
symbolic_matrix L=[2;F*(8*x^3+16*x*F-16*x^2-8*F+2*x+6);
    F^2*(28*x^2+8*F-24*x+1);F^3*(12*x-4);F^4];
record derived=sympoly("operator_factor",L,x,options(search="fuchsian_algebraic_exterior"));
assert(derived.outcome=="exact_factor" && derived.right_order==2 && derived.exterior_search_complete==1);
assert(symzero(derived.remainder(1))=="proved");
display(derived.exterior_attempts);
mathdisplay(derived.right_factor);

record capped=sympoly("operator_factor",L,x,options(search="fuchsian_algebraic_exterior",factor_order=2,max_degree=2));
assert(capped.outcome=="exterior_search_unresolved" && capped.exterior_search_complete==0);

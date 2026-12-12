% The scalar indicial roots are ±sqrt(2) and ±sqrt(3).
% Each conjugate pair supplies a rational exponent in the exterior square.
syms x real;
symbolic_matrix L=[6;-4*x;2*x^2;6*x^3;x^4];
record result=sympoly("operator_factor",L,x,options(search="fuchsian_exterior"));
assert(result.outcome=="exact_factor" && result.right_order==2 && result.exterior_search_complete==1);
assert(symzero(result.remainder(1))=="proved");
display(result.exterior_attempts);
mathdisplay(result.right_factor);

% The degree is derived from indicial exponents. A smaller budget gives an unresolved report.
record capped=sympoly("operator_factor",L,x,options(search="fuchsian_exterior",factor_order=2,max_degree=3));
assert(capped.outcome=="exterior_search_unresolved" && capped.exterior_search_complete==0);

syms x real;
symbolic p=x^2+1;
symbolic_matrix L=[-2;0;p];
% L annihilates p, so D-p'/p is a certified automatic right factor.
record found=sympoly("operator_factor",L,x,options(search="rational_solution",degree=2));
assert(found.outcome=="exact_factor" && found.right_order==1);
assert(symzero(found.solution_witness-p)=="proved");
record normalized=sympoly("normalize",p*found.right_factor(1)+2*x,x);
assert(symzero(normalized.value)=="proved");
mathdisplay(found.right_factor);

% A nonconstant leading coefficient is allowed in a supplied divisor.
symbolic_matrix B=[-2*x;p];
record division=sympoly("operator_factor",L,x,options(right=B,coefficient_field="rational"));
assert(division.outcome=="exact_factor" && division.result_order==1);
assert(symzero(division.value(1))=="proved" && symzero(division.value(2)-1)=="proved");

% Expose p(x)/s(x) with a fixed nonconstant denominator.
symbolic_matrix inverse_problem=[-2;0;x^2];
record inverse_solution=sympoly("operator_factor",inverse_problem,x,options(search="rational_solution",degree=0,denominator=x));
assert(inverse_solution.outcome=="exact_factor");
record normalized_inverse=sympoly("normalize",x*inverse_solution.solution_witness-1,x);
assert(symzero(normalized_inverse.value)=="proved");

% The common right divisor certifies the intersection of the two kernels.
symbolic_matrix other=[-2*x-2;p;p];
record shared=sympoly("operator_closure",L,x,options(right=other,operation="greatest_common_right_divisor"));
assert(shared.result_order==1 && shared.verification_method=="ordered_divisions_and_left_bezout_identity");
record same=sympoly("normalize",shared.value(1)-found.right_factor(1),x);
assert(symzero(same.value)=="proved");
mathdisplay(shared.value);

% Differential and multiplication operators do not commute.
use_algebra("A_gamma",gamma=1);
syms x real;
symbolic_matrix derivative=symexact([0;1]);
symbolic_matrix second_derivative=symexact([0;0;1]);
record dx=sympoly("operator_compose",derivative,x,options(right=x));
record xd=sympoly("operator_compose",x,x,options(right=derivative));
assert(dx.verification=="algebraic_certificate_verified");
assert(dx.result_order==1);
assert(symzero(dx.value(1)-xd.value(1)-1)=="proved");
assert(symzero(dx.value(2)-xd.value(2))=="proved");
% D^2 composed with multiplication by x^2 gives 2+4*x*D+x^2*D^2.
record product_operator=sympoly("operator_compose",second_derivative,x,options(right=x^2));
assert(product_operator.result_order==2);
assert(symzero(product_operator.value(1)-2)=="proved");
assert(symzero(product_operator.value(2)-4*x)=="proved");
assert(symzero(product_operator.value(3)-x^2)=="proved");
record acted=sympoly("operator_apply",product_operator.value,x,options(argument=x^3));
assert(acted.verification=="algebraic_certificate_verified");
assert(symzero(acted.value-20*x^3)=="proved");
mathdisplay(product_operator.value);
mathdisplay(acted.value);

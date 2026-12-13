% Independent tests of the exact operations used by the quaternion proofs.
algebra H = builtin_algebra("quaternion");
syms x y real;

symbolic_element a = symfromcomponents([symexact(2);x;y;symexact(3)], H);
symbolic_matrix mapped = symcomponents(a);
assert(symzero(mapped(1)-2)=="proved");
assert(symzero(mapped(2)-x)=="proved");
assert(symzero(mapped(3)-y)=="proved");
assert(symzero(mapped(4)-3)=="proved");
symbolic_element e = symexact(H.i);
symbolic_element f = symexact(H.j);
symbolic_element g = symexact(H.k);
symbolic_matrix forward = symcomponents(e*f-g);
symbolic_matrix reversed = symcomponents(f*e-g);
assert(symzero(forward(4))=="proved");
string order_status = symzero(reversed(4));
display("PROOF reversed product", order_status);
assert(order_status=="disproved");

symbolic polynomial = x^5-symexact("2/3")*x;
string derivative_status = symzero(symdiff(polynomial,x)-(5*x^4-symexact("2/3")));
display("PROOF rational derivative", derivative_status);
assert(derivative_status=="proved");
record relation = sympoly("reduce", x^3-1, [x;y], options(rhs=[x*y-1;y^2-x]));
assert(relation.has_value==1);
assert(relation.execution=="completed");
assert(relation.verification=="algebraic_certificate_verified");
string remainder_status = symzero(relation.value);
display("PROOF polynomial remainder", remainder_status);
assert(remainder_status=="proved");
string radical_status = symzero(symexact("sqrt(26)^2-26"));
display("PROOF exact radical", radical_status);
assert(radical_status=="proved");
string analytic_status = symzero(symdiff(sin(x),x)-cos(x));
display("PROOF analytic derivative", analytic_status);
assert(analytic_status=="proved");

% The original pole survives rational cancellation. Record its domain explicitly.
record normalized_fraction = sympoly("normalize", (x^2-1)/(x-1), x);
assert(normalized_fraction.has_value==1 && normalized_fraction.execution=="completed");
assert(symnumeric(normalized_fraction.value,options(x=2))==3);
boolean pole_rejected = false;
try {
    symnumeric(normalized_fraction.value,options(x=1));
} catch (error problem) {
    pole_rejected = true;
}
assert(pole_rejected);
display("GUARD rational", "x != 1");

% A syntactically zero expression containing an approximate atom cannot certify.
string approximate_status = symzero(symexact("0*approx(1)"));
display("PROOF approximate zero", approximate_status);
assert(approximate_status=="unknown");
display("PASS symbolic backend");

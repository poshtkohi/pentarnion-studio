% Work with an ideal in the prime field GF(5).
syms x y real;
symbolic_matrix generators=[x*y-1;y^2+1];
record basis=sympoly("modular_groebner",generators,[x;y],options(prime=5,order="lex"));
assert(basis.verification=="algebraic_certificate_verified" && basis.prime==5);
assert(basis.is_reduced_basis==1);
assert(symzero(basis.value(1)-(x+y))=="proved");
assert(symzero(basis.value(2)-(y^2+1))=="proved");

% The certificate proves x^2+1 is in the original ideal over GF(5).
record normal=sympoly("modular_normal_form",x^2+1,[x;y],options(prime=5,rhs=generators));
assert(normal.member==1 && symzero(normal.value)=="proved");

% Over GF(5), 3 has inverse 2, so the coefficient 2/3 is 4.
record remainder=sympoly("modular_normal_form",2*x/3+7,x,options(prime=5,rhs=x^2));
assert(remainder.member==0);
assert(symzero(remainder.value-(4*x+2))=="proved");

mathdisplay(basis.value);
mathdisplay(remainder.value);

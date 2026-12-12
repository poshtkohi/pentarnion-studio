% A stored complex value promotes both binary64 coordinates.
symbolic tiny=vpa("1e-75*I",150);
complex stored_complex=complex(0.1,-0.2);
symbolic together=tiny+stored_complex;
symbolic imaginary_delta=together-vpa(stored_complex,150);
complex observed=evalf(imaginary_delta);
assert(realpart(observed)==0 && abs(imagpart(observed)/1e-75-1)<1e-14);

% Grouped algebra products remain ordered, with multiprecision coefficients.
algebra H=builtin_algebra("quaternion");
u=symfromcomponents(symexactmatrix("[0;1;0;0]"),H);
v=symfromcomponents(symexactmatrix("[0;0;1;0]"),H);
p=vpa(u,100);
w=p*v;
reverse_order=v*p;
symbolic_matrix coeffs=symcomponents(w);
symbolic_matrix flipped=symcomponents(reverse_order);
record point_coeff=ratapprox(coeffs(4),1);
assert(point_coeff.input_kind=="stored_mpfr");
assert(evalf(coeffs(4))==1 && evalf(flipped(4))==-1);

mathdisplay(imaginary_delta);
mathdisplay(coeffs);

% N^2=0 with the upper-right entry 2+i. phi1(N)=I+N/2.
use_algebra("A_gamma",gamma=1);
symbolic_matrix real_part=symexactmatrix("[0,2;0,0]");
symbolic_matrix imag_part=symexactmatrix("[0,1;0,0]");
record f=symadvanced("complex_matrix_function",real_part,options(function="phi1",imaginary=imag_part,bits=160));
assert(f.outcome=="enclosed" && f.verification=="interval_certified");
assert(f.matrix_order==2 && f.working_precision_bits==160);
assert(evalf(f.value(2,1))<=1 && 1<=evalf(f.value(2,2)));
assert(evalf(f.value(2,3))<=0.5 && 0.5<=evalf(f.value(2,4)));
mathdisplay(f.value);

% J^2=-I, so the diagonal entries of cos(J) equal cosh(1).
symbolic_matrix J=symexactmatrix("[0,-1;1,0]");
record c=symadvanced("complex_matrix_function",J,options(function="cos",bits=96));
assert(c.outcome=="enclosed" && c.function=="cos");
assert(evalf(c.value(1,1))>1.54 && evalf(c.value(1,2))<1.55);
mathdisplay(c.value);

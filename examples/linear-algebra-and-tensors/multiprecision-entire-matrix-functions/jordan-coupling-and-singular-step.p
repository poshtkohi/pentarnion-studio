% Matrix functions act on the operator, preserving its Jordan coupling.
symbolic_matrix A=symexactmatrix("[1,3;0,1]");
record S=mpmatrixfun(A,"sin",90);
record C=mpmatrixfun(A,"cos",90);
record SH=mpmatrixfun(A,"sinh",90);
record CH=mpmatrixfun(A,"cosh",90);
assert(S.outcome=="evaluated" && C.outcome=="evaluated");
assert(SH.outcome=="evaluated" && CH.outcome=="evaluated");
assert(abs(evalf(vpa(S.value(1,2)-3*cos(symexact("1")),125)))<1e-86);
assert(abs(evalf(vpa(C.value(1,2)+3*sin(symexact("1")),125)))<1e-86);
assert(abs(evalf(vpa(SH.value(1,2)-3*cosh(symexact("1")),125)))<1e-86);
assert(abs(evalf(vpa(CH.value(1,2)-3*sinh(symexact("1")),125)))<1e-86);
% phi1(A) = sum A^k/(k+1)! remains defined for a singular generator.
symbolic_matrix N=symexactmatrix("[0,1,0;0,0,2;0,0,0]");
record step=mpmatrixfun(N,"phi1",90);
assert(step.outcome=="evaluated");
assert(abs(evalf(vpa(step.value(1,3)-symexact("1/3"),125)))<1e-86);
mathdisplay(S.value);
mathdisplay(C.value);
mathdisplay(step.value);

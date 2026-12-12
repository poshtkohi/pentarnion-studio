% A and E do not commute. The Fréchet derivative uses every ordered insertion of E.
symbolic_matrix A=symexactmatrix("[0,1;0,0]");
symbolic_matrix E=symexactmatrix("[0,0;1,0]");
record change=mpmatrixfun(A,"frechet_exp",90,E);
assert(change.outcome=="evaluated");
assert(abs(evalf(vpa(change.value(1,1)-symexact("1/2"),120)))<1e-86);
assert(abs(evalf(vpa(change.value(1,2)-symexact("1/6"),120)))<1e-86);
assert(abs(evalf(vpa(change.value(2,1)-1,120)))<1e-86);
assert(abs(evalf(vpa(change.value(2,2)-symexact("1/2"),120)))<1e-86);
mathdisplay(change.value);

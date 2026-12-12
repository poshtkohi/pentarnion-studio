% Mixed derivative of exp(A+tE+sF) at t=s=0 for noncommuting E and F.
symbolic_matrix A=symexactmatrix("[0,1;0,0]");
symbolic_matrix E=symexactmatrix("[0,1;0,0]");
symbolic_matrix F=symexactmatrix("[0,0;1,0]");
record mixed=mpmatrixfun(A,"second_frechet_exp",90,E,F);
record reversed=mpmatrixfun(A,"second_frechet_exp",90,F,E);
assert(mixed.outcome=="evaluated" && reversed.outcome=="evaluated");
assert(abs(evalf(vpa(mixed.value(1,1)-symexact("1/2"),120)))<1e-86);
assert(abs(evalf(vpa(mixed.value(1,2)-symexact("1/3"),120)))<1e-86);
assert(abs(evalf(vpa(mixed.value(2,1),120)))<1e-86);
assert(abs(evalf(vpa(mixed.value(2,2)-symexact("1/2"),120)))<1e-86);
assert(abs(evalf(vpa(reversed.value(1,2)-mixed.value(1,2),120)))<1e-86);
% At large scale the ordered block calculation needs extra squaring work.
symbolic scale=symexact("1267650600228229401496703205376");
symbolic_matrix large=symexactmatrix("[0,1267650600228229401496703205376;0,0]");
record scaled=mpmatrixfun(large,"second_frechet_exp",220,E,F);
assert(scaled.outcome=="evaluated");
assert(abs(evalf(vpa(scaled.value(1,2)/scale-symexact("1/3"),230)))<1e-210);
mathdisplay(mixed.value);

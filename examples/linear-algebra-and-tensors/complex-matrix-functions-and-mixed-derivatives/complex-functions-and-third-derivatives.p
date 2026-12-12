% N^2=0 leaves only two terms of each matrix series.
tensor<gaussian_rational,2,2> N=tensor((0,0,gaussian_rational("I"),0),[2,2],"gaussian_rational");
mpreal tol=mpreal("1e-86",90);
record wave=mpmatrixfun(N,"sin",90);
record phi=mpmatrixfun(N,"phi3",90);
assert(wave.outcome=="evaluated" && phi.outcome=="evaluated");
assert(abs(wave.value_tensor(1,2)-gaussian_rational("I"))<tol);
assert(abs(phi.value_tensor(1,2)-gaussian_rational("I/24"))<tol);
assert(abs(phi.value_tensor(1,1)-rational("1/6"))<tol);

% At zero the mixed third derivative sums the six orderings of E, F, G.
% E and F do not commute. The complex third direction also selects MPC output.
symbolic_matrix A=symexactmatrix("[0,0;0,0]");
symbolic_matrix E=symexactmatrix("[0,1;0,0]");
symbolic_matrix F=symexactmatrix("[0,0;1,0]");
tensor<gaussian_rational,2,2> G=tensor((gaussian_rational("I"),0,0,gaussian_rational("I")),[2,2],"gaussian_rational");
record third=mpmatrixfun(A,"third_frechet_exp",90,E,F,G);
assert(third.derivative_order==3 && third.outcome=="evaluated");
assert(abs(third.value_tensor(1,1)-gaussian_rational("I/2"))<tol);
assert(abs(third.value_tensor(2,2)-gaussian_rational("I/2"))<tol);
assert(abs(third.value_tensor(1,2))<tol && abs(third.value_tensor(2,1))<tol);
mathdisplay(third.value);

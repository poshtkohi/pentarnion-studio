% N^2=0 and the two complex block formulas terminate exactly.
tensor<gaussian_rational,2,2> N=tensor((0,0,gaussian_rational("I"),0),[2,2],"gaussian_rational");
symbolic_matrix E=symexactmatrix("[0,0;1,0]");
record expN=mpexpm(N,90);
record derivative=mpmatrixfun(N,"frechet_exp",90,E);
assert(expN.outcome=="evaluated" && derivative.outcome=="evaluated");
mpreal tol=mpreal("1e-86",90);
assert(abs(expN.value_tensor(1,2)-gaussian_rational("I"))<tol);
assert(abs(derivative.value_tensor(1,1)-gaussian_rational("I/2"))<tol);
assert(abs(derivative.value_tensor(1,2)+rational("1/6"))<tol);
assert(abs(derivative.value_tensor(2,1)-1)<tol);
mathdisplay(derivative.value);

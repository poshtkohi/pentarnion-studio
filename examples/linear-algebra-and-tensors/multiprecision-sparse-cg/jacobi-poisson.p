% Twenty-four interior points of the one-dimensional Dirichlet Poisson equation.
matrix row_indices=[1:24,1:23,2:24];
matrix column_indices=[1:24,2:24,1:23];
matrix coefficients=[2*ones(1,24),-ones(1,46)];
tensor<rational,24> rhs=tensor(rational("1"),[24]);
record solved=mpsparsecg(row_indices,column_indices,coefficients,rhs,85,options(rtol=rational("1e-65")));
assert(solved.converged==1 && solved.nonzeros==70);
symbolic_matrix profile=solved.value;
assert(abs(evalf(profile(1,1))-12)<1e-12);
assert(abs(evalf(profile(12,1))-78)<1e-12);
assert(evalf(solved.relative_residual_inf)<1e-65);
mathdisplay(solved.input_residual_inf);
mathdisplay(profile);

% A 45-digit SPD contrast collapses in binary64.
symbolic_matrix near=symexactmatrix("[1+1e-45,1,1,1+1e-45]");
symbolic_matrix contrast=symexactmatrix("[1e-45;-1e-45]");
record resolved=mpsparsecg([1,1,2,2],[1,2,1,2],near,contrast,100,options(rtol=rational("1e-35")));
assert(resolved.converged==1);
mathdisplay(resolved.value);

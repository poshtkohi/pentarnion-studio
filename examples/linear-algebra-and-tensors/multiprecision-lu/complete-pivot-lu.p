matrix a=[0,2,1;1,0,3;9,3,20];
record factors=mplu(a,85);
assert(factors.factors_valid==1 && factors.estimated_numerical_rank==3);
assert(factors.row_permutation(1,1)==3 && factors.column_permutation(1,1)==3);
matrix rows=factors.row_permutation;
matrix columns=factors.column_permutation;
matrix reconstructed=evalf(factors.l)*evalf(factors.u);
assert(norm(reconstructed-a(rows,columns),"fro")<1e-12);
assert(evalf(factors.input_residual_inf)<1e-80);
mathdisplay(factors.l);
mathdisplay(factors.u);

% The singular factors still reconstruct the input. A separate tiny contrast
% shows why the numerical rank estimate depends on the selected precision.
record singular=mplu(symexact([1,2;2,4]),80);
assert(singular.factors_valid==1 && singular.nonzero_elimination_pivots==1);
assert(singular.outcome=="singular_at_working_precision");
symbolic_matrix near=symexactmatrix("[1,1;1,1+1e-42]");
record coarse=mplu(near,30);
record refined=mplu(near,85);
assert(coarse.estimated_numerical_rank==1 && refined.estimated_numerical_rank==2);
assert(evalf(coarse.working_residual_inf)==0 && evalf(coarse.input_residual_inf)>0);
mathdisplay(coarse.input_residual_inf);

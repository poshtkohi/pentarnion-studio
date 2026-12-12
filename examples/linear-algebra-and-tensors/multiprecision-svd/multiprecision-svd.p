% Keep the three rows exact before requesting two different MPFR precisions.
symbolic_matrix a=symexactmatrix("[1,1;1,1+1e-45;1,1-2e-45]");
record coarse=mpsvd(a,30);
record refined=mpsvd(a,100);
assert(coarse.estimated_numerical_rank==1);
assert(refined.estimated_numerical_rank==2);
assert(refined.outcome=="factorized");
assert(refined.evidence=="numerical_residual_checked");
assert(abs(evalf(refined.relative_residual_inf))<1e-96);
assert(abs(evalf(refined.u_orthogonality_defect_inf))<1e-96);
assert(abs(evalf(refined.v_orthogonality_defect_inf))<1e-96);
assert(evalf(coarse.reciprocal_condition_estimate)==0);
assert(evalf(refined.reciprocal_condition_estimate)>0);
mathdisplay(refined.reciprocal_condition_estimate);
display(refined.text);
mathdisplay(refined.singular_values);
mathdisplay(refined.u);
mathdisplay(refined.v);

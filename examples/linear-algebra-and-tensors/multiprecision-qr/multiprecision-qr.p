% Keep the perturbation as exact decimal source before requesting QR.
symbolic_matrix a=symexact([1,1;1,1+1e-45;1,1-2e-45]);
record coarse=mpqr(a,30);
record refined=mpqr(a,100);
assert(coarse.outcome=="numerically_rank_deficient");
assert(coarse.estimated_numerical_rank==1);
assert(refined.outcome=="factorized");
assert(refined.estimated_numerical_rank==2);
assert(refined.permutation(1,1)==1);
assert(refined.permutation(1,2)==2);
assert(abs(evalf(refined.relative_residual_inf))<1e-96);
assert(abs(evalf(refined.orthogonality_defect_inf))<1e-96);
symbolic_matrix product=refined.q*refined.r;
assert(abs(evalf(vpa(product(2,2)-a(2,2),110)))<1e-96);
assert(abs(evalf(vpa(product(3,2)-a(3,2),110)))<1e-96);
display(refined.text);
mathdisplay(refined.q);
mathdisplay(refined.r);
mathdisplay(refined.numerical_rank_threshold);

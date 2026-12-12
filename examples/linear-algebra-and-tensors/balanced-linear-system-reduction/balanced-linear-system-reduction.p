% Compare a balanced order-one reduction with the original real LTI model.
matrix A=[-1,-4;0,-5];
matrix B=[1,1;0,1];
matrix C=[1,-1;0,1];
record reduced=balanced_truncation(A,B,C,1);
assert(reduced.verification=="numerical_residual_checked");
assert(reduced.reduced_spectral_abscissa<0);
assert(abs(reduced.hankel_values(1)-0.5)<1e-12);
assert(abs(reduced.hankel_values(2)-0.1)<1e-12);
assert(abs(reduced.error_bound_estimate-0.2)<1e-12);
matrix dc_original=-C*linsolve(A,B);
matrix dc_reduced=-reduced.C*linsolve(reduced.A,reduced.B);
assert(abs(norm(dc_original-dc_reduced,"fro")-0.2)<1e-12);
display("Hankel singular values: ",reduced.hankel_values);
display("Classical tail estimate: ",reduced.error_bound_estimate);

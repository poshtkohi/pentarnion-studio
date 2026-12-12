% Columns of B contain nonzero residuals orthogonal to A.
tensor<mpcomplex,3> A=tensor((mpcomplex("1+I",110),mpcomplex("2-I",110),mpcomplex("I",110)),[3],"mpcomplex");
tensor<mpcomplex,3,2> B=tensor((mpcomplex("5+2*I",110),mpcomplex("2-3*I",110),mpcomplex("1+2*I",110),
    mpcomplex("3+7*I",110),mpcomplex("5-I",110),mpcomplex("-1+3*I",110)),[3,2],"mpcomplex");
record fit=mplstsq(A,B,110);
assert(fit.outcome=="least_squares_solved" && fit.has_tensor_outputs==1);
assert(fit.estimated_numerical_rank==1 && fit.embedded_real_numerical_rank==2);
assert(fit.diagnostic_norm=="real_block_infinity_norm");
mpreal tol=mpreal("1e-100",110);
assert(abs(fit.value_tensor(1,1)-mpcomplex("2-I",110))<tol);
assert(abs(fit.value_tensor(1,2)-mpcomplex("3+I",110))<tol);
assert(abs(mpreal(fit.fit_residual_inf,110)-3)<tol);
assert(mpreal(fit.relative_stationarity_inf,110)<tol);
mathdisplay(fit.value);

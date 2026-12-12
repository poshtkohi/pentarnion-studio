% One rank-two rational tensor and two inconsistent right-hand sides.
tensor<rational,3,2> A=tensor((rational(1,1),rational(1,1),rational(1,1),
    rational(3,1),rational(0,1),rational(-3,1)),[3,2],"rational");
symbolic_matrix B=symexactmatrix("[6,-3;0,9;0,9]");
record fit=mplstsq(A,B,90);
assert(fit.outcome=="least_squares_solved" && fit.has_tensor_outputs==1);
assert(fit.estimated_numerical_rank==2 && fit.permutation(1)==2);
mpreal tolerance=mpreal("1e-82",90);
assert(abs(fit.value_tensor(1,1)-2)<tolerance && abs(fit.value_tensor(2,1)-1)<tolerance);
assert(abs(fit.value_tensor(1,2)-5)<tolerance && abs(fit.value_tensor(2,2)+2)<tolerance);
assert(abs(mpreal(fit.fit_residual_inf,90)-4)<tolerance);
assert(mpreal(fit.relative_stationarity_inf,90)<tolerance);
mathdisplay(fit.value);

% The source perturbation survives exact input transport at both precisions.
symbolic_matrix near=symexactmatrix("[1,1;1,1+1e-45;1,1-2e-45]");
symbolic_matrix data=symexactmatrix("[3;3+2e-45;3-4e-45]");
record coarse=mplstsq(near,data,30);
record fine=mplstsq(near,data,110);
assert(coarse.outcome=="numerically_rank_deficient" && coarse.has_value==0);
assert(fine.outcome=="least_squares_solved" && fine.has_value==1);
symbolic_matrix fit_values=fine.value;
mpreal nearTolerance=mpreal("1e-59",110);
assert(abs(mpreal(fit_values(1,1),110)-1)<nearTolerance);
assert(abs(mpreal(fit_values(2,1),110)-2)<nearTolerance);

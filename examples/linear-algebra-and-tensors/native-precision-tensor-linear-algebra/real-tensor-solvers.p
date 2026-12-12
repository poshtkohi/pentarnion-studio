% Solve two nearly dependent equations with two right hand sides.
rational one=rational(1,1);
rational small=rational("1e-70");
tensor<rational,2,2> A=tensor((one,one,one,one+small),[2,2],"rational");
tensor<rational,2,2> B=tensor((rational(3,1),3+2*small,rational(4,1),4+small),[2,2],"rational");
record low=mplinsolve(A,B,45);
assert(low.has_tensor_outputs==0 && low.estimated_numerical_rank==1);
record solved=mplinsolve(A,B,155);
assert(solved.outcome=="solved" && solved.has_tensor_outputs==1);
mpreal threshold=mpreal("1e-78",155);
assert(abs(solved.value_tensor(1,1)-1)<threshold);
assert(abs(solved.value_tensor(2,1)-2)<threshold);
assert(abs(solved.value_tensor(1,2)-3)<threshold);
assert(abs(solved.value_tensor(2,2)-1)<threshold);
assert(abs(solved.value_tensor(1,1)-mpreal(solved.value(1,1),155))<threshold);

% Use the tensor from one native solver directly in another.
tensor<mpreal,2,2> D=tensor((mpreal("4",155),mpreal("0",155),mpreal("0",155),mpreal("2",155)),[2,2],"mpreal");
record qr_report=mpqr(D,155);
assert(qr_report.has_tensor_outputs==1 && qr_report.permutation(1)==1);
assert(abs(qr_report.q_tensor(1,1)*qr_report.r_tensor(1,1)-4)<threshold);
record svd_report=mpsvd(D,155);
assert(svd_report.has_tensor_outputs==1 && abs(svd_report.singular_values_tensor(2,1)-2)<threshold);
record eigen_report=mpeigsym(D,155);
assert(eigen_report.has_tensor_outputs==1 && abs(eigen_report.values_tensor(1,1)-2)<threshold);
record exponent=mpexpm(D,155);
assert(exponent.has_tensor_outputs==1);
assert(abs(exponent.value_tensor(2,2)-exp(mpreal("2",155)))<threshold);
record chained=mplinsolve(D,eigen_report.vectors_tensor,155);
assert(chained.outcome=="solved" && chained.has_tensor_outputs==1);
mathdisplay(solved.value);

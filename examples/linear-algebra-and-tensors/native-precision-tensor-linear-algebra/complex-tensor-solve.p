% The real and imaginary parts go into the native solve at working precision.
mpcomplex z=mpcomplex("0",175);
mpcomplex a=mpcomplex("1+I",175);
mpcomplex b=mpcomplex("1-I",175);
tensor<mpcomplex,2,2> A=tensor((a,z,mpcomplex("2",175),b),[2,2],"mpcomplex");
tensor<mpcomplex,2> rhs=tensor((mpcomplex("1+I+4e-90*I",175),mpcomplex("2e-90+2e-90*I",175)),[2],"mpcomplex");
record solved=mplinsolve(A,rhs,175);
assert(solved.has_tensor_outputs==1 && solved.outcome=="solved");
assert(abs(solved.value_tensor(1,1)-1)<mpreal("1e-155",175));
assert(abs(solved.value_tensor(2,1)-mpcomplex("2e-90*I",175))<mpreal("1e-160",175));
assert(realpart(solved.value_tensor(2,1))==0);
assert(imagpart(solved.value_tensor(2,1))>0);
mathdisplay(solved.value);

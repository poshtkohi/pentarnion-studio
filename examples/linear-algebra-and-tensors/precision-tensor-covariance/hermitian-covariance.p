% Both coordinates retain their multiprecision representation.
tensor<mpcomplex,2,2> response=tensor((mpcomplex("1+I",90),mpcomplex("3-I",90),mpcomplex("2",90),mpcomplex("4+2*I",90)),[2,2],"mpcomplex");
tensor<mpcomplex,2,2> hermitian_cov=tensor_covariance(response,"population");
assert(realpart(hermitian_cov(1,1))==2 && imagpart(hermitian_cov(1,1))==0);
assert(realpart(hermitian_cov(2,2))==2 && imagpart(hermitian_cov(2,2))==0);
assert(realpart(hermitian_cov(1,2))==0 && imagpart(hermitian_cov(1,2))==2);
assert(realpart(hermitian_cov(2,1))==0 && imagpart(hermitian_cov(2,1))==-2);
mathdisplay(hermitian_cov(1,2));

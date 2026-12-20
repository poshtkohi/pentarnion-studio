% Transform every axis of a matrix. The first Fourier bin is its sum.
matrix A=[1,2;3,4];
record F=fft2(A);
assert(abs(F.real(1,1)-10)<1e-12);
record recovered=ifft2(F);
assert(norm(recovered.real-A,"fro")<1e-12);
assert(norm(recovered.imag,"fro")<1e-12);

% This real tensor has three spatial axes. Multidimensional Fourier
% coefficients have separate real and imaginary parts of the same rank.
tensor<2,2,2> T=tensor([1,2,3,4,5,6,7,8],[2,2,2]);
record S=fftn(T);
assert(abs(S.real(1,1,1)-36)<1e-12);
record B=ifftn(S);
assert(abs(B.real(2,2,2)-8)<1e-12);
assert(abs(B.imag(2,2,2))<1e-12);
display("Matrix transform DC",F.real(1,1),"Tensor transform DC",S.real(1,1,1));

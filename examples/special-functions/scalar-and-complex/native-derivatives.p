use_algebra("A_gamma",gamma=1);
clc;
clear;

% The native callback evaluates the same special function as an ordinary call.
native function real gamma_scalar(real x) {
    return gamma(x);
}
real value=gamma_scalar(3.0);
matrix J=jacobian(gamma_scalar,3.0);
assert(abs(value-2)<1e-12);
assert(abs(J(1,1)-2*digamma(3))<1e-10);
display("Native scalar Gamma derivative:",J);

% Test a direction transverse to a Pentarnion's original complex slice.
native function pentarnion gamma_pentarnion(pentarnion p) {
    return gamma(p);
}
pentarnion p=2+0.25*i;
pentarnion gv=gamma_pentarnion(p);
matrix Jp=jacobian(gamma_pentarnion,p);
complex g=gamma(complex(2,0.25));
assert(norm2(gv-gamma(p))<1e-20);
% Increasing the j coefficient rotates the pure direction to first order.
% The output j coefficient derivative is Im(Gamma(z))/0.25.
assert(abs(Jp(3,3)-imagpart(g)/0.25)<1e-9);
display("Native Pentarnion Gamma Jacobian:",Jp);

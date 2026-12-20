clc;
clear;

% Tabulated values on the real line.
real pi_value=acos(-1);
assert(abs(gamma(5)-24)<1e-12);
assert(abs(gamma(0.5)-sqrt(pi_value))<1e-12);
assert(abs(loggamma(5)-log(24))<1e-12);
assert(abs(zeta(2)-pi_value*pi_value/6)<1e-12);
assert(abs(hurwitzzeta(1,2)-zeta(2))<1e-12);
assert(abs(besselj(0,0)-1)<1e-12);
assert(abs(airybi(0)-sqrt(3)*airyai(0))<1e-12);
assert(abs(hypergeometric2f1(1,1,2,0.5)-2*log(2))<1e-12);
assert(abs(dilog(0))<1e-12);

% The normalized lower and upper incomplete gamma functions sum to one.
assert(abs(gammainc(2,1)+gammaincc(2,1)-1)<1e-12);
assert(abs(beta(2,3)-1/12)<1e-12);
assert(abs(betainc(2,2,0.5)-0.5)<1e-12);

% Entrywise array evaluation retains shape.
matrix values=gamma([1,2,3,4]);
assert(norm(values-[1,1,2,6])<1e-12);
display("Gamma on consecutive positive integers:",values);

% Analytic Gamma recurrence on a complex input, off all poles.
complex z=complex(2,0.25);
assert(abs(gamma(z+1)-z*gamma(z))<1e-10);
display("Gamma at a complex argument:",gamma(z));

use_algebra("A_gamma",gamma=1);
clc;
clear;

% Use the same complex argument and pure direction in four algebras.
complex z=complex(2,0.25);
complex g=gamma(z);

pentarnion p=2+0.25*i;
pentarnion expected=realpart(g)+imagpart(g)*i;
assert(norm2(gamma(p)-expected)<1e-20);
assert(norm2(gamma(p+1)-p*gamma(p))<1e-20);
display("Pentarnion Gamma:",gamma(p));

algebra H=builtin_algebra("quaternion");
element<H> q=2+0.25*H.i;
assert(algebra_norm(gamma(q)-(realpart(g)+imagpart(g)*H.i))<1e-10);
assert(algebra_norm(gamma(q+1)-q*gamma(q))<1e-10);

algebra O=builtin_algebra("octonion");
element<O> o=2+0.25*O.e3;
assert(algebra_norm(gamma(o)-(realpart(g)+imagpart(g)*O.e3))<1e-10);
assert(algebra_norm(gamma(o+1)-o*gamma(o))<1e-10);

algebra S=builtin_algebra("sedenion");
element<S> s=2+0.25*S.e10;
assert(algebra_norm(gamma(s)-(realpart(g)+imagpart(g)*S.e10))<1e-10);
assert(algebra_norm(gamma(s+1)-s*gamma(s))<1e-10);
display("Quaternion, octonion and sedenion Gamma:",gamma(q),gamma(o),gamma(s));

% Polynomial evaluations use the declared multiplication law.
assert(algebra_norm(legendre(2,o)-(3*(o*o)-1)/2)<1e-10);

% Real, complex, Pentarnion and quaternion elementary functions.
use_algebra("A_gamma", gamma=1);
clear;
real pi = acos(-1);
assert(abs(sec(pi/3)-2)<1e-12);
assert(abs(sech(2)*cosh(2)-1)<1e-12);
assert(cbrt(-8)==-2);
assert(abs(ln(2)-log(2))<1e-12);

complex z = complex(-4,0);
complex square_root = sqrt(z);
assert(abs(square_root-complex(0,2))<1e-12);
complex w = complex(0.2,0.3);
assert(abs(atan(tan(w))-w)<1e-12);
assert(abs(asinh(sinh(w))-w)<1e-12);
assert(abs(erf(w)+erfc(w)-complex(1,0))<1e-12);

pentarnion p = 0.2+0.1*i-0.2*j+0.1*ell;
pentarnion error_p = atanh(tanh(p))-p;
assert(norm2(error_p)<1e-24);

algebra H = builtin_algebra("quaternion");
element<H> q = 0.2+0.1*H.i-0.2*H.j+0.1*H.k;
element<H> error_q = atan(tan(q))-q;
assert(algebra_norm(error_q)<1e-12);

display("Real sec(pi/3):",sec(pi/3));
display("Complex sqrt(-4):",square_root);
display("Pentarnion tanh(p):",tanh(p));
display("Quaternion tan(q):",tan(q));


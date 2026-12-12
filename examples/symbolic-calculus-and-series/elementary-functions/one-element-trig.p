% Compare elementary functions in four algebras.
% The complex scalar, Hamilton quaternion, octonion and Pentarnion below share the same real part and pure-part length. Each algebra retains its own pure direction.

use_algebra("A_gamma", gamma=1);
real a = 0.2;
real b = -0.3;
real c = 0.4;
real radius = hypot(b,c);
complex z = complex(a,radius);

algebra H = builtin_algebra("quaternion");
algebra O = builtin_algebra("octonion");
element<H> q = a+b*H.i+c*H.k;
element<O> o = a+b*O.e2+c*O.e7;
pentarnion p = a+b*i+c*ell;

% Compare the scalar and pure parts against the same complex sine.
complex sine_z = sin(z);
real s = realpart(sine_z);
real weight = imagpart(sine_z)/radius;
element<H> sine_q = sin(q);
element<O> sine_o = sin(o);
pentarnion sine_p = sin(p);
assert(algebra_norm(sine_q-(s+weight*(b*H.i+c*H.k)))<1e-12);
assert(algebra_norm(sine_o-(s+weight*(b*O.e2+c*O.e7)))<1e-12);
assert(norm2(sine_p-(s+weight*(b*i+c*ell)))<1e-24);

display("Complex sine",sine_z);
display("Hamilton quaternion sine",sine_q);
display("Octonion sine",sine_o);
display("Pentarnion sine",sine_p);

% The inverse functions use the principal complex branch in the input slice. A real input that needs a nonreal direction, such as acos of the real octonion 2, raises a domain error. Reciprocal functions raise errors at their poles.
% The input lies inside the principal inverse branches used here.
assert(abs(atan(tan(z))-z)<1e-12);
assert(algebra_norm(atan(tan(q))-q)<1e-12);
assert(algebra_norm(atan(tan(o))-o)<1e-12);
assert(norm2(atan(tan(p))-p)<1e-24);
assert(algebra_norm(asinh(sinh(o))-o)<1e-12);
assert(algebra_norm(sech(o)*cosh(o)-1)<1e-12);

complex exp_z = exp(z);
element<O> exp_o = exp(o);
element<O> expected_exp = realpart(exp_z)+(imagpart(exp_z)/radius)*(b*O.e2+c*O.e7);
assert(algebra_norm(exp_o-expected_exp)<1e-12);
display("Octonion tanh",tanh(o));
display("Octonion exponential",exp_o);
display("All slice checks passed.");

% Declare formal variables using the algebra type.
use_algebra("A_gamma", gamma=1);
pentarnion p;
real tau;
flow = symode(i*(p*p)-(p*p)*i, symcomponents(p), tau);
flow

algebra H = builtin_algebra("quaternion");
element<H> q;
q
algebra O = builtin_algebra("octonion");
element<O> o;
symcomponents(o)

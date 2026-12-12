use_algebra("A_gamma",gamma=1);
syms t s x y z w real;
pentarnion p = s+x*i+y*j+z*k+w*ell;
square = symcomponents(p*p);
expected_square = [s^2-x^2-y^2-z^2-w^2;2*s*x;2*s*y;2*s*z;2*s*w];
for (n = 1:5) {
    assert(symzero(square(n)-expected_square(n))=="proved");
}

F = i*(p*p)-(p*p)*i;
f = symcomponents(F);
f
expected = [0;0;-2*sqrt(2)*s*(z+w);2*sqrt(2)*s*(y-w);2*sqrt(2)*s*(y-z)];
for (n = 1:5) {
    assert(symzero(f(n)-expected(n))=="proved");
}
model = symode(F,[s;x;y;z;w],t);
model
mathdisplay(symjacobian(model));

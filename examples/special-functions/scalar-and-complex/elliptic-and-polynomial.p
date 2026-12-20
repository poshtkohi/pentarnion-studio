clc;
clear;

% Complete elliptic integrals use parameter m; m=0 gives pi/2.
real half_pi=acos(-1)/2;
assert(abs(ellipk(0)-half_pi)<1e-12);
assert(abs(ellipe(0)-half_pi)<1e-12);
% Incomplete integrals reduce to their radian amplitude at m=0.
assert(abs(ellipf(0,0.5)-0.5)<1e-12);
assert(abs(ellipeinc(0,0.5)-0.5)<1e-12);

% Verify both Jacobi relations on the scalar parameter convention.
real u=0.5;
real m=0.3;
real sn=jacobisn(u,m);
real cn=jacobicn(u,m);
real dn=jacobidn(u,m);
assert(abs(sn*sn+cn*cn-1)<1e-12);
assert(abs(dn*dn+m*sn*sn-1)<1e-12);
display("Jacobi sn, cn, dn:",sn,cn,dn);

% Low-degree polynomial values are independent checks of normalization.
assert(abs(legendre(2,0.5)+0.125)<1e-12);
assert(abs(chebyshevt(3,0.5)+1)<1e-12);
assert(abs(chebyshevu(2,0.5))<1e-12);
assert(abs(hermite(2,0.5)+1)<1e-12);
assert(abs(laguerre(2,0.5)-0.125)<1e-12);
display("P2, T3, U2, H2, L2 at x=1/2:",
    legendre(2,0.5),chebyshevt(3,0.5),chebyshevu(2,0.5),hermite(2,0.5),laguerre(2,0.5));

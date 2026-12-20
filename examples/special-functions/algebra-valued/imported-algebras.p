clc;
clear;

% For a dual number 3+t*eps, eps*eps=0, Gamma acts using Gamma'(3).
algebra D=import_algebra("dual-numbers.json");
element<D> dual=3+0.25*D.eps;
element<D> expected_dual=2+0.5*digamma(3)*D.eps;
assert(algebra_norm(gamma(dual)-expected_dual)<1e-10);
display("Gamma on the imported dual number:",gamma(dual));

% Three independent real idempotents. The unit has three coordinates.
% The element has three distinct spectral arguments, so a complex slice
% formula alone is insufficient for this test.
algebra A=import_algebra("three-real-factors.json");
element<A> diagonal=2*A.e1+3*A.e2+4*A.e3;
element<A> expected_diagonal=A.e1+2*A.e2+6*A.e3;
assert(algebra_norm(gamma(diagonal)-expected_diagonal)<1e-9);
display("Gamma on three real factors:",gamma(diagonal));

% A Clifford generator satisfying e1*e1=1 gives two real spectral values.
algebra Cl=builtin_algebra("clifford",options(p=2,q=1));
element<Cl> split_value=1.5+0.25*Cl.e1;
real y_plus=gamma(1.75);
real y_minus=gamma(1.25);
element<Cl> expected_split=(y_plus+y_minus)/2+(y_plus-y_minus)/2*Cl.e1;
assert(algebra_norm(gamma(split_value)-expected_split)<1e-10);
display("Gamma on a Clifford split direction:",gamma(split_value));

% The central dual unit carries the derivative in any quaternion direction.
% Here the dual perturbation is transverse to the i slice.
algebra DQ=builtin_algebra("dual_quaternion");
element<DQ> dq=2+0.25*DQ.i+0.5*DQ.eps_j;
complex g=gamma(complex(2,0.25));
element<DQ> expected_dq=realpart(g)+imagpart(g)*DQ.i+2*imagpart(g)*DQ.eps_j;
assert(algebra_norm(gamma(dq)-expected_dq)<1e-10);
display("Gamma on a dual quaternion with a transverse dual part:",gamma(dq));

% The multiplication operator of eps^3=0 is defective of degree three.
% Polynomial recurrence needs neither a diagonalizable eigenbasis nor
% analytic continuation. P2(eps)=(3*eps2-1)/2, L2(eps)=1-2*eps+eps2/2.
algebra N=import_algebra("truncated-polynomials.json");
element<N> nilpotent=N.eps;
element<N> expected_legendre=(3*N.eps2-1)/2;
element<N> expected_laguerre=1-2*N.eps+N.eps2/2;
assert(algebra_norm(legendre(2,nilpotent)-expected_legendre)<1e-12);
assert(algebra_norm(laguerre(2,nilpotent)-expected_laguerre)<1e-12);
display("Defective monogenic polynomial evaluation:",legendre(2,nilpotent),laguerre(2,nilpotent));

% A rational, unital quadratic algebra whose multiplication is nonassociative:
% i*i=j*j=-1, i*j=i, j*i=-i, so (i*j)*j-i*(j*j)=2*i.
% For one element a+x*i+y*j, the pure part squares to -(x*x+y*y).
% Exact quadratic closure proves power associativity for that one-element
% calculus, even though multiplication of independently chosen elements
% cannot be freely regrouped.
algebra Q=import_algebra("quadratic-nonassociative.json");
record structure=algebra_info(Q);
assert(!structure.properties.associative.value);
assert(structure.properties.power_associative.value);
assert(algebra_norm(associator(Q.i,Q.j,Q.j)-2*Q.i)<1e-12);
element<Q> q=1.7+0.2*Q.i+0.3*Q.j;
assert(algebra_norm(gamma(q+1)-q*gamma(q))<1e-10);
display("Imported nonassociative quadratic Gamma:",gamma(q));

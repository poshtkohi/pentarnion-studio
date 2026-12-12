% Exact cubic field a^3-a-1=0, with its real root between 1 and 3/2.
use_algebra("A_gamma",gamma=1);
syms a real;
symbolic_matrix f=symexact([-1;-1;0;1]);
algebra H=builtin_algebra("quaternion");
symbolic_matrix T=[1,a,0,0;0,1,0,0;0,0,1,0;0,0,0,1];
record changed=symstructure("algebraic_basis_change",H,T,options(generator=a,modulus=f,lower="1",upper="3/2"));
assert(changed.field_degree==3 && changed.products_verified==16);
assert(changed.verification=="exact_residual_verified");
assert(symzero(changed.value(6,1)+a^2+1)=="proved");
assert(symzero(changed.value(6,2)-2*a)=="proved");
assert(symzero(changed.inverse_basis(1,2)+a)=="proved");
assert(symzero(changed.metric(2,2)-1-a^2)=="proved");
assert(symzero(changed.conjugation(1,2)-2*a)=="proved");
mathdisplay(changed.metric);

% An explicit algebra with basis (1,e,g), e^2=g, e*g=a*e and g*e=0.
% Each row of products contains the exact coordinates of one ordered product.
symbolic_matrix products=[1,0,0;0,1,0;0,0,1;0,1,0;0,0,1;0,a^3-1,0;0,0,1;0,0,0;0,0,0];
symbolic_matrix u=symexact([1;0;0]);
symbolic_matrix e=symexact([0;1;0]);
symbolic_matrix g=symexact([0;0;1]);
record ee=sympoly("algebraic_table",products,a,options(modulus=f,unit=u,left=e,right=e));
record e_ee=sympoly("algebraic_table",ee.value,a,options(modulus=f,left=e,right=ee.product));
record ee_e=sympoly("algebraic_table",ee.value,a,options(modulus=f,left=ee.product,right=e));
assert(symzero(ee.product(3,1)-g(3,1))=="proved");
assert(symzero(e_ee.product(2,1)-a)=="proved");
assert(symzero(ee_e.product(2,1))=="proved");
display("e*(e*e)");
mathdisplay(e_ee.product);
display("(e*e)*e");
mathdisplay(ee_e.product);

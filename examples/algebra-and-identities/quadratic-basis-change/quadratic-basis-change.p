% Change the quaternion basis to (1, sqrt(2)+i, j, k).
use_algebra("A_gamma",gamma=1);
algebra H=builtin_algebra("quaternion");
syms a real;
symbolic_matrix T=[1,a,0,0;0,1,0,0;0,0,1,0;0,0,0,1];
record changed=symstructure("quadratic_basis_change",H,T,options(radicand=2,embedding="positive_real",generator=a));
assert(changed.has_value==1);
assert(changed.invertible==1);
assert(changed.products_verified==16);
assert(changed.verification=="exact_residual_verified");

% The square of the second new basis vector is -3 + 2 sqrt(2) times that vector.
assert(symzero(changed.value(6,1)+3)=="proved");
assert(symzero(changed.value(6,2)-symexact("2*sqrt(2)"))=="proved");
assert(symzero(changed.inverse_basis(1,2)+symexact("sqrt(2)"))=="proved");
assert(symzero(changed.metric(2,2)-3)=="proved");
assert(symzero(changed.unit(1,1)-1)=="proved");
display("Verified products",changed.products_verified);
mathdisplay(changed.metric);

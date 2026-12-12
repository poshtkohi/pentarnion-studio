% Primitive columns spanning the rational kernel can miss integer groups.
symbolic_matrix D=symexactmatrix("[2/3,1/3,1/3]");
record ordinary=symadvanced("dimensionless_groups",D);
record lattice=symadvanced("dimensionless_groups",D,options(lattice=1));
assert(lattice.basis_scope=="saturated_integer_nullspace" && lattice.groups==2);
symbolic_matrix B=lattice.value;
assert(symzero(2*B(1,1)+B(2,1)+B(3,1))=="proved");
assert(symzero(2*B(1,2)+B(2,2)+B(3,2))=="proved");
% For this normalized dimension row, a saturated basis has a unit minor.
assert(abs(evalf(B(1,1)*B(2,2)-B(1,2)*B(2,1)))==1);
symbolic_matrix Q=ordinary.value;
assert(abs(evalf(Q(1,1)*Q(2,2)-Q(1,2)*Q(2,1)))==2);
mathdisplay(B);

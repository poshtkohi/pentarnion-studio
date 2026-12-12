% Contract a pair of differently ordered tensors in the field a^17=2.
syms a real;
symbolic_matrix modulus=symexactmatrix("[-2;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;1]");
symbolic_matrix left=[1*a^16+3; 2*a^16+3; 1*a^16+4; 2*a^16+4; 1*a^16+5; 2*a^16+5; 1*a^16+5; 2*a^16+5; 1*a^16+6; 2*a^16+6; 1*a^16+7; 2*a^16+7];
symbolic_matrix right=[1+3*a; 1+5*a; 1+7*a; 2+3*a; 2+5*a; 2+7*a; 1+4*a; 1+6*a; 1+8*a; 2+4*a; 2+6*a; 2+8*a];
record pair=sympoly("algebraic_tensor",left,a,options(modulus=modulus,
    shape=[2;3;2],mode="contract",axes=[3;2],right=right,right_shape=[3;2;2],right_axes=[3;1]));
assert(pair.execution=="completed" && pair.field_degree==17 && pair.group_size==6);
assert(symzero(pair.tensor_shape(1,1)-2)=="proved" && symzero(pair.tensor_shape(2,1)-2)=="proved");
assert(symzero(pair.coefficients(2,1)-162)=="proved" && symzero(pair.coefficients(2,17)-12)=="proved");
symbolic_matrix residual=pair.value-[96+176*a+6*a^16; 162+176*a+12*a^16; 126+176*a+12*a^16; 192+176*a+24*a^16];
record identity=sympoly("algebraic_field",residual,a,options(modulus=modulus));
assert(symzero(identity.value(3,1))=="proved" && symzero(identity.value(4,17))=="proved");
mathdisplay(pair.value);

% Variance is computed in the real cubic field, with no approximation to its root.
record spread=sympoly("algebraic_tensor",[a;1;a^2;2*a^2],a,
    options(modulus=symexactmatrix("[-2;0;0;1]"),lower="1",upper="3/2",
            shape=[2;2],mode="variance",axes=1));
assert(spread.execution=="completed" && spread.generator_embedding=="isolated_real");
assert(symzero(spread.coefficients(1,2)+1/2)=="proved" && symzero(spread.coefficients(2,2)-1/2)=="proved");
mathdisplay(spread.value);

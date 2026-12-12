% Join Q(sqrt(2)) and Q(sqrt(3)) using positive isolated roots.
syms a b theta real;
symbolic_matrix f=symexact([-2;0;1]);
symbolic_matrix g=symexact([-3;0;1]);
record right=options(generator=b,modulus=g,lower="3/2",upper="2");
record joined=sympoly("algebraic_compositum",[a+b;a*b;1/(a+b);a^2-b^2],a,
    options(modulus=f,lower="1",upper="3/2",target=right));
assert(joined.execution=="completed" && joined.root_kind=="isolated_real");
assert(joined.field_degree==4 && joined.primitive_multiplier==1);
assert(symzero(joined.modulus(1)-1)=="proved");
assert(symzero(joined.modulus(3)+10)=="proved");
assert(symzero(joined.source_image(1,4)-1/2)=="proved");
assert(symzero(joined.target_image(1,4)+1/2)=="proved");
assert(symzero(joined.value(1,2)-1)=="proved");
assert(symzero(joined.value(2,3)-1/2)=="proved");
assert(symzero(joined.value(3,2)-10)=="proved");
assert(symzero(joined.value(4,1)+1)=="proved");
record reopened=sympoly("algebraic_field",theta^4-10*theta^2+1,theta,
    options(modulus=joined.modulus,lower=joined.lower,upper=joined.upper));
assert(symzero(reopened.value(1,1))=="proved");
mathdisplay(joined.value);

% Combine the positive square root of two with the upper imaginary root.
symbolic_matrix imaginary_box=symexactmatrix("[-1/4,1/4;3/4,5/4]");
record imaginary=options(generator=b,modulus=symexact([1;0;1]),complex_box=imaginary_box);
record mixed=sympoly("algebraic_compositum",[a^2+b^2;1/(a-b)],a,
    options(modulus=f,lower="1",upper="3/2",target=imaginary));
assert(mixed.root_kind=="isolated_complex" && mixed.field_degree==4);
assert(symzero(mixed.modulus(1)-9)=="proved");
assert(symzero(mixed.value(1,1)-1)=="proved" && symzero(mixed.value(2,2)-1/3)=="proved");
record reopened_complex=sympoly("algebraic_field",theta^4-2*theta^2+9,theta,
    options(modulus=mixed.modulus,complex_box=mixed.complex_box));
assert(reopened_complex.generator_embedding=="isolated_complex");
mathdisplay(mixed.value);

% Verify degree, exact trace, norm, and minimal polynomial past degree 16.
symbolic_matrix eis=symexactmatrix("[-2;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;1]");
record high=sympoly("algebraic_invariants",a,a,options(modulus=eis));
assert(high.field_degree==32);
assert(symzero(high.value(1,1))=="proved" && symzero(high.value(1,2)+2)=="proved");
assert(symzero(high.value(1,3)-32)=="proved");
mathdisplay(high.value);

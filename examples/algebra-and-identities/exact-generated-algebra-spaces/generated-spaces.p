% E11 generates spaces with different ordered actions in M2(R).
algebra Mat = builtin_algebra("matrix2");
symbolic_matrix seed = symexact([1;0;0;0]);
record subspace = symstructure("generated_subalgebra", Mat, seed);
record left_ideal = symstructure("generated_left_ideal", Mat, seed);
record right_ideal = symstructure("generated_right_ideal", Mat, seed);
record two_sided = symstructure("generated_two_sided_ideal", Mat, seed);

assert(subspace.verification == "algebraic_certificate_verified");
assert(left_ideal.verification == "algebraic_certificate_verified");
assert(right_ideal.verification == "algebraic_certificate_verified");
assert(two_sided.verification == "algebraic_certificate_verified");
assert(size(symnumeric(subspace.value),2) == 1);
assert(size(symnumeric(left_ideal.value),2) == 2);
assert(size(symnumeric(right_ideal.value),2) == 2);
assert(size(symnumeric(two_sided.value),2) == 4);
% In basis (E11,E12,E21,E22), M2(R)*E11 contains E21 and E11*M2(R) contains E12.
assert(symzero(left_ideal.value(3,2)-1) == "proved");
assert(symzero(right_ideal.value(2,2)-1) == "proved");
mathdisplay(left_ideal);
mathdisplay(right_ideal);
mathdisplay(two_sided);

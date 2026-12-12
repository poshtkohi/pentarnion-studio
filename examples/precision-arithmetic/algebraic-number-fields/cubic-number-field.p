% Work in the cubic field with the defining equation a^3 - a - 1 = 0.
use_algebra("A_gamma",gamma=1);
syms a real;
symbolic_matrix modulus=symexact([-1;-1;0;1]);
record arithmetic=sympoly("algebraic_field",[a^3-a-1;1/a;a^4],a,
    options(modulus=modulus,lower="1",upper="3/2"));
assert(arithmetic.execution=="completed");
assert(arithmetic.field_degree==3);
assert(arithmetic.generator_embedding=="isolated_real");
assert(symzero(arithmetic.value(1,1))=="proved");
assert(symzero(arithmetic.value(1,2))=="proved");
assert(symzero(arithmetic.value(1,3))=="proved");
assert(symzero(arithmetic.value(2,1)+1)=="proved");
assert(symzero(arithmetic.value(2,3)-1)=="proved");
assert(symzero(arithmetic.value(3,2)-1)=="proved");
assert(symzero(arithmetic.value(3,3)-1)=="proved");
display("Exact coefficient rows in the basis (1, a, a^2)");
mathdisplay(arithmetic);

% Solve a dependent system with a nontrivial nullspace.
record system=sympoly("algebraic_matrix",[a,1;a^2,a],a,
    options(modulus=modulus,rhs=[1;a]));
assert(system.execution=="completed");
assert(system.rank==1);
assert(system.nullity==1);
assert(system.solution_kind=="affine_family");
mathdisplay(system.particular);
mathdisplay(system.nullspace);

% The same matrix with a different right-hand side is inconsistent.
record inconsistent=sympoly("algebraic_matrix",[a,1;a^2,a],a,
    options(modulus=modulus,rhs=symexact([0;1])));
assert(inconsistent.execution=="completed");
assert(inconsistent.solution_kind=="inconsistent");
mathdisplay(inconsistent.inconsistency_witness);

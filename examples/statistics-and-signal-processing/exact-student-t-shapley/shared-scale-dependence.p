% Diagonal scatter leaves dependence through the shared Student t scale.
syms x y real;
symbolic_matrix scatter=symexactmatrix("[1,0;0,1]");
record s=sympoly("shapley_student_t",x^2,[x;y],options(scatter=scatter,dof=6));
assert(s.has_effects==1 && s.subsets_evaluated==4);
assert(symzero(s.degrees_of_freedom-6)=="proved");
assert(symzero(2*s.response_mean-3)=="proved");
assert(symzero(4*s.response_variance-45)=="proved");
assert(symzero(20*s.explained_variances(3)-9)=="proved");
assert(symzero(50*s.effects(1)-49)=="proved");
assert(symzero(50*s.effects(2)-1)=="proved");
mathdisplay(s.effects);
